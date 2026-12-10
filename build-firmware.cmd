@echo off
setlocal
cd /d "%~dp0firmware"
set "SDK=%LOCALAPPDATA%\Temp\opencode\ballclock-toolchain"
if exist "%SDK%\python\python.exe" (
  set "PLATFORMIO_CORE_DIR=%SDK%\platformio"
  "%SDK%\python\python.exe" -m platformio run
) else (
  call pio run
)
if errorlevel 1 exit /b 1
copy /y .pio\build\d1_mini\firmware.bin firmware.bin
echo Firmware built. This command does NOT upload to the clock.
