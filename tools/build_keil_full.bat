@echo off
chcp 65001 >nul
set "UV_EXE=E:\Keil_v5\UV4\UV4.exe"
set "PROJ_FILE=%~dp0..\Projects\MDK-ARM\GD32F470.uvprojx"
set "LOG_FILE=%~dp0..\keil_build_log.txt"

REM ============================================================
REM Full rebuild (Rebuild All / -r)
REM Convention (see memory: Keil build convention):
REM   - After adding/removing a source file, must do full rebuild
REM     once to avoid linking stale .o objects.
REM   - If no file added/removed, use incremental build_keil.bat
REM   - Always call tools\build_num.bat before build to bump number
REM ============================================================

echo. > "%LOG_FILE%"
echo [Build] Full Rebuild All >> "%LOG_FILE%"
echo Project: %PROJ_FILE% >> "%LOG_FILE%"
echo ============================================== >> "%LOG_FILE%"

REM Bump build number before compile
call "%~dp0build_num.bat"

REM Run Keil full rebuild (serial, no -j to avoid via-file race on clean)
"%UV_EXE%" -r "%PROJ_FILE%" -o "%LOG_FILE%"

REM Print log to terminal
echo.
echo ---------------------- Build Log ----------------------
type "%LOG_FILE%"
echo -------------------------------------------------------
echo Log file: %LOG_FILE%
