@echo off
setlocal EnableExtensions

REM ============================================================
REM ESP-IDF 6.1.1 - Visual Studio Launcher and External Tools
REM ============================================================

REM Internal worker mode: same BAT file, separate CMD instance.
if /i "%~1"=="--worker" goto worker

REM Project directories
for %%I in ("%~dp0..") do set "PROJECT_DIR=%%~fI"
set "FIRMWARE_DIR=%PROJECT_DIR%\firmware"
set "BUILD_DIR=%FIRMWARE_DIR%\build"

REM ESP-IDF configuration
set "IDF_PATH=C:\esp\v6.1.1\esp-idf"
set "IDF_TOOLS_PATH=C:\Espressif"
set "IDF_PYTHON_ENV_PATH=C:\Espressif\tools\python\v6.1.1\venv"
set "ESP32_SERIAL_PORT=COM3"

REM Visual Studio
set "VS_PATH=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\devenv.exe"

REM Check common installation
if not exist "%IDF_PATH%\export.bat" (
    echo ERROR: ESP-IDF export.bat not found.
    exit /b 1
)

if not exist "%FIRMWARE_DIR%\CMakeLists.txt" (
    echo ERROR: Firmware CMakeLists.txt not found.
    exit /b 1
)

REM Activate ESP-IDF environment
call "%IDF_PATH%\export.bat"
if errorlevel 1 (
    echo ERROR: ESP-IDF activation failed.
    exit /b 1
)

REM Start Visual Studio when no action argument is supplied
if "%~1"=="" goto start_visual_studio

REM Dispatch Visual Studio External Tools actions
if /i "%~1"=="flash-monitor" goto flash_monitor
if /i "%~1"=="monitor" goto monitor
if /i "%~1"=="build" goto build

echo ERROR: Unknown action: %~1
echo Supported actions: flash-monitor, monitor, build
exit /b 2

:start_visual_studio
if not exist "%VS_PATH%" (
    echo ERROR: Visual Studio not found: %VS_PATH%
    exit /b 1
)

echo.
echo ESP-IDF environment activated.
echo Project: %PROJECT_DIR%
echo.
start "" "%VS_PATH%" "%PROJECT_DIR%"
endlocal
exit /b 0

:flash_monitor
if not exist "%BUILD_DIR%" (
    echo ERROR: Build directory not found: %BUILD_DIR%
    echo Build the project in Visual Studio first.
    exit /b 1
)
call :start_worker
echo.
echo ESP32: Build, flash and monitor on %ESP32_SERIAL_PORT%
echo Project: %PROJECT_DIR%
idf.py -C "%FIRMWARE_DIR%" -B "%BUILD_DIR%" -p "%ESP32_SERIAL_PORT%" flash monitor
exit /b %errorlevel%

:monitor
call :start_worker
echo.
echo ESP32: Serial monitor on %ESP32_SERIAL_PORT%
echo Project: %PROJECT_DIR%
idf.py -C "%FIRMWARE_DIR%" -B "%BUILD_DIR%" -p "%ESP32_SERIAL_PORT%" monitor
exit /b %errorlevel%

:build
call :start_worker
echo.
echo ESP32: Build firmware
echo Project: %PROJECT_DIR%
idf.py -C "%FIRMWARE_DIR%" -B "%BUILD_DIR%" build
exit /b %errorlevel%

:start_worker
REM Determine this batch's hosting CMD PID (two levels above PowerShell).
set "PARENT_CMD_PID="
for /f %%P in ('powershell.exe -NoProfile -Command "$p = Get-CimInstance Win32_Process -Filter ('ProcessId = ' + $PID); $parent = Get-CimInstance Win32_Process -Filter ('ProcessId = ' + $p.ParentProcessId); $parent.ParentProcessId"') do set "PARENT_CMD_PID=%%P"

if not defined PARENT_CMD_PID (
    echo WARNING: Could not determine parent CMD PID. Worker not started.
    exit /b 0
)

echo Main CMD PID: %PARENT_CMD_PID%
powershell.exe -NoProfile -WindowStyle Hidden -Command "Start-Process cmd.exe -WindowStyle Hidden -ArgumentList '/d','/c','call','""%~f0""','--worker','%PARENT_CMD_PID%'"
exit /b 0

:worker
set "PARENT_CMD_PID=%~2"
set "IDF_PID="
if not defined PARENT_CMD_PID exit /b 1

echo Worker started. Watching CMD PID %PARENT_CMD_PID%.

:watch_parent
REM Remember the idf.py.exe child while the main CMD is still alive.
for /f %%P in ('powershell.exe -NoProfile -Command "Get-CimInstance Win32_Process -Filter 'ParentProcessId = %PARENT_CMD_PID%' | Where-Object Name -eq 'idf.py.exe' | Select-Object -ExpandProperty ProcessId"') do set "IDF_PID=%%P"

powershell.exe -NoProfile -Command "if (Get-Process -Id %PARENT_CMD_PID% -ErrorAction SilentlyContinue) { exit 0 } else { exit 1 }" >nul 2>&1
if errorlevel 1 goto parent_gone

timeout /t 1 /nobreak >nul
goto watch_parent

:parent_gone
echo CMD ended.

if defined IDF_PID (
    powershell.exe -NoProfile -Command "if (Get-Process -Id %IDF_PID% -ErrorAction SilentlyContinue) { exit 0 } else { exit 1 }" >nul 2>&1

    if not errorlevel 1 (
        echo Stopping IDF process tree PID %IDF_PID% ...
        taskkill /PID %IDF_PID% /T /F
    ) else (
        echo IDF process already ended.
    )
) else (
    echo No IDF process found.
)

echo Worker finished.
exit /b 0