```bat
@echo off
setlocal
 
REM ============================================================
REM ESP-IDF 6.1.1 - Visual Studio 2026 Launcher
REM ============================================================

REM Project directories
for %%I in ("%~dp0..") do set "PROJECT_DIR=%%~fI"
set "FIRMWARE_DIR=%PROJECT_DIR%\firmware"

REM ESP-IDF configuration
set "IDF_PATH=C:\esp\v6.1.1\esp-idf"
set "IDF_TOOLS_PATH=C:\Espressif"
set "IDF_PYTHON_ENV_PATH=C:\Espressif\tools\python\v6.1.1\venv"

REM Visual Studio
set "VS_PATH=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\devenv.exe"

REM ============================================================
REM Check installation
REM ============================================================

if not exist "%IDF_PATH%\export.bat" (
    echo ERROR: ESP-IDF export.bat not found.
    pause
    exit /b 1
)

if not exist "%VS_PATH%" (
    echo ERROR: Visual Studio not found.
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
REM Start Visual Studio
REM ============================================================

echo.
echo ESP-IDF environment activated.
echo Project: %PROJECT_DIR%
echo.

start "" "%VS_PATH%" "%PROJECT_DIR%"

endlocal
```