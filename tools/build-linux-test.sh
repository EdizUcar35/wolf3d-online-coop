#!/usr/bin/env bash
# Native Linux test build (headless smoke tests in the cloud workspace).
# Needs: g++, pip install pysdl2-dll, SDL2 headers in $SDLINC.
set -euo pipefail
VARIANT=${1:-VERSION_WOLF3D}
OUT=${2:-w3d-test}
ROOT=$(cd "$(dirname "$0")/.." && pwd)
. "$ROOT/tools/env.sh"
SRC=$ROOT/splitwolf
SDLINC=${SDLINC:-$HOME/.cache/splitwolf-sdk/linuxinc}
SDLLIB=$("$PY" -c "import sdl2dll; print(sdl2dll.get_dllpath())")

SRCS="fmopl id_ca id_in id_pm id_sd id_us_1 id_vh id_vl id_lwmp id_lwex signon
wl_act1 wl_act2 wl_agent wl_atmos wl_cloudsky wl_debug wl_draw wl_floorceiling
wl_game wl_inter wl_main wl_menu wl_parallax wl_play wl_state wl_text wl_shade
wl_dir3dspr wl_autoplay wl_mutantremap wl_zombieremap lw_vec lw_misc lw_stream lw_nettest lw_net lw_netsock lw_overlay lw_coop"

OBJ=$ROOT/build/obj-$OUT
mkdir -p "$OBJ"
pids=()
for f in $SRCS; do
  ( g++ -std=gnu++14 -O1 -g -w -fpermissive -Wno-narrowing -D$VARIANT -DSW_TEST -DNET_TEST \
      -DDATADIR='""' -I"$SDLINC" -I"$SDLINC/SDL2" -c "$SRC/$f.cpp" -o "$OBJ/$f.o" 2> "$OBJ/$f.err" \
      || { echo "FAIL $f"; head -20 "$OBJ/$f.err"; exit 1; } ) &
  pids+=($!)
  if [ ${#pids[@]} -ge "$JOBS" ]; then wait "${pids[0]}"; pids=("${pids[@]:1}"); fi
done
for p in "${pids[@]}"; do wait "$p"; done
g++ "$OBJ"/*.o -L"$SDLLIB" -l:libSDL2-2.0.so -l:libSDL2_mixer-2.0.so -Wl,-rpath,"$SDLLIB" -o "$ROOT/build/$OUT"
echo "built $ROOT/build/$OUT"
