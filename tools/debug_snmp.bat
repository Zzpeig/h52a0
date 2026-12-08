setlocal EnableDelayedExpansion
@echo off
REM ============================================================
REM  SNMP 陷阱交互式调试启动器
REM  - 自动拉起 E:\ 的 J-Link GDB Server (V7.92a, 认 GD32F470)
REM  - 连上目标并预置 SNMP 陷阱断点
REM  - 进入交互式 arm-none-eabi-gdb，可下断点/单步/看变量
REM ============================================================

set "JLINK=E:\Program Files\SEGGER\JLink\JLinkGDBServerCL.exe"
set "GDB=E:\arm-gnu-toolchain\src\bin\arm-none-eabi-gdb.exe"
set "ELF=D:\H52A0_KeilOutPut\OutPut\GD32F470.axf"
set "GDBINIT=%~dp0snmp_debug.gdb"
set "DEVICE=GD32F470ZI"

if not exist "%JLINK%" (echo [ERR] 找不到 JLinkGDBServer: %JLINK% & exit /b 1)
if not exist "%GDB%"   (echo [ERR] 找不到 GDB: %GDB% & exit /b 1)
if not exist "%ELF%"  (echo [ERR] 找不到 ELF: %ELF% & exit /b 1)

echo [*] 关闭可能残留的 JLinkGDBServer 进程（避免端口 2331 占用）...
taskkill /f /im JLinkGDBServerCL.exe >nul 2>nul
timeout /t 2 >nul

echo [*] 启动 JLinkGDBServer (%DEVICE%, SWD, 4000kHz, port 2331)...
start "JLinkGDBServer" "%JLINK%" -device %DEVICE% -if SWD -speed 4000 -port 2331 -nogui -singlerun

set /a tries=0
:wait
netstat -an | find "2331" >nul 2>nul
if not errorlevel 1 goto connected
set /a tries+=1
if !tries! geq 20 (echo [ERR] 等待 GDB 端口 2331 超时，请检查 J-Link 连接与板子上电 & exit /b 1)
timeout /t 1 >nul
goto wait

:connected
echo [*] 端口 2331 已就绪，启动交互式 GDB...
echo [*] 目标已 halt。进去后常用: c/continue 跑起来; s/step 单步进入; n/next 单步跳过;
echo [*]                  p snmp_parameters 看 v1/v2c 配置; info break 看断点; q 退出(会关闭 GDB Server)
"%GDB%" -x "%GDBINIT%" "%ELF%"
echo [*] GDB 已退出，JLinkGDBServer 随 -singlerun 关闭。
endlocal
