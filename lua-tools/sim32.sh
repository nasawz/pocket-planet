#!/bin/bash
# 在 32 位环境里编译模拟器并运行测试：lua-tools/sim32.sh lua-tools/test_timer.py 输出文件夹
set -euo pipefail; cd "$(dirname "$0")/.."; X=firmware/src/xh_lua; OUT="$(cd "$2" && pwd)"
docker image inspect xiaohong-sim32:22.04 >/dev/null 2>&1 || docker build --platform linux/amd64 -t xiaohong-sim32:22.04 -f build-env/Dockerfile.sim32 build-env
exec docker run --rm --platform linux/amd64 -v "$PWD:/w" -v "$OUT:/out" -w /w xiaohong-sim32:22.04 sh -c "gcc -m32 -O1 -D_GNU_SOURCE -I$X lua-tools/sim.c $X/xh_core.c $X/xh_gfx.c $X/xh_store.c $X/xh_planet.c $X/xh_sound.c $X/lua/*.c -lm -lutil -lpthread -o /tmp/sim && XH_SIM=/tmp/sim HOME=/tmp python3 $1 /out"
