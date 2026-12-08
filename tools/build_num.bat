@echo off
chcp 65001 >nul
REM ============================================================
REM build_num.bat - auto increment SYS_BUILD_NUM
REM Called by Keil "Before Build/Rebuild" or by build_keil.bat
REM ============================================================

set "SCRIPT_DIR=%~dp0"
set "ROOT_DIR=%SCRIPT_DIR%.."
set "HFILE=%ROOT_DIR%\User\build_num.h"

if not exist "%HFILE%" (
    echo #ifndef __BUILD_NUM_H > "%HFILE%"
    echo #define __BUILD_NUM_H >> "%HFILE%"
    echo #define SYS_BUILD_NUM 1 >> "%HFILE%"
    echo #endif // __BUILD_NUM_H >> "%HFILE%"
    exit /b 0
)

powershell -NoProfile -Command "$f='%HFILE%'; $t=Get-Content $f -Raw; if($t -match 'SYS_BUILD_NUM\s+(\d+)'){ $n=[uint32]$Matches[1]+1; $t=$t.Replace('SYS_BUILD_NUM '+$Matches[1],'SYS_BUILD_NUM '+$n); Set-Content -Path $f -Value $t -NoNewline; Write-Host ('[build_num] SYS_BUILD_NUM -> '+$n); } else { Write-Host '[build_num] SYS_BUILD_NUM not found'; }"

exit /b 0
