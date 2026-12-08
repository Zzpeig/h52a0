@echo off
rem One-shot app download for H52A0 target board (J-Link Commander).
rem Loads Keil output GD32F470.bin to 0x08004000 (app region ONLY:
rem bootloader 0x08000000/params 0x08080000..0x08082000/font 0x080A0000 untouched),
rem then verifies, resets and runs. No erase command: J-Link erases affected
rem sectors of the loaded range only.
rem Source bin: tools\build_keil.bat output (D:\H52A0_KeilOutPut\OutPut\GD32F470.bin).
if not exist "D:\H52A0_KeilOutPut\OutPut\GD32F470.bin" (
  echo [ERR] GD32F470.bin not found. Build first: tools\build_keil.bat
  pause
  exit /b
)
echo Downloading app to 0x08004000 ...
"E:\Program Files\SEGGER\JLink\JLink.exe" -device GD32F470ZI -if SWD -speed 4000 -CommanderScript "%~dp0_download.jlink"
if errorlevel 1 (
  echo FAILED. Check J-Link connection and target power.
  pause
  exit /b
)
echo Done. App downloaded, verified and running.
pause
