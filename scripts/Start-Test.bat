@echo off
setlocal EnableExtensions

set "IDF_TOOLS_PATH=C:\Espressif"
set "IDF_PYTHON_ENV_PATH=C:\Espressif\tools\python\v6.1.1\venv"

REM Parent CMD PID ermitteln
for /f %%P in ('powershell.exe -NoProfile -Command "$p = Get-CimInstance Win32_Process -Filter ('ProcessId = ' + $PID); $parent = Get-CimInstance Win32_Process -Filter ('ProcessId = ' + $p.ParentProcessId); $parent.ParentProcessId"') do set "PARENT_PID=%%P"

echo Hauptprozess-PID: %PARENT_PID%

REM Worker parallel starten
start "ESP32 Worker" cmd.exe /k call "%~dp0Worker.bat" %PARENT_PID%

REM ESP-IDF Umgebung laden
call C:\esp\v6.1.1\esp-idf\export.bat

if errorlevel 1 (
    echo FEHLER: ESP-IDF Umgebung konnte nicht geladen werden.
    exit /b 1
)

REM Ins Firmware-Verzeichnis wechseln
cd /d "%~dp0..\firmware"

REM Flash und Monitor starten
idf.py -B build -p COM3 flash monitor

echo.
echo ESP-IDF wurde beendet.
exit /b %errorlevel%