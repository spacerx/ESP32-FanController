@echo off
setlocal EnableExtensions

set "PARENT_CMD_PID=%~1"
set "IDF_PID="

if not defined PARENT_CMD_PID exit /b 1

echo Worker started. Watching CMD PID %PARENT_CMD_PID%.

:watch_parent

REM Erstes Kind des Haupt-CMD ermitteln und PID merken
for /f %%P in ('powershell.exe -NoProfile -Command ^
    "Get-CimInstance Win32_Process -Filter 'ParentProcessId = %PARENT_CMD_PID%' | Where-Object Name -eq 'idf.py.exe' | Select-Object -ExpandProperty ProcessId"') do set "IDF_PID=%%P"

if defined IDF_PID echo Aktuelle IDF-PID: %IDF_PID%

REM Haupt-CMD noch vorhanden?
powershell.exe -NoProfile -Command ^
    "if (Get-Process -Id %PARENT_CMD_PID% -ErrorAction SilentlyContinue) { exit 0 } else { exit 1 }" >nul 2>&1

if errorlevel 1 goto parent_gone

timeout /t 1 /nobreak >nul
goto watch_parent

:parent_gone

echo CMD ended.

if defined IDF_PID (
    echo Stopping IDF process tree PID %IDF_PID% ...
    taskkill /PID %IDF_PID% /T /F
) else (
    echo No child process PID was recorded.
)

echo Worker finished.
exit /b 0