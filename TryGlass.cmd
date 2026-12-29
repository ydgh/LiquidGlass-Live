@echo off
setlocal EnableExtensions DisableDelayedExpansion
if not exist "%~dp0Check.cmd" (
    echo Extract the complete LiquidGlass-Live-1.7 ZIP first.
    pause
    exit /b 2
)
"%~dp0Check.cmd" demo
