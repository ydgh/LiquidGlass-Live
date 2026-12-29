@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "ROOT=%~dp0.."
set "ARCH=%VSCMD_ARG_TGT_ARCH%"
call "%ROOT%\Compile.cmd" || exit /b 1
set "EXE=%ROOT%\..\build\Live\%ARCH%\Release\LiquidGlass-Live.exe"
set "OUT=%ROOT%\..\build\tests\Live\%ARCH%"
if not exist "%OUT%" mkdir "%OUT%"
pushd "%OUT%" || exit /b 1
set "FLAGS=/nologo /std:c++20 /EHsc /O2 /MT /W4 /utf-8 /permissive- /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /DWINVER=0x0A00 /D_WIN32_WINNT=0x0A00"
dumpbin.exe /nologo /imports "%EXE%" > imports.txt || goto fail
findstr /i /c:"d3d11.dll" /c:"d3d12.dll" /c:"d3dcompiler" /c:"d2d1.dll" /c:"dxgi.dll" /c:"PrintWindow" /c:"BitBlt" /c:"GetDIBits" /c:"GetClipboardData" /c:"Microsoft.UI.Xaml" /c:"WindowsAppRuntime" imports.txt >nul
if not errorlevel 1 goto fail
for %%F in (DwmRegisterThumbnail DwmUpdateThumbnailProperties DwmUnregisterThumbnail CreateMutexW UpdateLayeredWindow SetWinEventHook UnhookWinEvent) do (
    findstr /i /c:"%%F" imports.txt >nul || goto fail
)
echo Imports passed.
for %%F in (OpticsTests CoverageTests DynamicsTests SurfaceTests InstanceTests PreviewTests DesktopTests DragTests WindowTests LightBench) do (
    cl.exe %FLAGS% /I"%ROOT%" "%~dp0%%F.cpp" /Fe:%%F.exe /link user32.lib gdi32.lib dwmapi.lib || goto fail
    %%F.exe "%EXE%" || goto fail
)
start "" /wait "%EXE%" --check
set "RESULT=%ERRORLEVEL%"
echo Live self-test exit code %RESULT% ^(expected 21^)
if not "%RESULT%"=="21" goto fail
start "" /wait "%EXE%" --check-compat
set "RESULT=%ERRORLEVEL%"
echo Compatibility self-test exit code %RESULT% ^(expected 21^)
if not "%RESULT%"=="21" goto fail
echo All Live tests passed.
popd
exit /b 0
:fail
echo Tests failed. Close any running glass before testing.
popd
exit /b 1
