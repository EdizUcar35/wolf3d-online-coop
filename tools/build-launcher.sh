#!/usr/bin/env bash
# Builds the Windows launcher (Wolf3D-Coop.exe) with zig (pip install ziglang).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/.." && pwd)
. "$ROOT/tools/env.sh"
SRC=$ROOT/tools/launcher
mkdir -p "$ROOT/build"
cd "$SRC"
"$PY" -m ziglang cc -target x86-windows-gnu -O2 -municode -Wl,--subsystem,windows \
  -Wall -Wno-unused-parameter launcher.c launcher.rc \
  -luser32 -lgdi32 -lcomctl32 -lcomdlg32 -lshell32 -lkernel32 \
  -o "$ROOT/build/Wolf3D-Coop.exe"
echo "built $ROOT/build/Wolf3D-Coop.exe"
