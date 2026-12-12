#!/usr/bin/env bash
# Host check: compile every NOU source file (except main.cpp) with warnings enabled and
# AddressSanitizer/UBSan against the stubs, run the scripted UI session, render PNGs.
set -euo pipefail
cd "$(dirname "$0")"
ROOT=../..
FLAGS="-std=gnu++17 -Wall -Wextra -Wno-unused-parameter -g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer \
  -Istubs -I$ROOT/src \
  -DTFT_WIDTH=170 -DTFT_HEIGHT=320 -DTFT_MOSI=9 -DTFT_MISO=10 -DTFT_SCLK=11 -DTFT_CS=41 -DTFT_DC=16 -DTFT_RST=40 \
  -DNOU_VERSION_STR=\"0.2.0-dev\" -DNOU_TLS_BUNDLE=1"
SRCS=$(find $ROOT/src -name '*.cpp' ! -name main.cpp)
python3 fontmetrics.py >/dev/null
rm -rf out && mkdir -p out
# build the binary in /tmp (some mounts forbid executing files)
BIN=${TMPDIR:-/tmp}/nou_hostsim
g++ $FLAGS sim_main.cpp $SRCS -o "$BIN"
"$BIN"
for m in nvsfail nobuffer nosd safe; do
  mkdir -p out/_$m
  (cd out && "$BIN" $m >/tmp/nou_$m.log 2>&1 && tail -1 /tmp/nou_$m.log) || { echo "mode $m FAILED"; tail -20 /tmp/nou_$m.log; exit 1; }
done
python3 render.py
