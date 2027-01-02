@echo off
setlocal
cd /d "%~dp0"
if not defined VCToolsInstallDir call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
rc /nologo /fo "%TEMP%\sas-pulse.res" pulse.rc || exit /b 1
cl /nologo /utf-8 /O1 /MT /W3 /Fo"%TEMP%\\" /Fe"Sa's Pulse - Janela (C++).exe" sas-pulse.cpp thermal.cpp "%TEMP%\sas-pulse.res" user32.lib gdi32.lib iphlpapi.lib powrprof.lib dxgi.lib /link /subsystem:windows /opt:ref /opt:icf || exit /b 1

