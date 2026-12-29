#!/bin/bash
set -e; cd "$(dirname "$0")"; X=../firmware/src/xh_lua
python3 $X/gen_default.py $X/default_app.lua > $X/xh_default_app.h
cc -g -O1 -Wall -Wextra -Wno-unused-parameter -fsanitize=address,undefined -fno-sanitize-recover=undefined -DLUA_MEM_LIMIT=180224 -I$X sim.c $X/xh_core.c $X/xh_gfx.c $X/xh_store.c $X/xh_planet.c $X/xh_sound.c $X/lua/*.c -lm -o sim
