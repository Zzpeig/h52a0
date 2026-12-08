@echo off 
rem  Package app firmware for U-disk upgrade. 
rem  Input : D:\H52A0_KeilOutPut\OutPut\GD32F470.bin (Keil build output) 
rem  Output: this script's folder -> GD32F470.bin + AuthApp.bin 
rem  NOTE: make_sha256.ps1 must be in the same folder as this bat. 
if not exist "D:\H52A0_KeilOutPut\OutPut\GD32F470.bin" ( 
  echo [ERR] GD32F470.bin not found. Build the project first. 
  pause 
  exit /b 
) 
if not exist "%~dp0make_sha256.ps1" ( 
  echo [ERR] make_sha256.ps1 not found next to this bat. 
  pause 
  exit /b 
) 
echo [1/2] copy GD32F470.bin ... 
copy /Y "D:\H52A0_KeilOutPut\OutPut\GD32F470.BIN" "%~dp0GD32F470.bin" 
echo [2/2] generate AuthApp.bin ... 
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0make_sha256.ps1" "%~dp0GD32F470.bin" 
if errorlevel 1 ( 
  echo FAILED. 
  pause 
  exit /b 
) 
echo Done. Copy to U-disk root: GD32F470.bin + AuthApp.bin 
pause
