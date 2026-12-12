# Build status - v0.2.0-dev

## What has and has not been verified

| Check | Result |
|-------|--------|
| Compiled for the ESP32 with the real toolchain and libraries | **Not done.** The authoring environment had no PlatformIO, no xtensa compiler and no network. |
| Host compile of all 56 source files, `g++ -Wall -Wextra`, against library stand-ins (`tools/hostsim/stubs`) | Passes, no warnings in NOU code |
| Host run under AddressSanitizer + UBSan: scripted session through the menus and every feature screen (about 130 screens, 1 700+ frames), including Wi-Fi join, App Store download, IR capture and send, NFC dumps, games, theme editor, manual clock | Passes, no sanitizer findings |
| GitHub listing scanner (`tools/hostsim/jsontest.cpp`): escapes, nested objects, null values, every chunk size 1-60 bytes | Passes |
| Degraded boots on the host: settings storage failing, no back buffer, no SD card, safe mode | Pass |
| Run on the device | **Never.** |
| Hardware behaviour (CC1101, PN532, IR, LEDs, speaker, SD, battery gauge, deep-sleep wake) | **Unverified.** |

The host stand-ins reproduce the library calls NOU makes **as I understand their documentation**. Where
the real library differs, the first `pio run` will tell you. Send me the first error line.

## Website and CI

`site/`, `tools/site/` and `.github/workflows/site.yml` were tested only locally: the website build and its security
checks have unit tests (11 pass), the page script runs against a fake DOM (13 checks pass), the workflow file parses.
**The workflow has not run on GitHub and the installer has not been exercised in a browser with a real device** (no
browser or GitHub access here). The first CI run is therefore also the first real compile of the firmware.

## Likely first-compile problems (in order of my suspicion)

1. **Library registry names / versions** in `platformio.ini` (`crankyoupe/IRremoteESP8266`, `ricmoo/QRCode`,
   `adafruit/Adafruit PN532`, `h2zero/NimBLE-Arduino@1.4.3`, `adafruit/Adafruit NeoPixel`). If one is not
   found, search the PlatformIO registry for the library name and fix the line.
2. `Store/Net.cpp`: the TLS certificate bundle symbol `_binary_x509_crt_bundle_start`. If the core was built
   without it the build still links (weak symbol) and downloads are then **not certificate-verified**; the
   App Store page says "TLS NOT verified" in that case. Set `-DNOU_TLS_BUNDLE=0` to drop the reference.
3. `Display::spi()` uses `TFT_eSPI::getSPIinstance()` (needed to share the SPI bus with SD and CC1101).
4. `Core/Watchdog.h`: `esp_task_wdt_init()` may refuse to reconfigure; then the loop is simply not watched.
5. The loop task stack is raised to 16 KB (`main.cpp`, `platformio.ini`) because the HTTPS client is stack-hungry. If the serial log ever shows "Stack canary watchpoint triggered (loopTask)", tell me where it happened.
6. IRremoteESP8266 / PN532 / NimBLE calls were written from the library headers as documented; a signature
   mismatch is possible.

## Hardware test checklist (first power-up, in this order)

Flashing replaces Bruce on the device; keep a Bruce release handy to flash back.

1. Boots, splash shows, menu appears, knob turns / presses correctly, side key = back. If the direction or
   click count is off: `Board::kEncoderReverse`, `Board::kEncoderCountsPerDetent`.
2. Settings > Power & Startup: set the start-up delay; reboot; try holding the knob during power-up (safe mode toast).
3. SD card: File Manager > Browse Storage > SD card. Use a card you can afford to lose the first time.
4. Shut down (Power menu), then wake with the side key. Expect: screen off, current draw low, side key wakes.
5. LEDs: Settings > LEDs, every mode. Brightness is capped; check the battery rail does not dip.
6. Wi-Fi: Wireless > Wi-Fi Analyzer, then Settings > Wi-Fi > Scan and join; Date & Time should sync by itself.
7. Web UI: Settings > Web UI > start, open the address, log in with the PIN, upload a file, see it on the SD card.
8. App Store: Flipper-IRDB listing, download one `.ir` file, open it under IR > Remote Controls.
9. Sub-GHz: CC1101 Information must say `Part 0x00, Version 0x14` (or similar). Frequency Viewer at 433.92 MHz,
   press a car-key fob near the antenna: RSSI should jump. **The frequency calculation assumes a 26 MHz
   crystal** - check against a known signal. Receive Mode: capture a fob press, save, open the `.sub` file.
10. NFC: NFC Hardware Detection, then Tag Information with an NTAG sticker and a MIFARE card.
11. IR: IR Receiver with any TV remote; IR Code Viewer > Send this code towards a device you own.
12. Sound (off by default): Settings > Sound. **Caution:** the LILYGO wiki lists GPIO40 both as the amplifier's
    LRCLK and as the LCD reset line. If the display flickers or resets when sound is on, turn sound off and tell me.
13. Battery gauge: percentage in the status bar changes sensibly while charging / discharging.

## Unverified hardware assumptions (also in docs/HARDWARE.md)

- CC1101 on the shared SPI bus, CS 12, GDO0 3; antenna switch truth table (SW1 47 / SW0 48) from LILYGO docs;
  26 MHz crystal; OOK async-mode register values (PKTCTRL0 0x32, MDMCFG2 0x30, 203 kHz filter) from the datasheet.
- PN532 on I2C 0x24 (SDA 8, SCL 18, IRQ 17, RST 45); IR receiver GPIO1, IR LED GPIO2; WS2812 x8 on GPIO14;
  PWR_EN GPIO15; side key GPIO6 (also the deep-sleep wake source).

## Known limitations

- Hidden Wi-Fi networks cannot be joined. Enterprise (802.1X) networks are not supported.
- Saved Wi-Fi passwords are stored unencrypted in NVS.
- The Web UI is plain HTTP (PIN-protected); no TLS.
- Wi-Fi and BLE share one radio; the chip supports both at once but each slows the other. BLE scanning stops when you leave the BLE screens (frees about 50 KB of RAM).
- IR sending supports NEC, NECext, Samsung32, SIRC 12/15/20 and raw; other protocols in a file are listed as unsupported.
- MIFARE Classic cards with non-default keys show their sectors as locked; there is no key guessing.
- Frequency accuracy of Sub-GHz receive is unverified (see above).
