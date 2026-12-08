@echo off
chcp 65001 >nul
set "UV_EXE=E:\Keil_v5\UV4\UV4.exe"
set "PROJ_FILE=%~dp0..\Projects\MDK-ARM\GD32F470.uvprojx"
set "LOG_FILE=%~dp0..\keil_build_log.txt"

REM ============================================================
REM Incremental build (Build / -b)
REM Convention (see memory: Keil build convention):
REM   - Use incremental build when no file added/removed.
REM   - After adding/removing a file, use build_keil_full.bat
REM   - Always call tools\build_num.bat before build to bump number
REM ============================================================

echo. > "%LOG_FILE%"
echo [Build] Incremental Build >> "%LOG_FILE%"
echo Project: %PROJ_FILE% >> "%LOG_FILE%"
echo ============================================== >> "%LOG_FILE%"

REM Bump build number before compile
call "%~dp0build_num.bat"

REM Run Keil incremental build (serial, no -j to avoid via-file race)
"%UV_EXE%" -b "%PROJ_FILE%" -o "%LOG_FILE%"

REM Print log to terminal
echo.
echo ---------------------- Build Log ----------------------
type "%LOG_FILE%"
echo -------------------------------------------------------
echo Log file: %LOG_FILE%
