#!/usr/bin/env bash
# Regenerates tools/editor/tables_wl6.inc and tables_sod.inc from the engine
# headers (Linux, g++, SDL2 headers as for tools/build-linux-test.sh).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../.." && pwd)
SRC=$ROOT/splitwolf
SDLINC=${SDLINC:-$HOME/.cache/splitwolf-sdk/linuxinc}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
awk '/statinfo_t statinfo\[\] =/{f=1;next} f&&/^};/{exit} f&&!/^{/' "$SRC/wl_act1.cpp" > "$T/statinfo_body.inc"
for v in "VERSION_WOLF3D wl6" "VERSION_SPEAR sod"; do
  set -- $v
  g++ -std=gnu++14 -w -fpermissive -D$1 -DDATADIR='""' -I"$SRC" -I"$T" \
    -I"$SDLINC" -I"$SDLINC/SDL2" "$HERE/gen_tables.cpp" -o "$T/gen_$2"
  "$T/gen_$2" "$2" > "$HERE/../tables_$2.inc"
  echo "wrote tables_$2.inc"
done
