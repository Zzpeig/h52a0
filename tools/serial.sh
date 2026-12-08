#!/bin/bash
# serial.sh — 串口读写工具
# 用法: serial.sh read <port_number>       # 读取串口
#       serial.sh write <port_number> <text>  # 发送

PORT="${1:-14}"   # COM14 默认

if [ "$1" = "read" ]; then
  PORT="${2:-14}"
  DEV="/dev/ttyS$((PORT - 1))"
  stty -F "$DEV" 9600 cs8 -cstopb -parenb -ixon raw 2>/dev/null
  timeout 3 cat "$DEV" 2>/dev/null
elif [ "$1" = "write" ]; then
  PORT="$2"
  DEV="/dev/ttyS$((PORT - 1))"
  stty -F "$DEV" 9600 cs8 -cstopb -parenb -ixon raw 2>/dev/null
  echo -ne "${3}\r\n" > "$DEV" 2>/dev/null
  echo "Sent: $3"
else
  echo "serial.sh: serial port reader/writer"
  echo "  serial.sh read [port=14]     — read for 3s"
  echo "  serial.sh write <port> <text> — send text"
fi
