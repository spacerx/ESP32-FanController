@echo off
setlocal EnableExtensions

REM ============================================================
REM ESP-IDF - Visual Studio Launcher and External Tools
REM ============================================================

REM Internal worker mode: same BAT file, separate CMD instance.
if /i "%~1"=="--worker" goto worker

REM Project root is always one level above the scripts directory.
for %%I in ("%~dp0..") do set "PROJECT_DIR=%%~fI"

REM Read configuration from the adjacent INI-style config file.
set "CONFIG_FILE=%~dp0ESP32-DevEnv-Start.config"
if not exist "%CONFIG_FILE%" (
    echo ERROR: Configuration file not found: %CONFIG_FILE%
    exit /b 1
)

for /f "usebackq tokens=1,* delims==" %%A in (`
    powershell.exe -NoProfile -ExecutionPolicy Bypass -Command ^
    "$section=''; Get-Content -LiteralPath '%CONFIG_FILE%' | ForEach-Object { $line=$_.Trim(); if ($line -match '^\[(.+)\]$') { $section=$Matches[1]; return }; if ($line -match '^\s*[#;]' -or $line -notmatch '=') { return }; $parts=$line -split '=',2; $key=$parts[0].Trim(); $value=$parts[1].Trim(); if ($section -eq 'Project' -and $key -eq 'Projekt_arbeitspfad') { 'PROJECT_WORKPATH=' + $value }; if ($section -eq 'ESP-IDF' -and $key -in @('IDF_PATH','IDF_TOOLS_PATH','IDF_PYTHON_ENV_PATH')) { $key + '=' + $value }; if ($section -eq 'VisualStudio' -and $key -eq 'VS_PATH') { 'VS_PATH=' + $value }; if ($section -eq 'ESP32' -and $key -eq 'SERIAL_PORT') { 'ESP32_SERIAL_PORT=' + $value } }"
`) do set "%%A=%%B"

REM Compose the optional Visual Studio workspace path.
if defined PROJECT_WORKPATH (
    for %%I in ("%PROJECT_DIR%\%PROJECT_WORKPATH%") do set "WORKSPACE_DIR=%%~fI"
)

REM Firmware paths remain relative to the repository root.
set "FIRMWARE_DIR=%PROJECT_DIR%\firmware"
set "BUILD_DIR=%FIRMWARE_DIR%\build"

REM Validate required configuration values.
if not defined IDF_PATH (
    echo ERROR: IDF_PATH is missing in %CONFIG_FILE%
    exit /b 1
)
if not defined IDF_TOOLS_PATH (
    echo ERROR: IDF_TOOLS_PATH is missing in %CONFIG_FILE%
    exit /b 1
)
if not defined IDF_PYTHON_ENV_PATH (
    echo ERROR: IDF_PYTHON_ENV_PATH is missing in %CONFIG_FILE%
    exit /b 1
)
if not defined VS_PATH (
    echo ERROR: VS_PATH is missing in %CONFIG_FILE%
    exit /b 1
)
if not defined ESP32_SERIAL_PORT (
    echo ERROR: SERIAL_PORT is missing in %CONFIG_FILE%
    exit /b 1
)

REM Check ESP-IDF installation.
if not exist "%IDF_PATH%\export.bat" (
    echo ERROR: ESP-IDF export.bat not found: %IDF_PATH%\export.bat
    exit /b 1
)

REM Activate ESP-IDF environment.
call "%IDF_PATH%\export.bat"
if errorlevel 1 (
    echo ERROR: ESP-IDF activation failed.
    exit /b 1
)

REM Starting without an action only launches Visual Studio.
REM No firmware directory or CMakeLists.txt check is required here.
if "%~1"=="" goto start_visual_studio

REM External tool actions require a valid firmware project.
if not exist "%FIRMWARE_DIR%\CMakeLists.txt" (
    echo ERROR: Firmware CMakeLists.txt not found: %FIRMWARE_DIR%\CMakeLists.txt
    exit /b 1
)

REM Dispatch Visual Studio External Tools actions.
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
if defined WORKSPACE_DIR (
    echo Workspace: %WORKSPACE_DIR%
    start "" "%VS_PATH%" "%WORKSPACE_DIR%"
) else (
    echo Workspace: not configured; opening Visual Studio without a path.
    start "" "%VS_PATH%"
)
echo.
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
