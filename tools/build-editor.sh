#!/usr/bin/env bash
# Builds the map editor (splitwolf-editor).
#   tools/build-editor.sh          Windows exe with zig -> build/splitwolf-editor.exe
#                                  (needs SDL2.dll next to it, like the game)
#   tools/build-editor.sh linux    native build for tests -> build/splitwolf-editor
# The tables (tables_wl6.inc, tables_sod.inc) come from the engine headers:
# tools/editor/gen/gen.sh regenerates them.
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
. "$ROOT/tools/env.sh"
mkdir -p "$ROOT/build"
E=$ROOT/tools/editor
W=$ROOT/tools/wolfmod
SRCS="$E/editor.cpp $E/wolfgfx.cpp $E/mapinfo.cpp $E/mapcheck.cpp $E/view3d.cpp $W/wolfdata.cpp $W/wolfcommon.cpp"
if [ "${1:-}" = linux ]; then
  SDLINC=${SDLINC:-$HOME/.cache/splitwolf-sdk/linuxinc}
  SDLLIB=$("$PY" -c "import sdl2dll; print(sdl2dll.get_dllpath())")
  g++ -std=c++17 -O2 -Wall -I"$E" -I"$W" -I"$SDLINC/SDL2" -I"$SDLINC" $SRCS \
    -L"$SDLLIB" -l:libSDL2-2.0.so -Wl,-rpath,"$SDLLIB" -o "$ROOT/build/splitwolf-editor"
  echo "built $ROOT/build/splitwolf-editor"
else
  SDK=${SDK:-$HOME/.cache/splitwolf-sdk}
  T=i686-w64-mingw32
  S=$SDK/SDL2-2.30.11/$T
  "$PY" -m ziglang c++ -target x86-windows-gnu -std=c++17 -O2 -Wall -I"$E" -I"$W" \
    -I"$S/include/SDL2" $SRCS "$S/lib/libSDL2main.a" "$S/lib/libSDL2.dll.a" \
    -lshell32 -Wl,--subsystem,windows -o "$ROOT/build/splitwolf-editor.exe"
  echo "built $ROOT/build/splitwolf-editor.exe"
fi
