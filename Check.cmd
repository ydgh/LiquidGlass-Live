@echo off
setlocal EnableExtensions DisableDelayedExpansion
set "ARCH="
if /i "%PROCESSOR_ARCHITECTURE%"=="AMD64" set "ARCH=x64"
if /i "%PROCESSOR_ARCHITEW6432%"=="AMD64" set "ARCH=x64"
if /i "%PROCESSOR_ARCHITECTURE%"=="ARM64" set "ARCH=ARM64"
if /i "%PROCESSOR_ARCHITEW6432%"=="ARM64" set "ARCH=ARM64"
if /i "%~1"=="x64" set "ARCH=x64"
if /i "%~1"=="ARM64" set "ARCH=ARM64"
set "RESULT=2"
if not defined ARCH (
    echo Windows 11 on ARM64 or x64 is required.
    goto end
)
set "EXE=%~dp0bin\LiquidGlass-Live-%ARCH%.exe"
if not exist "%EXE%" set "EXE=%~dp0build\Live\%ARCH%\Release\LiquidGlass-Live.exe"
if not exist "%EXE%" (
    echo Build the %ARCH% Release target first. See README.md.
    goto end
)
set "ARGS=--check"
if /i "%~1"=="run" set "ARGS="
if /i "%~1"=="grid" set "ARGS=--grid"
if /i "%~1"=="demo" set "ARGS=--demo"
if not "%ARGS%"=="--check" (
    start "" "%EXE%" %ARGS%
    exit /b
)
pushd "%~dp0" || goto end
echo Liquid Glass Live 1.7 - %ARCH%
echo The test briefly opens a local grid and glass window.
start "" /wait "%EXE%" --check
set "RESULT=%ERRORLEVEL%"
popd
echo Exit code %RESULT%
if "%RESULT%"=="21" echo PASS. DWM accepted the curved rim and all six edge positions. Check desktop availability in the report.
if "%RESULT%"=="22" echo The test window did not supply a usable DWM region. Close overlapping overlays and retry.
if "%RESULT%"=="23" (
    echo Another glass is open. Exit it with Esc, then retry.
    goto end
)
if "%RESULT%"=="24" echo The highlight surface failed a Win32 or alignment check.
if "%RESULT%"=="12" echo The Win32 window or timer could not be created.
if "%RESULT%"=="16" echo The size, effect state or update count did not match.
if "%RESULT%"=="19" echo The local test background could not be created.
if "%RESULT%"=="20" echo A message loop error occurred.
echo See the latest LiquidGlass-Check-*.txt next to this file and Live\DEBUG.md.
:end
if /i not "%~2"=="quiet" pause
exit /b %RESULT%
