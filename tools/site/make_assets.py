#!/usr/bin/env python3
"""Builds the website's images from the simulator screenshots in docs/screens (re-run after the UI changes).

    python3 tools/site/make_assets.py          # needs Pillow and GNU FreeSans

Writes site/assets/img/{logo.svg,favicon.svg,hero.png,og.png,screens/*.png}.
"""
import os, sys
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, 'docs', 'screens')
OUT = os.path.join(ROOT, 'site', 'assets', 'img')
os.makedirs(os.path.join(OUT, 'screens'), exist_ok=True)

BLUE, SKY, CYAN = '#3b82f6', '#38bdf8', '#22d3ee'

LOGO = '''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 190 76" role="img" aria-label="NOU Firmware">
  <defs><linearGradient id="g" x1="0" y1="0" x2="190" y2="0" gradientUnits="userSpaceOnUse">
    <stop offset="0" stop-color="%s"/><stop offset="0.55" stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient></defs>
  <g fill="none" stroke="url(#g)" stroke-width="12" stroke-linejoin="miter">
    <path d="M10 62V10l38 52V10"/>
    <circle cx="98" cy="36" r="27"/>
    <path d="M144 10v28a22 22 0 0 0 44 0V10" transform="translate(-14 0)"/>
  </g>
  <rect x="4" y="70" width="86" height="4" fill="url(#g)"/>
</svg>
''' % (BLUE, SKY, CYAN)

FAVICON = '''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 64 64">
  <rect width="64" height="64" rx="14" fill="#070b12"/>
  <defs><linearGradient id="g" x1="8" y1="0" x2="56" y2="0" gradientUnits="userSpaceOnUse">
    <stop offset="0" stop-color="%s"/><stop offset="1" stop-color="%s"/></linearGradient></defs>
  <g fill="none" stroke="url(#g)" stroke-width="7">
    <path d="M13 46V18l14 28V18"/><circle cx="43" cy="32" r="12"/>
  </g>
</svg>
''' % (BLUE, CYAN)

open(os.path.join(OUT, 'logo.svg'), 'w').write(LOGO)
open(os.path.join(OUT, 'favicon.svg'), 'w').write(FAVICON)

def optimise(img, colors=96):
    return img.convert('RGB').quantize(colors=colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)

# gallery images: 640 x 340 originals, shown at their natural size (crisp pixel UI)
GALLERY = ['root_wireless', 'wifi_analyzer', 'subghz_frequency', 'nfc_tag_info', 'ir_remote', 'files_browser',
           'store_listing', 'web_transfer', 'theme_color_picker', 'game_blocks']
for n in GALLERY:
    im = Image.open(os.path.join(SRC, n + '.png'))
    optimise(im).save(os.path.join(OUT, 'screens', n + '.png'), optimize=True)

# hero: 3 x 2 grid of screens on a dark panel
HERO = ['root_wireless', 'wifi_analyzer', 'subghz_frequency', 'nfc_tag_info', 'store_listing', 'game_blocks']
ims = [Image.open(os.path.join(SRC, n + '.png')).convert('RGB') for n in HERO]
w, h = ims[0].size
pad = 14
sheet = Image.new('RGB', (3 * w + 4 * pad, 2 * h + 3 * pad), (9, 14, 24))
for i, im in enumerate(ims):
    sheet.paste(im, (pad + (i % 3) * (w + pad), pad + (i // 3) * (h + pad)))
sheet = sheet.resize((1200, int(sheet.height * 1200 / sheet.width)), Image.LANCZOS)
optimise(sheet, 128).save(os.path.join(OUT, 'hero.png'), optimize=True)

# social preview 1200 x 630
def font(bold, size):
    p = '/usr/share/fonts/truetype/freefont/FreeSans%s.ttf' % ('Bold' if bold else '')
    return ImageFont.truetype(p, size) if os.path.exists(p) else ImageFont.load_default()

W, H = 1200, 630
og = Image.new('RGB', (W, H), (7, 11, 18))
d = ImageDraw.Draw(og)
for y in range(H):  # soft vertical gradient
    t = y / H
    d.line([(0, y), (W, y)], fill=(int(7 + 8 * t), int(11 + 16 * t), int(18 + 34 * t)))
def ring(cx, cy, r, wdt, col):
    d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=col, width=wdt)
x0, y0, s = 70, 70, 2.1
wdt = int(12 * s)
# N: two stems and a diagonal, drawn as polygons so the joins stay clean
def P(*pts):
    return [(x0 + px * s, y0 + py * s) for px, py in pts]
d.polygon(P((4, 10), (16, 10), (16, 62), (4, 62)), fill=BLUE)
d.polygon(P((42, 10), (54, 10), (54, 62), (42, 62)), fill=BLUE)
d.polygon(P((4, 10), (16, 10), (54, 62), (42, 62)), fill=BLUE)
# O
ring(x0 + 98 * s, y0 + 36 * s, 27 * s, wdt, SKY)
# U
ux = x0 + 130 * s
d.line([(ux, y0 + 10 * s), (ux, y0 + 38 * s)], fill=CYAN, width=wdt)
d.arc([ux, y0 + 16 * s, ux + 44 * s, y0 + 60 * s], 0, 180, fill=CYAN, width=wdt)
d.line([(ux + 44 * s, y0 + 10 * s), (ux + 44 * s, y0 + 38 * s)], fill=CYAN, width=wdt)
d.rectangle([x0 + 4 * s, y0 + 70 * s, x0 + 90 * s, y0 + 74 * s], fill=BLUE)
d.text((70, 290), 'NOU Firmware', font=font(True, 76), fill=(230, 237, 247))
d.text((72, 395), 'Flash it from your browser.', font=font(False, 38), fill=(147, 164, 192))
d.text((72, 455), 'LILYGO T-Embed CC1101 Plus', font=font(False, 28), fill=(110, 130, 160))
d.text((72, 495), 'Open, original, built for legitimate use', font=font(False, 28), fill=(110, 130, 160))
for i, name in enumerate(('wifi_analyzer', 'subghz_frequency')):
    shot = Image.open(os.path.join(SRC, name + '.png')).convert('RGB').resize((470, int(470 * 340 / 640)), Image.NEAREST)
    og.paste(shot, (W - 470 - 50, 60 + i * (shot.height + 26)))
optimise(og, 128).save(os.path.join(OUT, 'og.png'), optimize=True)

total = 0
for dp, _, fs in os.walk(OUT):
    for f in fs:
        total += os.path.getsize(os.path.join(dp, f))
print('images written, %d KB total' % (total // 1024))
