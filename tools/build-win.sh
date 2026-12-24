#!/usr/bin/env bash
# Compile SplitWolf for 32-bit Windows with zig (pip install ziglang), on Linux
# or on Windows in Git Bash.
# Usage: tools/build-win.sh VERSION_WOLF3D splitwolf-wolf3d
#        tools/build-win.sh --test VERSION_WOLF3D w3d-test
# --test adds the test hooks (as in build-linux-test.sh, for
# tools/test/net-pair.sh): never give such an exe to players.
set -euo pipefail
DEFS=
if [ "${1:-}" = --test ]; then
  shift
  DEFS="-DSW_TEST -DNET_TEST"
fi
# export-vanilla.sh rewrites these defaults
VARIANT=${1:-VERSION_WOLF3D}
OUT=${2:-splitwolf-wolf3d}
if [ -n "$DEFS" ]; then
  OUT=${2:-w3d-test}
fi
ROOT=$(cd "$(dirname "$0")/.." && pwd)
. "$ROOT/tools/env.sh"
SRC=$ROOT/splitwolf
SDK=${SDK:-$HOME/.cache/splitwolf-sdk}
SDL_V=2.30.11
MIX_V=2.8.1

if [ ! -d "$SDK/SDL2-$SDL_V" ]; then
  mkdir -p "$SDK"
  curl -sSL "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_V/SDL2-devel-$SDL_V-mingw.tar.gz" | tar xz -C "$SDK"
  curl -sSL "https://github.com/libsdl-org/SDL_mixer/releases/download/release-$MIX_V/SDL2_mixer-devel-$MIX_V-mingw.tar.gz" | tar xz -C "$SDK"
fi
"$PY" -m ziglang version >/dev/null

T=i686-w64-mingw32
INC="-I$SDK/SDL2-$SDL_V/$T/include/SDL2 -I$SDK/SDL2_mixer-$MIX_V/$T/include/SDL2"
L=$SDK/SDL2-$SDL_V/$T/lib
LM=$SDK/SDL2_mixer-$MIX_V/$T/lib

SRCS="fmopl id_ca id_in id_pm id_sd id_us_1 id_vh id_vl id_lwmp id_lwex signon
wl_act1 wl_act2 wl_agent wl_atmos wl_cloudsky wl_debug wl_draw wl_floorceiling
wl_game wl_inter wl_main wl_menu wl_parallax wl_play wl_state wl_text wl_shade
wl_dir3dspr wl_autoplay wl_mutantremap wl_zombieremap lw_vec lw_misc lw_stream lw_nettest lw_net lw_netsock lw_overlay lw_coop"

OBJ=$ROOT/build/obj-$OUT
mkdir -p "$OBJ" "$ROOT/build"
pids=()
for f in $SRCS; do
  ( "$PY" -m ziglang c++ -target x86-windows-gnu -std=gnu++14 -O2 -w \
      -Wno-c++11-narrowing -D$VARIANT $DEFS -DDATADIR='""' $INC \
      -c "$SRC/$f.cpp" -o "$OBJ/$f.o" 2> "$OBJ/$f.err" || { echo "FAIL $f"; head -20 "$OBJ/$f.err"; exit 1; } ) &
  pids+=($!)
  if [ ${#pids[@]} -ge "$JOBS" ]; then wait "${pids[0]}"; pids=("${pids[@]:1}"); fi
done
for p in "${pids[@]}"; do wait "$p"; done

"$PY" -m ziglang c++ -target x86-windows-gnu -fuse-ld=lld "$OBJ"/*.o \
  "$L/libSDL2main.a" "$L/libSDL2.dll.a" "$LM/libSDL2_mixer.dll.a" -lshell32 -lws2_32 \
  -o "$ROOT/build/$OUT.exe"
cp "$SDK/SDL2-$SDL_V/$T/bin/SDL2.dll" "$SDK/SDL2_mixer-$MIX_V/$T/bin/SDL2_mixer.dll" "$ROOT/build/"
echo "built $ROOT/build/$OUT.exe"
