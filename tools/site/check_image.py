#!/usr/bin/env python3
"""Sanity-checks a complete ESP32-S3 flash image (bootloader at 0x0, partition table at 0x8000, boot_app0 at 0xE000, app at 0x10000).
    python3 tools/site/check_image.py nou-merged.bin
Catches the mistakes that would make a web flash useless: wrong chip, wrong offsets, truncated image."""
import struct, sys

ESP32S3 = 0x0009
path = sys.argv[1] if len(sys.argv) > 1 else None
if not path:
    sys.exit('usage: check_image.py IMAGE')
data = open(path, 'rb').read()
problems = []

def header(off, what):
    if len(data) < off + 24:
        problems.append('%s: image ends before 0x%X' % (what, off)); return
    magic, segs = data[off], data[off + 1]
    chip = struct.unpack_from('<H', data, off + 12)[0]
    if magic != 0xE9:
        problems.append('%s at 0x%X: image magic is 0x%02X, expected 0xE9' % (what, off, magic))
    elif chip != ESP32S3:
        problems.append('%s at 0x%X: chip id 0x%04X is not ESP32-S3 (0x0009)' % (what, off, chip))
    elif not 1 <= segs <= 16:
        problems.append('%s at 0x%X: implausible segment count %d' % (what, off, segs))

if not 0x20000 < len(data) <= 16 * 1024 * 1024:
    problems.append('image size %d bytes is outside 128 KB .. 16 MB' % len(data))
header(0x0, 'bootloader')
if len(data) > 0x8002 and data[0x8000:0x8002] != b'\xaa\x50':
    problems.append('partition table magic (0xAA 0x50) not found at 0x8000')
header(0x10000, 'application')
if problems:
    for p in problems:
        print('IMAGE PROBLEM: ' + p, file=sys.stderr)
    sys.exit(1)
print('image ok: %d bytes, ESP32-S3 bootloader, partition table and application present' % len(data))
