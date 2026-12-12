#!/usr/bin/env python3
"""Copies the interesting frames of the last simulator run (tools/hostsim/out) into docs/screens.
Run `bash tools/hostsim/build_and_run.sh` first (it deletes and rewrites out/)."""
import glob, os, sys
from PIL import Image
here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, 'out')
dst = os.path.join(here, '..', '..', 'docs', 'screens')
PICK = {
 'root_wireless': 'root_wireless', 'root_store': 'root_store', 'wifi_analyzer.': 'wifi_analyzer', 'wifi_networks': 'wifi_networks',
 'ble_scanner_sel': 'ble_scanner', 'frequency_viewer': 'subghz_frequency', 'spectrum.': 'subghz_spectrum', 'receive_mode': 'subghz_receive',
 'tag_info_ntag': 'nfc_tag_info', 'ir_remote_signals': 'ir_remote', 'ir_receiver_frames': 'ir_receiver', 'file_selection': 'files_browser',
 'store_irdb_listing': 'store_listing', 'store_downloaded': 'store_downloaded', 'web_info_hotspot': 'web_transfer', 'themes_list': 'themes_list',
 'theme_color_picker': 'theme_color_picker', 'theme_editor_list': 'theme_editor', 'theme_saved': 'theme_saved', 'game_blocks_play': 'game_blocks',
 'game_snake_intro': 'game_intro', 'game_snake_play': 'game_snake', 'game_breakout_play': 'game_breakout', 'game_g2048_play': 'game_2048',
 'calculator_result': 'calculator', 'stopwatch_laps': 'stopwatch', 'clock': 'clock', 'qr_view': 'qr_code', 'device_info': 'device_info',
 'set_leds': 'leds', 'cc1101_info': 'subghz_info', 'signal_strength': 'subghz_rssi', 'storage_info': 'storage_info', 'shutdown_dialog': 'power_dialog',
 'about_credits': 'about_credits', 'splash_final': 'splash_final', 'wifi_settings': 'wifi_settings', 'set_power': 'power_settings',
}
os.makedirs(dst, exist_ok=True)
for f in glob.glob(dst + '/*.png'):
    os.remove(f)
n = 0
for pat, name in PICK.items():
    m = [f for f in sorted(glob.glob(out + '/*.png')) if pat in os.path.basename(f) and 'sheet' not in f]
    if not m:
        print('missing', pat, file=sys.stderr); continue
    Image.open(m[0]).convert('RGB').save(os.path.join(dst, name + '.png')); n += 1
# overview: 4 x 3 grid
grid = ['root_wireless', 'root_store', 'wifi_analyzer', 'ble_scanner', 'subghz_frequency', 'nfc_tag_info', 'ir_remote', 'files_browser',
        'store_listing', 'web_transfer', 'themes_list', 'game_blocks']
ims = [Image.open(os.path.join(dst, g + '.png')) for g in grid]
w, h = ims[0].size
sheet = Image.new('RGB', (4 * (w + 10) + 10, 3 * (h + 10) + 10), (24, 26, 32))
for i, im in enumerate(ims):
    sheet.paste(im, (10 + (i % 4) * (w + 10), 10 + (i // 4) * (h + 10)))
sheet.resize((sheet.width // 2, sheet.height // 2), Image.LANCZOS).save(os.path.join(dst, 'overview.png'))
print(n, 'screens + overview written to docs/screens')
