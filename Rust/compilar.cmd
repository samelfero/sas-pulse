@echo off
setlocal
cd /d "%~dp0"
if not defined VCToolsInstallDir call "%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
cargo build --release --manifest-path Cargo.toml --target-dir "%TEMP%\sas-pulse-window-build" || exit /b 1
copy /y "%TEMP%\sas-pulse-window-build\release\sas-pulse.exe" "Sa's Pulse - Janela (Rust).exe"
