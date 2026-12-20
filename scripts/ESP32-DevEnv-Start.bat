

@echo off
setlocal

title ESP32 FanController - ESP-IDF

REM ==================================================
REM Projektpfade relativ zum Speicherort dieses Skripts
REM ==================================================

for %%I in ("%~dp0..") do set "PROJECT_DIR=%%~fI"

set "FIRMWARE_DIR=%PROJECT_DIR%\firmware"
set "BUILD_DIR=%FIRMWARE_DIR%\build-vs"

REM ==================================================
REM System-Umgebungsvariablen
REM ==================================================

REM ESP-IDF Installationspfad muss in IDF_PATH stehen
if not defined IDF_PATH (
    echo FEHLER: Die Umgebungsvariable IDF_PATH ist nicht gesetzt.
    pause
    exit /b 1
)

REM Serieller Port: Standard COM3
if not defined ESP32_SERIAL_PORT (
    set "ESP32_SERIAL_PORT=COM3"
)

REM ==================================================
REM ESP-IDF Umgebung laden
REM ==================================================

if not exist "%IDF_PATH%\export.bat" (
    echo FEHLER: ESP-IDF export.bat nicht gefunden:
    echo %IDF_PATH%\export.bat
    pause
    exit /b 1
)

call "%IDF_PATH%\export.bat"

if errorlevel 1 (
    echo FEHLER: ESP-IDF Umgebung konnte nicht geladen werden.
    pause
    exit /b 1
)

REM ==================================================
REM Aufruf: Nur Serial Monitor
REM ==================================================

if /i "%~1"=="monitor" (
    echo.
    echo Starte ESP32 Serial Monitor ...
    echo Port: %ESP32_SERIAL_PORT%
    echo.

    idf.py -C "%FIRMWARE_DIR%" -B "%BUILD_DIR%" -p "%ESP32_SERIAL_PORT%" monitor

    pause
    exit /b
)

REM ==================================================
REM Aufruf: Flash + Monitor
REM ==================================================

if /i "%~1"=="flash-monitor" (
    echo.
    echo Flash und starte Serial Monitor ...
    echo Projekt: %PROJECT_DIR%
    echo Port:    %ESP32_SERIAL_PORT%
    echo.

    idf.py -C "%FIRMWARE_DIR%" -B "%BUILD_DIR%" -p "%ESP32_SERIAL_PORT%" flash monitor

    echo.
    pause
    exit /b
)

REM ==================================================
REM Normaler Start: Visual Studio
REM ==================================================

cd /d "%PROJECT_DIR%"

where devenv.exe >nul 2>&1

if errorlevel 1 (
    echo FEHLER: devenv.exe wurde nicht im PATH gefunden.
    pause
    exit /b 1
)

start "" devenv.exe "%PROJECT_DIR%"

endlocal
exit /b 0
