@echo off
setlocal EnableExtensions
set "ARCH=%~1"
set "MODE=%~2"
if not defined ARCH if /i "%PROCESSOR_ARCHITECTURE%"=="ARM64" set "ARCH=ARM64"
if not defined ARCH if /i "%PROCESSOR_ARCHITEW6432%"=="ARM64" set "ARCH=ARM64"
if not defined ARCH set "ARCH=x64"
if not defined MODE set "MODE=Release"
if /I "%ARCH%"=="x64" set "ARCH=x64"
if /I "%ARCH%"=="ARM64" set "ARCH=ARM64"
if "%ARCH%"=="x64" goto config
if /I "%ARCH%"=="ARM64" goto config
goto usage
:config
if /I "%MODE%"=="Release" set "MODE=Release"
if /I "%MODE%"=="Debug" set "MODE=Debug"
if "%MODE%"=="Release" goto findtools
if /I "%MODE%"=="Debug" goto findtools
:usage
echo Usage: Build.cmd [x64^|ARM64] [Release^|Debug]
exit /b 2
:findtools
set "TOOL="
if defined VSINSTALLDIR if exist "%VSINSTALLDIR%MSBuild\Current\Bin\MSBuild.exe" set "TOOL=%VSINSTALLDIR%MSBuild\Current\Bin\MSBuild.exe"
if defined TOOL goto compile
set "LOCATOR=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%LOCATOR%" for /f "usebackq delims=" %%v in (`"%LOCATOR%" -latest -products * -requires Microsoft.Component.MSBuild Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "TOOL=%%v\MSBuild\Current\Bin\MSBuild.exe"
if defined TOOL if exist "%TOOL%" goto compile
where MSBuild.exe >nul 2>nul || (
    echo Visual Studio 2022 with Desktop development with C++ and a Windows SDK is required for building.
    exit /b 1
)
set "TOOL=MSBuild.exe"
:compile
pushd "%~dp0" || exit /b 1
"%TOOL%" GlassLive.vcxproj /nologo /m /p:Configuration=%MODE% /p:Platform=%ARCH% /fl /flp:LogFile=build-live.log
if errorlevel 1 goto fail
if not exist "..\build\Live\%ARCH%\%MODE%\LiquidGlass-Live.exe" goto fail
echo Built "%CD%\..\build\Live\%ARCH%\%MODE%\LiquidGlass-Live.exe"
popd
exit /b 0
:fail
echo See build-live.log for details.
popd
exit /b 1
