@echo off 
rem One-shot font flash for H52A0 target board (J-Link Commander). 
rem Flashes User\MenuItem\f1216.BIN to 0x080A0000, verifies, then resets and runs. 
rem Source of f1216.BIN: FontMaker02 GUI output. For U-disk upgrade use make_font.bat. 
if not exist "E:\H52A0_FreeRtos\User\MenuItem\f1216.BIN" ( 
  echo [ERR] f1216.BIN not found. Generate it with FontMaker02 GUI first. 
  pause 
  exit /b 
) 
echo Flashing font to 0x080A0000 ... 
"E:\Program Files\SEGGER\JLink\JLink.exe" -device GD32F470ZI -if SWD -speed 4000 -CommanderScript "%~dp0_font_flash.jlink" 
if errorlevel 1 ( 
  echo FAILED. Check J-Link connection. 
  pause 
  exit /b 
) 
echo Done. Font flashed and target reset. 
pause
