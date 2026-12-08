@echo off
chcp 65001 >nul
set "UV_EXE=E:\Keil_v5\UV4\UV4.exe"
set "PROJ_FILE=%~dp0Projects\MDK-ARM\GD32F470.uvprojx"
set "LOG_FILE=%~dp0keil_build_log.txt"

:: 清空旧日志
echo. > "%LOG_FILE%"
echo 【开始编译Keil工程】>> "%LOG_FILE%"
echo 工程路径：%PROJ_FILE% >> "%LOG_FILE%"
echo ============================================== >> "%LOG_FILE%"

:: 执行Keil编译
"%UV_EXE%" -j0 -b "%PROJ_FILE%" -o "%LOG_FILE%"

:: 读取日志并输出到当前终端
echo.
echo ----------------------编译日志----------------------
type "%LOG_FILE%"
echo ----------------------------------------------------
echo 编译日志文件路径：%LOG_FILE%
pause