@echo off
setlocal
set "SCRIPT_DIR=%~dp0"

powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%SCRIPT_DIR%build.ps1" %*
set "EXIT_CODE=%ERRORLEVEL%"

echo.
if "%EXIT_CODE%"=="0" (
    echo InlineEQ build completed successfully.
) else (
    echo InlineEQ build failed with exit code %EXIT_CODE%.
)

echo.%CMDCMDLINE% | %SystemRoot%\System32\findstr.exe /I /C:" /c " >nul 2>nul
if not errorlevel 1 pause

exit /b %EXIT_CODE%
