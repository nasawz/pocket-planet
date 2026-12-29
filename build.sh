#!/bin/bash
# 编译固件（只在电脑上运行，不碰设备）。用法: ./build.sh [输出名]
set -euo pipefail
cd "$(dirname "$0")"; mkdir -p build-env/logs firmware; ROOT="$PWD"; NAME="${1:-my_firmware}"
docker image inspect xiaohong-build:22.04 >/dev/null 2>&1 || docker build --platform linux/amd64 -t xiaohong-build:22.04 build-env
echo "编译中，约 1 分钟（首次约 5 分钟）..."
if ! docker run --rm --platform linux/amd64 --cpus 6 --memory 6g -v "$ROOT/xiaohong-fbb_ws63:/sdk" -w /sdk/src \
    xiaohong-build:22.04 python3 build.py ws63-liteos-app > build-env/logs/compile.log 2>&1; then
  grep -nE "error|undefined reference" build-env/logs/compile.log | head -20; echo "编译失败，完整日志: build-env/logs/compile.log"; exit 1
fi
SIZE=$(stat -f %z xiaohong-fbb_ws63/src/output/ws63/acore/ws63-liteos-app/ws63-liteos-app-sign.bin)
LIMIT=$((0x1F0000)) # flash 0x230000 + this = 0x420000, where the installed pack starts (PACK_FLASH in xh_port_ws63.c)
[ "$SIZE" -le "$LIMIT" ] || { echo "固件太大：$SIZE 字节，超过 $LIMIT，会盖住已安装的游戏"; exit 1; }
echo "固件 $SIZE 字节，还剩 $((LIMIT - SIZE)) 字节"
cp xiaohong-fbb_ws63/src/output/ws63/fwpkg/ws63-liteos-app/ws63-liteos-app_load_only.fwpkg "firmware/$NAME.fwpkg"
echo "完成: firmware/$NAME.fwpkg"
tools/sdk.sh save # 让仓库里的源码和刚编译的一致
