@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "ARCH=%VSCMD_ARG_TGT_ARCH%"
if /I "%ARCH%"=="ARM64" set "ARCH=ARM64"
if /I "%ARCH%"=="x64" set "ARCH=x64"
if "%ARCH%"=="ARM64" goto tools
if "%ARCH%"=="x64" goto tools
:missing
echo Use the VS 2022 developer command prompt targeting x64 or ARM64.
exit /b 1
:tools
where cl.exe >nul 2>nul || goto missing
where rc.exe >nul 2>nul || goto missing
set "ROOT=%~dp0."
set "OUT=%ROOT%\..\build\Live\%ARCH%\Release"
if not exist "%OUT%" mkdir "%OUT%"
pushd "%OUT%" || exit /b 1
rc.exe /nologo /i "%ROOT%" /fo Live.res "%ROOT%\Live.rc" || goto fail
cl.exe /nologo /std:c++20 /permissive- /EHsc /utf-8 /Zc:__cplusplus /bigobj /MT /W4 /O2 /DWINRT_NO_SOURCE_LOCATION /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /D_WIN32_WINNT=0x0A00 /DWINVER=0x0A00 /I"%ROOT%" "%ROOT%\Main.cpp" "%ROOT%\Focus.cpp" /Fe:LiquidGlass-Live.exe /link /manifest:no /subsystem:windows /Brepro Live.res user32.lib gdi32.lib dwmapi.lib windowsapp.lib CoreMessaging.lib || goto fail
echo Built %ARCH% "%CD%\LiquidGlass-Live.exe"
popd
exit /b 0
:fail
popd
exit /b 1
