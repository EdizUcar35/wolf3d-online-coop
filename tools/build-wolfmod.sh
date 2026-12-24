#!/usr/bin/env bash
# Builds wolfmod (adds mods and maps for the launcher).
#   tools/build-wolfmod.sh          Windows console exe with zig -> build/wolfmod.exe
#   tools/build-wolfmod.sh linux    native build for tests       -> build/wolfmod
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
. "$ROOT/tools/env.sh"
SRC=$ROOT/tools/wolfmod
OBJ=$ROOT/build/obj-wolfmod-${1:-win}
mkdir -p "$OBJ"
if [ "${1:-}" = linux ]; then
  gcc -O2 -w -c "$SRC/third_party/miniz/miniz.c" -o "$OBJ/miniz.o"
  g++ -O2 -std=c++17 -Wall -I"$SRC" "$SRC/wolfmod.cpp" "$SRC/wolfdata.cpp" "$SRC/wolfcommon.cpp" "$OBJ/miniz.o" \
    -o "$ROOT/build/wolfmod"
  echo "built $ROOT/build/wolfmod"
else
  "$PY" -m ziglang cc -target x86-windows-gnu -O2 -w -c "$SRC/third_party/miniz/miniz.c" -o "$OBJ/miniz.o"
  "$PY" -m ziglang c++ -target x86-windows-gnu -O2 -std=c++17 -municode -Wall \
    -I"$SRC" "$SRC/wolfmod.cpp" "$SRC/wolfdata.cpp" "$SRC/wolfcommon.cpp" "$OBJ/miniz.o" \
    -static -o "$ROOT/build/wolfmod.exe"
  echo "built $ROOT/build/wolfmod.exe"
fi
