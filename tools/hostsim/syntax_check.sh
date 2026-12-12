#!/usr/bin/env bash
# Compiles every firmware source on its own with -fsyntax-only (fast error list).
cd "$(dirname "$0")"
ROOT=../..
FLAGS="-std=gnu++17 -Wall -Wextra -Wno-unused-parameter -fsyntax-only -Istubs -I$ROOT/src \
  -DTFT_WIDTH=170 -DTFT_HEIGHT=320 -DTFT_MOSI=9 -DTFT_MISO=10 -DTFT_SCLK=11 -DTFT_CS=41 -DTFT_DC=16 -DTFT_RST=40 \
  -DNOU_VERSION_STR=\"0.2.0-dev\""
fail=0
for f in $(find $ROOT/src -name '*.cpp' ! -name main.cpp | sort); do
  out=$(g++ $FLAGS "$f" 2>&1)
  if [ -n "$out" ]; then echo "=== $f"; echo "$out" | head -${LINES_PER_FILE:-14}; fail=1; fi
done
exit $fail
