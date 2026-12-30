@echo off
setlocal

REM ============================================================
REM ESP-IDF 6.1.1 - Visual Studio Launcher and External Tools
REM ============================================================

for %%I in ("%~dp0..") do set "PROJECT_DIR=%%~fI"
set "FIRMWARE_DIR=%PROJECT_DIR%\firmware"
set "BUILD_DIR=%FIRMWARE_DIR%\build"
set "SCRIPT_DIR=%PROJECT_DIR%\scripts"
set "RUN_SCRIPT=%SCRIPT_DIR%\ESP32-Run-IDF-test.ps1"

set "IDF_PATH=C:\esp\v6.1.1\esp-idf"
set "IDF_TOOLS_PATH=C:\Espressif"
set "IDF_PYTHON_ENV_PATH=C:\Espressif\tools\python\v6.1.1\venv"
set "ESP32_SERIAL_PORT=COM3"
set "VS_PATH=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\devenv.exe"

if not exist "%IDF_PATH%\export.bat" (
    echo ERROR: ESP-IDF export.bat not found.
    exit /b 1
)
if not exist "%FIRMWARE_DIR%\CMakeLists.txt" (
    echo ERROR: Firmware CMakeLists.txt not found.
    exit /b 1
)

call "%IDF_PATH%\export.bat"
if errorlevel 1 (
    echo ERROR: ESP-IDF activation failed.
    exit /b 1
)

if "%~1"=="" goto start_visual_studio
if /i "%~1"=="flash-monitor" goto flash_monitor
if /i "%~1"=="monitor" goto monitor

echo ERROR: Unknown action: %~1
echo Supported actions: flash-monitor, monitor
exit /b 2

:start_visual_studio
if not exist "%VS_PATH%" (
    echo ERROR: Visual Studio not found: %VS_PATH%
    exit /b 1
)
echo ESP-IDF environment activated.
echo Project: %PROJECT_DIR%
start "" "%VS_PATH%" "%PROJECT_DIR%"
endlocal
exit /b 0

:flash_monitor
if not exist "%BUILD_DIR%" (
    echo ERROR: Build directory not found: %BUILD_DIR%
    echo Build the project in Visual Studio first.
    exit /b 1
)
goto run_idf

:monitor
if not exist "%BUILD_DIR%" (
    echo ERROR: Build directory not found: %BUILD_DIR%
    exit /b 1
)

:run_idf
if not exist "%RUN_SCRIPT%" (
    echo ERROR: PowerShell runner not found: %RUN_SCRIPT%
    exit /b 1
)

powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%RUN_SCRIPT%" ^
    -IdfPath "%IDF_PATH%" ^
    -FirmwareDir "%FIRMWARE_DIR%" ^
    -BuildDir "%BUILD_DIR%" ^
    -SerialPort "%ESP32_SERIAL_PORT%" ^
    -Action "%~1"
exit /b %errorlevel%
