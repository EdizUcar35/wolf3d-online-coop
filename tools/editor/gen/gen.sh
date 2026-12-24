#!/usr/bin/env bash
# Regenerates tools/editor/tables_wl6.inc and tables_sod.inc from the engine
# headers. Linux: g++, SDL2 headers as for tools/build-linux-test.sh. Windows
# (Git Bash): zig and the SDL2 package that tools/build-win.sh downloads.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
. "$ROOT/tools/env.sh"
SRC=$ROOT/splitwolf
if [ -n "$ON_WINDOWS" ]; then
  SDK=${SDK:-$HOME/.cache/splitwolf-sdk}
  T=i686-w64-mingw32
  CXX=("$PY" -m ziglang c++ -target x86-windows-gnu -Wno-c++11-narrowing -DSDL_MAIN_HANDLED
       -I"$SDK/SDL2-2.30.11/$T/include/SDL2" -I"$SDK/SDL2_mixer-2.8.1/$T/include/SDL2")
else
  SDLINC=${SDLINC:-$HOME/.cache/splitwolf-sdk/linuxinc}
  CXX=(g++ -fpermissive -I"$SDLINC" -I"$SDLINC/SDL2")
fi
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
awk '/statinfo_t statinfo\[\] =/{f=1;next} f&&/^};/{exit} f&&!/^{/' "$SRC/wl_act1.cpp" > "$T/statinfo_body.inc"
for v in "VERSION_WOLF3D wl6" "VERSION_SPEAR sod"; do
  set -- $v
  "${CXX[@]}" -std=gnu++14 -w -D$1 -DDATADIR='""' -I"$SRC" -I"$T" \
    "$HERE/gen_tables.cpp" -o "$T/gen_$2.exe"
  "$T/gen_$2.exe" "$2" | tr -d '\r' > "$HERE/../tables_$2.inc"
  echo "wrote tables_$2.inc"
done
