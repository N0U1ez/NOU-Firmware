"""Replay the display lists written by hostsim into PNG images (pixel-exact primitives,
FreeSans text). Also builds contact sheets for quick review."""
import glob
import os
import sys

from PIL import Image, ImageDraw, ImageFont

import fontmetrics as fm

W, H = 320, 170
SCALE = 2


def rgb(c):
    c = int(c)
    r, g, b = (c >> 11) & 31, (c >> 5) & 63, c & 31
    return (r * 255 // 31, g * 255 // 63, b * 255 // 31)


FONTS = [fm.load(i) for i in range(len(fm.FONTS))]
ADV, ASC = fm.table()


def text_width(font, s):
    return sum(ADV[font][ord(ch) - 32] for ch in s if 32 <= ord(ch) < 127)


def render(lines):
    img = Image.new("RGB", (W, H), (0, 0, 0))
    d = ImageDraw.Draw(img)
    d.fontmode = "1"  # no anti-aliasing, like the bitmap GFX fonts
    for line in lines:
        p = line.rstrip("\n").split(" ")
        op = p[0]
        try:
            if op == "F":
                x, y, w, h, c = map(int, p[1:6])
                if w > 0 and h > 0:
                    d.rectangle([x, y, x + w - 1, y + h - 1], fill=rgb(c))
            elif op == "R":
                x, y, w, h, c = map(int, p[1:6])
                if w > 0 and h > 0:
                    d.rectangle([x, y, x + w - 1, y + h - 1], outline=rgb(c))
            elif op in ("FR", "DR"):
                x, y, w, h, r, c = map(int, p[1:7])
                if w > 0 and h > 0:
                    r = max(0, min(r, w // 2, h // 2))
                    box = [x, y, x + w - 1, y + h - 1]
                    if op == "FR":
                        d.rounded_rectangle(box, radius=r, fill=rgb(c))
                    else:
                        d.rounded_rectangle(box, radius=r, outline=rgb(c))
            elif op == "H":
                x, y, w, c = map(int, p[1:5])
                d.line([(x, y), (x + w - 1, y)], fill=rgb(c))
            elif op == "V":
                x, y, h, c = map(int, p[1:5])
                d.line([(x, y), (x, y + h - 1)], fill=rgb(c))
            elif op == "L":
                x0, y0, x1, y1, c = map(int, p[1:6])
                d.line([(x0, y0), (x1, y1)], fill=rgb(c))
            elif op in ("FC", "DC"):
                x, y, r, c = map(int, p[1:5])
                box = [x - r, y - r, x + r, y + r]
                if op == "FC":
                    d.ellipse(box, fill=rgb(c))
                else:
                    d.ellipse(box, outline=rgb(c))
            elif op == "FT":
                x0, y0, x1, y1, x2, y2, c = map(int, p[1:8])
                d.polygon([(x0, y0), (x1, y1), (x2, y2)], fill=rgb(c))
            elif op == "P":
                x, y, c = map(int, p[1:4])
                d.point((x, y), fill=rgb(c))
            elif op == "T":
                parts = line.rstrip("\n").split(" ", 6)
                x, y, datum, c, font = map(int, parts[1:6])
                s = parts[6] if len(parts) > 6 else ""
                w = text_width(font, s)
                a = ASC[font]
                base = y + a
                if datum in (3, 4, 5):      # middle datums
                    base -= a // 2
                elif datum in (6, 7, 8):    # bottom datums
                    base -= a
                x0 = x
                if datum in (1, 4, 7):
                    x0 = x - w // 2
                elif datum in (2, 5, 8):
                    x0 = x - w
                cx = x0
                for ch in s:
                    if 32 <= ord(ch) < 127:
                        d.text((cx, base), ch, font=FONTS[font], fill=rgb(c), anchor="ls")
                        cx += ADV[font][ord(ch) - 32]
        except Exception as e:  # keep rendering, but never silently
            print("render error on line:", line.strip(), "->", e)
    return img


def main():
    files = sorted(glob.glob("out/*.ops"))
    tiles = []
    for f in files:
        name = os.path.splitext(os.path.basename(f))[0]
        img = render(open(f).read().splitlines())
        big = img.resize((W * SCALE, H * SCALE), Image.NEAREST)
        big.save("out/%s.png" % name)
        tiles.append((name, big))
    print("[render] %d images" % len(tiles))
    # contact sheets: 2 columns x 4 rows per sheet
    label_h = 18
    cols, rows = 2, 4
    per = cols * rows
    lab = ImageFont.truetype(os.path.join(fm.FONT_DIR, "FreeSans.ttf"), 13)
    for s in range(0, len(tiles), per):
        chunk = tiles[s:s + per]
        sheet = Image.new("RGB", (cols * (W * SCALE + 10) + 10, rows * (H * SCALE + label_h + 10) + 10), (60, 60, 64))
        d = ImageDraw.Draw(sheet)
        for i, (name, im) in enumerate(chunk):
            cx = 10 + (i % cols) * (W * SCALE + 10)
            cy = 10 + (i // cols) * (H * SCALE + label_h + 10)
            d.text((cx, cy), name, font=lab, fill=(230, 230, 230))
            sheet.paste(im, (cx, cy + label_h))
        sheet.save("out/sheet_%02d.png" % (s // per))
    print("[render] sheets:", (len(tiles) + per - 1) // per)


if __name__ == "__main__":
    main()
