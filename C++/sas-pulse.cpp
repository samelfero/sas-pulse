#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <powrprof.h>
#include <winioctl.h>
#include <dxgi.h>
#include <winternl.h>
#include <d3dkmthk.h>
#include <stdio.h>
using U=unsigned long long;
struct Row {
 wchar_t title[64],sub[260],val[100];
 COLORREF color;
 double a[58],b[58];
 HANDLE disk;DWORD diskId;
 U prev,time;
 NET_LUID net;
 LUID gpu;
 unsigned nodes;
 U busy[64];
} rows[48];
int countRows,head,network,graphics;
Row& add(const wchar_t* name,COLORREF c){
 Row&r=rows[countRows++]; wcscpy_s(r.title,name); r.color=c;return r;
}
void detect(){
 add(L"CPU",RGB(44,197,238));add(L"Memória",RGB(88,153,255));
 DWORD mask=GetLogicalDrives(),n;
 for(int i=0;i<26;i++)if(mask&(1u<<i)){
  wchar_t path[]=L"\\\\.\\C:",root[]=L"C:\\";
  path[4]=root[0]=L'A'+i;
  auto t=GetDriveType(root);if(t!=DRIVE_FIXED&&t!=DRIVE_REMOVABLE)continue;
  HANDLE h=CreateFile(path,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
  if(h==INVALID_HANDLE_VALUE)continue;
  STORAGE_DEVICE_NUMBER id{};
  if(!DeviceIoControl(h,IOCTL_STORAGE_GET_DEVICE_NUMBER,nullptr,0,&id,sizeof id,&n,nullptr)){CloseHandle(h);continue;}
  wchar_t name[50];swprintf_s(name,L"Disco %u (",id.DeviceNumber);
  int j=2;while(j<countRows&&wcsncmp(rows[j].title,name,wcslen(name)))j++;
  if(j<countRows){auto&s=rows[j].title;swprintf_s(name,L" %c:)",root[0]);s[wcslen(s)-1]=0;wcscat_s(s,name);CloseHandle(h);continue;}
  Row&r=add(name,RGB(152,204,47));swprintf_s(name,L"%c:)",root[0]);wcscat_s(r.title,name);r.disk=h;r.diskId=id.DeviceNumber;
  STORAGE_PROPERTY_QUERY q{};alignas(8) BYTE buf[1024]{};
  DeviceIoControl(h,IOCTL_STORAGE_QUERY_PROPERTY,&q,sizeof q,buf,sizeof buf,&n,nullptr);
  auto bus=((STORAGE_DEVICE_DESCRIPTOR*)buf)->BusType;
  q.PropertyId=StorageDeviceSeekPenaltyProperty; DEVICE_SEEK_PENALTY_DESCRIPTOR seek{};
  bool ok=DeviceIoControl(h,IOCTL_STORAGE_QUERY_PROPERTY,&q,sizeof q,&seek,sizeof seek,&n,nullptr);
  swprintf_s(r.sub,L"%s%s",bus==BusTypeUsb?L"USB":bus==BusTypeNvme?L"SSD":ok?(seek.IncursSeekPenalty?L"HDD":L"SSD"):L"Disco",bus==BusTypeSata?L" (SATA)":bus==BusTypeNvme?L" (NVMe)":L"");
 }
 network=countRows;MIB_IF_TABLE2* table;
 if(!GetIfTable2(&table)){
  for(unsigned i=0;i<table->NumEntries&&countRows<40;i++){
   auto&e=table->Table[i];if(e.OperStatus!=IfOperStatusUp||!e.InterfaceAndOperStatusFlags.HardwareInterface)continue;
   auto&r=add(e.Type==71?L"Wi-Fi":L"Ethernet",RGB(245,105,148));r.net=e.InterfaceLuid;wcscpy_s(r.sub,e.Alias);
  }FreeMibTable(table);
 }
 graphics=countRows;IDXGIFactory1*f=nullptr;
 HMODULE lib=LoadLibraryExW(L"dxgi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
 auto factory=lib?reinterpret_cast<decltype(&CreateDXGIFactory1)>(GetProcAddress(lib,"CreateDXGIFactory1")):nullptr;
 if(factory&&SUCCEEDED(factory(IID_PPV_ARGS(&f)))){
  IDXGIAdapter1*a;
  for(unsigned i=0;countRows<48&&SUCCEEDED(f->EnumAdapters1(i,&a));i++){
   DXGI_ADAPTER_DESC1 d{};a->GetDesc1(&d);a->Release();if(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE)continue;
   auto&r=add(L"GPU",RGB(211,109,231));swprintf_s(r.title,L"GPU %u",i);wcscpy_s(r.sub,d.Description);r.gpu=d.AdapterLuid;
   D3DKMT_QUERYSTATISTICS q{};q.Type=D3DKMT_QUERYSTATISTICS_ADAPTER;q.AdapterLuid=r.gpu;
   if(D3DKMTQueryStatistics(&q)>=0)r.nodes=min(64u,q.QueryResult.AdapterInformation.NodeCount);
  }f->Release();
 }
 if(lib)FreeLibrary(lib);
}
void percent(Row&r,double v){
 if(v<0){wcscpy_s(r.val,L"—");return;}
 r.a[head]=min(100.,v);swprintf_s(r.val,L"%.0f%%",r.a[head]);
}
void sample(){
 static U last,total,idle;U now;QueryUnbiasedInterruptTime(&now);
 double dt=double(now-last);head=(head+1)%58;
 for(int i=0;i<countRows;i++){
  auto&r=rows[i];r.a[head]=r.b[head]=0;percent(r,-1);
  if(!i){
   FILETIME x,y,z;auto ticks=[](FILETIME f){return (U(f.dwHighDateTime)<<32)|f.dwLowDateTime;};
   if(GetSystemTimes(&x,&y,&z)){
    U t=ticks(y)+ticks(z);if(last&&t>total)percent(r,max(0.,100.-100.*(ticks(x)-idle)/(t-total)));total=t;idle=ticks(x);
   }
   struct Power{ULONG index,maximum,current,limit,maxIdle,currentIdle;};static Power p[256];
   if(!CallNtPowerInformation(ProcessorInformation,nullptr,0,p,sizeof p)&&p[0].current){
    wchar_t s[40];swprintf_s(s,L" %u,%02u GHz",p[0].current/1000,p[0].current%1000/10);wcscat_s(r.val,s);
   }
  }else if(i==1){
   MEMORYSTATUSEX m{sizeof m};if(GlobalMemoryStatusEx(&m)){
    double gb=m.ullTotalPhys/1073741824.,used=gb-m.ullAvailPhys/1073741824.;
    r.a[head]=100*used/gb;swprintf_s(r.val,L"%.1f/%.1f GB (%.0f%%)",used,gb,r.a[head]);
   }
  }else if(i<network){
   DISK_PERFORMANCE d{};DWORD n;
   if(DeviceIoControl(r.disk,IOCTL_DISK_PERFORMANCE,nullptr,0,&d,sizeof d,&n,nullptr)){
    U t=d.QueryTime.QuadPart,v=d.IdleTime.QuadPart;
    if(last&&r.time&&t>r.time&&v>=r.prev)percent(r,max(0.,100.-100.*(v-r.prev)/(t-r.time)));
    r.time=t;r.prev=v;
   }
  }else if(i<graphics){
   MIB_IF_ROW2 e{};e.InterfaceLuid=r.net;
   if(!GetIfEntry2(&e)){
    if(last&&dt&&e.OutOctets>=r.prev&&e.InOctets>=r.time){
     double s=r.a[head]=80.*(e.OutOctets-r.prev)/dt,b=r.b[head]=80.*(e.InOctets-r.time)/dt;
     double k=max(s,b)<1?1000:1;swprintf_s(r.val,L"S: %.1f R: %.1f %s",s*k,b*k,k==1?L"Mbps":L"Kbps");
    }r.prev=e.OutOctets;r.time=e.InOctets;
   }
  }else{
   double peak=-1;
   for(unsigned j=0;j<r.nodes;j++){
    D3DKMT_QUERYSTATISTICS q{};q.Type=D3DKMT_QUERYSTATISTICS_NODE;q.AdapterLuid=r.gpu;q.QueryNode.NodeId=j;
    if(D3DKMTQueryStatistics(&q)<0)continue;
    U v=q.QueryResult.NodeInformation.GlobalInformation.RunningTime.QuadPart;
    if(last&&dt&&v>=r.busy[j])peak=max(peak,100.*(v-r.busy[j])/dt);
    r.busy[j]=v;
   }percent(r,peak);
  }
  for(auto&c:r.val)if(c==L'.')c=L',';
 }last=now;
}
int W,H,th,sh,side;
HFONT big,detailFont;
HBITMAP bmp;
HDC dc;
bool test,thermal;
int zones;
extern "C" int zone_refresh();
extern "C" int chart_side(int,int,int,int);
extern "C" void draw_reading(HDC,int,int,int,int,const wchar_t*,int,const wchar_t*);
extern "C" void draw_zones(HDC,int,int,int,int,HFONT);
extern "C" void thermal_map(unsigned,int,DWORD,LUID);
extern "C" void thermal_run(int);
extern "C" int thermal_value(unsigned);
void label(int x,int y,int h,wchar_t*s,HFONT f){
 SelectObject(dc,f);RECT rc{x,y,W-5,y+h};
 DrawText(dc,s,-1,&rc,DT_SINGLELINE|DT_NOPREFIX|DT_END_ELLIPSIS|DT_VCENTER);
}
void paint(){
 if(!dc)return;
 auto brush=(HBRUSH)GetStockObject(DC_BRUSH);
 int gw=side,x=5+side+(side*2+7)/15;
 for(int i=0;i<countRows;i++){
  Row&r=rows[i];int y=5+(side+side/10)*i,end=y+side;
  RECT box{5,y,5+gw,end},line{5,y,W-5,end};
  SetDCBrushColor(dc,i?0x191919:0x262626);FillRect(dc,&line,brush);
  SetDCBrushColor(dc,0x767676);FrameRect(dc,&box,brush);
  bool net=i>=network&&i<graphics;
  double scale=net?0.001:100;
  if(net)for(int j=0;j<58;j++)scale=max(scale,max(r.a[j],r.b[j]));
  POINT a[58],b[58],fill[60];
  for(int j=0;j<58;j++){
   int k=(head+1+j)%58,xx=6+j*(gw-3)/57;
   a[j]={xx,end-2-int((end-y-3)*r.a[k]/scale+.5)};
   b[j]={xx,end-2-int((end-y-3)*r.b[k]/scale+.5)};
   fill[j]={xx,min(a[j].y,b[j].y)};
  }
  fill[58]={gw+3,end-2};fill[59]={6,end-2};
  auto c=r.color;SetDCBrushColor(dc,RGB(18+GetRValue(c)/5,18+GetGValue(c)/5,18+GetBValue(c)/5));
  SelectObject(dc,GetStockObject(NULL_PEN));Polygon(dc,fill,60);
  SelectObject(dc,GetStockObject(DC_PEN));SetDCPenColor(dc,c);Polyline(dc,a,58);
  if(net){SetDCPenColor(dc,RGB(255,177,202));Polyline(dc,b,58);}
  int lh=max(1,min(sh,(end-y-th)/2));int top=y+max(0,(end-y-th-lh*(*r.sub?2:1))/2);
  label(x,top,th,r.title,big);top+=th;
  if(*r.sub){label(x,top,lh,r.sub,detailFont);top+=lh;}
  int degrees=thermal?thermal_value(i):0;
  if(degrees){
   wchar_t value[16];swprintf_s(value,L"%d°C",degrees);
   SelectObject(dc,detailFont);
   draw_reading(dc,x,top,W-5,lh,r.val,lstrlenW(r.val),value);
  }else label(x,top,lh,r.val,detailFont);
 }
 if(thermal)draw_zones(dc,5+countRows*(side+side/10),W,H,side,detailFont);
}
void resize(HWND w){
 RECT rc;GetClientRect(w,&rc);if(!rc.right||!rc.bottom)return;
 if(dc){DeleteDC(dc);DeleteObject(bmp);DeleteObject(big);DeleteObject(detailFont);}
 W=rc.right;H=rc.bottom;
 HDC screen=GetDC(w);dc=CreateCompatibleDC(screen);bmp=CreateCompatibleBitmap(screen,W,H);ReleaseDC(w,screen);
 SelectObject(dc,bmp);SelectObject(dc,GetStockObject(DC_BRUSH));SetBkMode(dc,TRANSPARENT);SetTextColor(dc,0xffffff);
 SetDCBrushColor(dc,0x191919);FillRect(dc,&rc,(HBRUSH)GetStockObject(DC_BRUSH));
 auto font=[](int size){return CreateFont(-size,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");};
 zones=zone_refresh();side=chart_side(W,H,countRows,zones);int unit=max(1,(side+2)/5);
 big=font((side*4+7)/15);detailFont=font(unit);
 TEXTMETRIC tm;SelectObject(dc,big);GetTextMetrics(dc,&tm);th=tm.tmHeight;
 SelectObject(dc,detailFont);GetTextMetrics(dc,&tm);sh=tm.tmHeight;
 paint();InvalidateRect(w,nullptr,FALSE);
}
 MONITORINFO monitorArea(HMONITOR m){
 MONITORINFO info{sizeof info};
 if(!GetMonitorInfo(m,&info))SystemParametersInfo(SPI_GETWORKAREA,0,&info.rcWork,0);
 return info;
}
LRESULT CALLBACK window(HWND w,UINT m,WPARAM a,LPARAM b){
 switch(m){
 case WM_SIZE:if(a==SIZE_MINIMIZED){KillTimer(w,1);thermal_run(0);}else{resize(w);SetTimer(w,1,1000,nullptr);}return 0;
 case WM_TIMER:{
  if(IsIconic(w))return 0;if(thermal)thermal_run(1);sample();if(zone_refresh()!=zones)resize(w);else paint();InvalidateRect(w,nullptr,FALSE);
  static int ticks;
  if(test&&++ticks==12){
   FILE*f=nullptr;_wfopen_s(&f,L"medidas.txt",L"w, ccs=UTF-8");
   if(f){for(int i=0;i<countRows;i++)fwprintf(f,L"%s %s %s\n",rows[i].title,rows[i].sub,rows[i].val);fclose(f);}
   DestroyWindow(w);
  }return 0;}
 case WM_PAINT:{PAINTSTRUCT p;HDC d=BeginPaint(w,&p);if(dc)BitBlt(d,0,0,W,H,dc,0,0,SRCCOPY);EndPaint(w,&p);return 0;}
case WM_NCCALCSIZE:return 0;
 case WM_WINDOWPOSCHANGING:{
  auto p=(WINDOWPOS*)b;
  if((p->flags&(SWP_NOMOVE|SWP_NOSIZE))||p->cx<=0||p->cy<=0)break;
  RECT target{p->x,p->y,p->x+p->cx,p->y+p->cy};
  auto area=monitorArea(MonitorFromRect(&target,MONITOR_DEFAULTTONEAREST)).rcWork;
  int width=area.right-area.left,height=area.bottom-area.top;
  int limit=MulDiv(250,GetDpiForWindow(w),96);
  auto result=DefWindowProc(w,m,a,b);
  if(p->cx==limit && p->x>=area.left+width/2-2 && p->x+limit<area.right
    && (abs(p->y-area.top)<=2||abs(p->y+p->cy-area.bottom)<=2)
    && (abs(p->cy-height)<=2||abs(2*p->cy-height)<=4))
    p->x=area.right-limit;
  return result;}
 case WM_GETMINMAXINFO:{
  UINT d=GetDpiForWindow(w);if(!d)d=GetDpiForSystem();
  auto p=(MINMAXINFO*)b;
  auto mi=monitorArea(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST));
  int limit=mi.rcWork.bottom-mi.rcWork.top;
  p->ptMinTrackSize={MulDiv(180,d,96),min(limit,MulDiv(300,d,96))};
  p->ptMaxSize=p->ptMaxTrackSize={MulDiv(250,d,96),limit};
  p->ptMaxPosition={mi.rcWork.left-mi.rcMonitor.left,mi.rcWork.top-mi.rcMonitor.top};return 0;}
 case WM_EXITSIZEMOVE:case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:{
  if(IsIconic(w))break;
  auto area=monitorArea(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST)).rcWork;
  RECT r;GetWindowRect(w,&r);
  if(r.bottom-r.top>area.bottom-area.top)SetWindowPos(w,nullptr,r.left,area.top,r.right-r.left,area.bottom-area.top,SWP_NOZORDER|SWP_NOACTIVATE);
  break;}
 case WM_DPICHANGED:{
  RECT r=*(RECT*)b;int d=LOWORD(a);
  auto area=monitorArea(MonitorFromRect(&r,MONITOR_DEFAULTTONEAREST)).rcWork;
  int limit=area.bottom-area.top;
  if(r.bottom-r.top>=limit){r.top=area.top;r.bottom=area.bottom;}
  SetWindowPos(w,nullptr,r.left,r.top,max(MulDiv(180,d,96),min(MulDiv(250,d,96),r.right-r.left)),max(min(limit,MulDiv(300,d,96)),min(limit,r.bottom-r.top)),SWP_NOZORDER|SWP_NOACTIVATE);return 0;}
 case WM_NCHITTEST:{
  if(IsZoomed(w))return HTCAPTION;
  RECT r;GetWindowRect(w,&r);int x=(short)LOWORD(b),y=(short)HIWORD(b);
  bool l=x<r.left+6,h=x>=r.right-6;
  if(y<r.top+6)return l?HTTOPLEFT:h?HTTOPRIGHT:HTTOP;
  if(y>=r.bottom-6)return l?HTBOTTOMLEFT:h?HTBOTTOMRIGHT:HTBOTTOM;
  return l?HTLEFT:h?HTRIGHT:HTCAPTION;}
 case WM_NCLBUTTONDBLCLK:if(a==HTCAPTION){ShowWindow(w,IsZoomed(w)?SW_RESTORE:SW_MAXIMIZE);return 0;}break;
 case WM_NCRBUTTONUP:case WM_CONTEXTMENU:{
  HMENU root=LoadMenuW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(102));
  if(!root)return 0;
  HMENU menu=GetSubMenu(root,0),sub=GetSubMenu(menu,0);
  CheckMenuItem(menu,201,MF_BYCOMMAND|(thermal?MF_CHECKED:MF_UNCHECKED));bool zoom=IsZoomed(w)!=FALSE;
  for(int i=0;i<4;i++)EnableMenuItem(sub,i,MF_BYPOSITION|((i==0)==zoom?MF_ENABLED:MF_GRAYED));
  POINT pt{(short)LOWORD(b),(short)HIWORD(b)};
  if(m==WM_CONTEXTMENU&&b==-1){pt={12,12};ClientToScreen(w,&pt);}
  UINT cmd=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY,pt.x,pt.y,0,w,nullptr);
  DestroyMenu(root);
  if(cmd)PostMessageW(w,cmd==201?WM_COMMAND:WM_SYSCOMMAND,cmd,0);
  return 0;}
 case WM_COMMAND:if(LOWORD(a)==201){thermal=!thermal;thermal_run(thermal&&!IsIconic(w));resize(w);InvalidateRect(w,nullptr,FALSE);return 0;}break;
 case WM_KEYDOWN:if(a==VK_ESCAPE)DestroyWindow(w);return 0;
 case WM_DESTROY:thermal_run(0);PostQuitMessage(0);return 0;
 }return DefWindowProc(w,m,a,b);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR args,int){
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);int dpi=GetDpiForSystem();test=!wcscmp(args,L"/teste");detect();for(int i=0;i<countRows;i++)thermal_map(i,rows[i].disk?1:i>=graphics?2:0,rows[i].diskId,rows[i].gpu);sample();
 WNDCLASS wc{};wc.style=CS_DBLCLKS|CS_HREDRAW|CS_VREDRAW;wc.lpfnWndProc=window;wc.hInstance=instance;wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));wc.lpszClassName=L"Sa's Pulse";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClass(&wc);
 RECT area;SystemParametersInfo(SPI_GETWORKAREA,0,&area,0);
 HWND w=CreateWindowEx(WS_EX_APPWINDOW,L"Sa's Pulse",L"Sa's Pulse",WS_OVERLAPPEDWINDOW,area.right-MulDiv(220,dpi,96),area.top+MulDiv(20,dpi,96),MulDiv(200,dpi,96),MulDiv(350,dpi,96),nullptr,nullptr,instance,nullptr);
 if(!w)return 1;
 if(auto dll=LoadLibraryExW(L"dwmapi.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32)){
 auto set=(HRESULT(WINAPI*)(HWND,DWORD,const void*,DWORD))GetProcAddress(dll,"DwmSetWindowAttribute");
 DWORD none=0xfffffffe;if(set)set(w,34,&none,4);FreeLibrary(dll);}
 if(!dc)resize(w);ShowWindow(w,SW_SHOWNORMAL);
 MSG msg;while(GetMessage(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessage(&msg);}
 DeleteDC(dc);DeleteObject(bmp);DeleteObject(big);DeleteObject(detailFont);
 for(int i=2;i<network;i++)CloseHandle(rows[i].disk);
 return 0;
}















