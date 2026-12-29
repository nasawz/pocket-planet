#!/bin/bash
# 只刷应用分区，不动引导、分区表和配置区。用法: ./flash.sh firmware/xxx.fwpkg [串口]
set -euo pipefail
cd "$(dirname "$0")"
FW="${1:?用法: ./flash.sh firmware/xxx.fwpkg [串口]}"; PORT="${2:-}"
[ -f "$FW" ] || { echo "找不到固件: $FW"; exit 1; }
if [ -z "$PORT" ]; then
  shopt -s nullglob; P=(/dev/cu.usbserial* /dev/cu.wchusbserial*)
  [ ${#P[@]} -eq 1 ] || { echo "找到 ${#P[@]} 个串口，请手动指定: ${P[*]:-无}"; exit 1; }
  PORT="${P[0]}"
fi
echo "固件: $FW"; echo "串口: $PORT"
./xh.py ping || echo "注意：这台设备没有回应。可能没开机，也可能是另一台原厂小鸿，继续会覆盖它原来的应用（没有备份）。"
echo "看到“请复位设备”后，同时按音量+ 和音量- 再松开（30 秒内）。写入时不要拔线。"
exec ./xh.py with-lock ws63flash/target/release/ws63flash -p "$PORT" -b 460800 -v 0 flash "$FW" root_loaderboot_sign.bin ws63-liteos-app-sign.bin
