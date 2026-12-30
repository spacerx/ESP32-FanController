@echo off
setlocal

REM ============================================================
REM ESP-IDF 6.1.1 - Visual Studio Launcher and External Tools
REM ============================================================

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

REM ============================================================
REM Check common installation
REM ============================================================

if not exist "%IDF_PATH%\export.bat" (
    echo ERROR: ESP-IDF export.bat not found.
    pause
    exit /b 1
)

if not exist "%FIRMWARE_DIR%\CMakeLists.txt" (
    echo ERROR: Firmware CMakeLists.txt not found.
    pause
    exit /b 1
)

REM ============================================================
REM Activate ESP-IDF environment
REM ============================================================

call "%IDF_PATH%\export.bat"

if errorlevel 1 (
    echo ERROR: ESP-IDF activation failed.
    pause
    exit /b 1
)

REM ============================================================
REM Start Visual Studio when no action argument is supplied
REM ============================================================

if "%~1"=="" goto start_visual_studio

REM ============================================================
REM Dispatch Visual Studio External Tools actions
REM ============================================================

if /i "%~1"=="flash-monitor" goto flash_monitor
if /i "%~1"=="monitor" goto monitor

echo ERROR: Unknown action: %~1
echo Supported actions: flash-monitor, monitor
exit /b 2

REM ============================================================
REM Start Visual Studio
REM ============================================================

:start_visual_studio
if not exist "%VS_PATH%" (
    echo ERROR: Visual Studio not found: %VS_PATH%
    pause
    exit /b 1
)

echo.
echo ESP-IDF environment activated.
echo Project: %PROJECT_DIR%
echo.

start "" "%VS_PATH%" "%PROJECT_DIR%"
endlocal
exit /b 0

REM ============================================================
REM Start Flash + Monitor
REM ============================================================

:flash_monitor
if not exist "%BUILD_DIR%" (
    echo ERROR: Build directory not found: %BUILD_DIR%
    echo Build the project in Visual Studio first.
    exit /b 1
)

echo.
echo ESP32: Build, flash and monitor on %ESP32_SERIAL_PORT%
echo Project: %PROJECT_DIR%
idf.py -C "%FIRMWARE_DIR%" -B "%BUILD_DIR%" -p "%ESP32_SERIAL_PORT%" flash monitor
exit /b %errorlevel%

REM ============================================================
REM Start Monitor
REM ============================================================
:monitor
echo.
echo ESP32: Serial monitor on %ESP32_SERIAL_PORT%
echo Project: %PROJECT_DIR%
idf.py -C "%FIRMWARE_DIR%" -B "%BUILD_DIR%" -p "%ESP32_SERIAL_PORT%" monitor
exit /b %errorlevel%
