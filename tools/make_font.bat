@echo off 
rem  Package font files for U-disk upgrade. 
rem  Input : E:\H52A0_FreeRtos\User\MenuItem\f1216.BIN (FontMaker02 GUI output) 
rem  Output: this script's folder -> font.bin + AuthFont.bin 
rem  NOTE: make_font_sha256.ps1 must be in the same folder as this bat. 
if not exist "E:\H52A0_FreeRtos\User\MenuItem\f1216.BIN" ( 
  echo [ERR] f1216.BIN not found. Generate it with FontMaker02 GUI first. 
  pause 
  exit /b 
) 
if not exist "%~dp0make_font_sha256.ps1" ( 
  echo [ERR] make_font_sha256.ps1 not found next to this bat. 
  pause 
  exit /b 
) 
echo [1/2] copy f1216.BIN ... 
copy /Y "E:\H52A0_FreeRtos\User\MenuItem\f1216.BIN" "%~dp0font.bin" 
echo [2/2] generate AuthFont.bin ... 
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0make_font_sha256.ps1" "%~dp0font.bin" 
if errorlevel 1 ( 
  echo FAILED. 
  pause 
  exit /b 
) 
echo Done. Copy to U-disk root: font.bin + AuthFont.bin 
pause
