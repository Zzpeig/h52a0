@echo off
rem One-shot reset for H52A0 target board (J-Link, device given on cmdline: no device dialog).
rem Usage: double-click this file, or run: reset_target.bat
rem Note: -autoconnect is NOT supported by the bundled V4.96d Commander; do not add it.
"E:\Program Files\SEGGER\JLink\JLink.exe" -device GD32F470ZI -if SWD -speed 4000 -CommanderScript "%~dp0_reset.jlink"
