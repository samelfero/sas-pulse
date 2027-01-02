#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <winternl.h>
#include <d3dkmthk.h>
#include <wbemidl.h>

struct Sensor {
    DWORD disk;
    LUID gpu;
    int kind;
    LONG value;
};
static Sensor sensors[48];
static HANDLE worker, stop;
static LONG active;
static ULONGLONG started;
static decltype(&SysAllocString) allocString;
static decltype(&SysFreeString) freeString;
static decltype(&VariantClear) clearValue;
static decltype(&VariantChangeType) convert;
static decltype(&CoSetProxyBlanket) setProxy;

static bool cancelled() { return WaitForSingleObject(stop,0)!=WAIT_TIMEOUT; }
static int number(IWbemClassObject* obj,const wchar_t* name) {
    VARIANT v{};
    int value=-1;
    if(SUCCEEDED(obj->Get(name,0,&v,nullptr,nullptr)) && v.vt!=VT_NULL &&
       v.vt!=VT_EMPTY && SUCCEEDED(convert(&v,&v,0,VT_I4))) value=v.lVal;
    clearValue(&v);
    return value;
}
static IWbemServices* connect(IWbemLocator* locator,const wchar_t* ns) {
    IWbemServices* svc=nullptr;
    BSTR path=allocString(ns);
    if(path)locator->ConnectServer(path,nullptr,nullptr,nullptr,WBEM_FLAG_CONNECT_USE_MAX_WAIT,nullptr,nullptr,&svc);
    freeString(path);
    if(svc && FAILED(setProxy(svc,RPC_C_AUTHN_WINNT,RPC_C_AUTHZ_NONE,nullptr,
        RPC_C_AUTHN_LEVEL_CALL,RPC_C_IMP_LEVEL_IMPERSONATE,nullptr,EOAC_NONE))) {
        svc->Release();return nullptr;
    }
    return svc;
}
static IEnumWbemClassObject* query(IWbemServices* svc,const wchar_t* text) {
    IEnumWbemClassObject* list=nullptr;
    BSTR lang=allocString(L"WQL"),q=allocString(text);
    if(lang && q)svc->ExecQuery(lang,q,WBEM_FLAG_FORWARD_ONLY|WBEM_FLAG_RETURN_IMMEDIATELY,nullptr,&list);
    freeString(lang);freeString(q);
    return list;
}
static IWbemClassObject* next(IEnumWbemClassObject* list) {
    IWbemClassObject* obj=nullptr;
    ULONG count=0;
    if(list && !cancelled())list->Next(3000,1,&obj,&count);
    return obj;
}
static int diskTemp(IWbemServices* svc,IWbemClassObject* obj) {
    VARIANT path{};
    int value=-1;
    if(SUCCEEDED(obj->Get(L"__RELPATH",0,&path,nullptr,nullptr)) && path.vt==VT_BSTR && path.bstrVal && lstrlenW(path.bstrVal)<900) {
        wchar_t text[1024]=L"ASSOCIATORS OF {";
        lstrcatW(text,path.bstrVal);
        lstrcatW(text,L"} WHERE ResultClass=MSFT_StorageReliabilityCounter");
        auto list=query(svc,text);
        if(auto item=next(list)){value=number(item,L"Temperature");item->Release();}
        if(list)list->Release();
    }
    clearValue(&path);return value;
}
static int gpuTemp(LUID luid) {
    D3DKMT_OPENADAPTERFROMLUID a{};a.AdapterLuid=luid;
    if(D3DKMTOpenAdapterFromLuid(&a)<0)return -1;
    D3DKMT_ADAPTER_PERFDATA d{};
    D3DKMT_QUERYADAPTERINFO q{};
    q.hAdapter=a.hAdapter;q.Type=KMTQAITYPE_ADAPTERPERFDATA;
    q.pPrivateDriverData=&d;q.PrivateDriverDataSize=sizeof d;
    auto status=D3DKMTQueryAdapterInfo(&q);
    D3DKMT_CLOSEADAPTER close{a.hAdapter};D3DKMTCloseAdapter(&close);
    return status>=0 && d.Temperature<=1500 ? (d.Temperature+5)/10 : -1;
}
struct Zone { wchar_t name[32]; int tenths; };
struct ZoneList { int count; Zone items[16]; };
static SRWLOCK zoneLock=SRWLOCK_INIT;
static ZoneList pending,displayed;
static void readZones(IWbemServices* svc){
    ZoneList list{};
    if(svc && !cancelled()){
        auto values=query(svc,L"SELECT InstanceName,CurrentTemperature FROM MSAcpi_ThermalZoneTemperature");
        while(list.count<16){
            auto item=next(values);
            if(!item)break;
            int raw=number(item,L"CurrentTemperature");
            VARIANT name{};
            if(raw>=2232 && raw<=4231 && SUCCEEDED(item->Get(L"InstanceName",0,&name,nullptr,nullptr))
                && name.vt==VT_BSTR && name.bstrVal){
                const wchar_t* part=name.bstrVal;
                for(auto p=part;*p;p++)if(*p==L'\\')part=p+1;
                auto& z=list.items[list.count++];
                lstrcpynW(z.name,part,32);
                z.tenths=raw-2731;
            }
            clearValue(&name);item->Release();
        }
        if(values)values->Release();
    }
    AcquireSRWLockExclusive(&zoneLock);pending=list;ReleaseSRWLockExclusive(&zoneLock);
}
extern "C" int zone_refresh(){
    if(!active){displayed.count=0;return 0;}
    AcquireSRWLockShared(&zoneLock);displayed=pending;ReleaseSRWLockShared(&zoneLock);
    return displayed.count;
}
extern "C" int chart_side(int width,int height,int rows,int zones){
    int side=(width-10)/4;
    while(side>5 && rows*side+(rows-1)*(side/10)+(zones?side/10+zones*(side/3+2):0)>height-10)--side;
    return side;
}
extern "C" void draw_reading(HDC dc,int x,int y,int right,int height,const wchar_t* text,int len,const wchar_t* degrees){
    SIZE sz{},temp{},dash{};
    GetTextExtentPoint32W(dc,text,len,&sz);
    GetTextExtentPoint32W(dc,L" - ",3,&dash);
    GetTextExtentPoint32W(dc,degrees,lstrlenW(degrees),&temp);
    int end=min(x+sz.cx,right-temp.cx-dash.cx);
    RECT area{x,y,end,y+height};
    UINT style=DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX;
    DrawTextW(dc,text,len,&area,style|DT_END_ELLIPSIS);
    area.left=end;area.right=right;
    DrawTextW(dc,L" - ",3,&area,style);
    area.left+=dash.cx;
    auto old=SetTextColor(dc,RGB(255,65,65));
    DrawTextW(dc,degrees,-1,&area,style);
    SetTextColor(dc,old);
}
extern "C" void draw_zones(HDC dc,int top,int width,int height,int side,HFONT font){
    if(!displayed.count)return;
    RECT area{5,top,width-5,height-5};
    SetDCBrushColor(dc,0x191919);FillRect(dc,&area,(HBRUSH)GetStockObject(DC_BRUSH));
    SelectObject(dc,font);
    int step=side/3+2;
    for(int i=0;i<displayed.count && top+step<=height-5;i++,top+=step){
        wchar_t name[48],degrees[24];auto& z=displayed.items[i];
        int t=z.tenths<0?-z.tenths:z.tenths;
        wsprintfW(name,L"ACPI %s",z.name);
        wsprintfW(degrees,L"%s%d,%d\x00b0""C",z.tenths<0?L"-":L"",t/10,t%10);
        draw_reading(dc,5,top,width-5,step,name,lstrlenW(name),degrees);
    }
}
static void readSensors(IWbemServices* disks,IWbemServices* cpu) {
    int result[48]{};
    if(disks){
        auto list=query(disks,L"SELECT * FROM MSFT_PhysicalDisk");
        while(auto obj=next(list)){
            int id=number(obj,L"DeviceId");
            for(int i=0;i<48;i++)if(sensors[i].kind==1 && id>=0 && sensors[i].disk==(DWORD)id)
                result[i]=diskTemp(disks,obj);
            obj->Release();
        }
        if(list)list->Release();
    }
    if(cpu && !cancelled()){
        auto list=query(cpu,L"SELECT Value FROM Sensor WHERE SensorType='Temperature' AND Name='CPU Package'");
        if(auto item=next(list)){result[0]=number(item,L"Value");item->Release();}
        if(list)list->Release();
    }
    for(int i=0;i<48 && !cancelled();i++){
        if(sensors[i].kind==2)result[i]=gpuTemp(sensors[i].gpu);
        InterlockedExchange(&sensors[i].value,result[i]>0 && result[i]<=150?result[i]:0);
    }
}
static DWORD WINAPI collect(void*){
    HMODULE com=LoadLibraryExW(L"ole32.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    HMODULE aut=LoadLibraryExW(L"oleaut32.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    IWbemLocator* locator=nullptr;
    IWbemServices *disks=nullptr,*cpu=nullptr,*acpi=nullptr;
    bool ready=false;
    auto init=(decltype(&CoInitializeEx))GetProcAddress(com,"CoInitializeEx");
    auto uninit=(decltype(&CoUninitialize))GetProcAddress(com,"CoUninitialize");
    auto create=(decltype(&CoCreateInstance))GetProcAddress(com,"CoCreateInstance");
    setProxy=(decltype(setProxy))GetProcAddress(com,"CoSetProxyBlanket");
    allocString=(decltype(allocString))GetProcAddress(aut,"SysAllocString");
    freeString=(decltype(freeString))GetProcAddress(aut,"SysFreeString");
    clearValue=(decltype(clearValue))GetProcAddress(aut,"VariantClear");
    convert=(decltype(convert))GetProcAddress(aut,"VariantChangeType");
    if(init && uninit && create && setProxy && allocString && freeString && clearValue && convert &&
       SUCCEEDED(init(nullptr,COINIT_MULTITHREADED))){
        ready=true;
        if(SUCCEEDED(create(__uuidof(WbemLocator),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&locator)))){
            acpi=connect(locator,L"ROOT\\WMI");disks=connect(locator,L"ROOT\\Microsoft\\Windows\\Storage");
            if(!cancelled())cpu=connect(locator,L"ROOT\\LibreHardwareMonitor");
        }
    }
    while(!cancelled()){
        ULONGLONG before=GetTickCount64();
        readZones(acpi);readSensors(disks,cpu);
        ULONGLONG elapsed=GetTickCount64()-before;
        if(WaitForSingleObject(stop,elapsed<5000?DWORD(5000-elapsed):1000)!=WAIT_TIMEOUT)break;
    }
    if(acpi)acpi->Release();if(cpu)cpu->Release();
    if(disks)disks->Release();
    if(locator)locator->Release();
    if(ready)uninit();
    if(aut)FreeLibrary(aut);
    if(com)FreeLibrary(com);
    return 0;
}
extern "C" void thermal_map(unsigned i,int kind,DWORD disk,LUID gpu) {
    if(i<48)sensors[i]={disk,gpu,kind,0};
}
extern "C" void thermal_run(int on) {
    if(worker && WaitForSingleObject(worker,0)==WAIT_OBJECT_0){
        CloseHandle(worker);CloseHandle(stop);worker=stop=nullptr;
    }
    if(!on){
        if(active && stop)SetEvent(stop);
        active=0;return;
    }
    if(worker)return;pending.count=0;
    for(auto& s:sensors)InterlockedExchange(&s.value,0);
    stop=CreateEventW(nullptr,TRUE,FALSE,nullptr);
    if(!stop)return;
    worker=CreateThread(nullptr,0,collect,nullptr,0,nullptr);
    if(!worker){CloseHandle(stop);stop=nullptr;return;}
    started=GetTickCount64();active=1;
}
extern "C" int thermal_value(unsigned i) {
    if(!active || i>=48)return 0;
    return InterlockedCompareExchange(&sensors[i].value,0,0);
}

