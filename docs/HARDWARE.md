# Hardware report (Phase 1)

Board: **LILYGO T-Embed CC1101 Plus**, external-antenna version.
Everything below comes from documentation and other people's published configs. **No unit was in
hand and no schematic was read**, so nothing here has been confirmed on the real board. Items the
sources disagree on or that need a physical check are marked **CONFLICT** or **UNVERIFIED**.

## Sources

| Id | Source | Used for | Trust |
|----|--------|----------|-------|
| S1 | LILYGO GitHub README, hardware v1.0-241103 / software v1.3-250822 - https://github.com/Xinyuan-LilyGO/T-Embed-CC1101 | pin table, I2C addresses, CC1101 RF-switch table, library list | official |
| S2 | LILYGO wiki "Pin Overview" and Arduino settings - https://wiki.lilygo.cc/get_started/en/Wearable/T-Embed-CC1101/T-Embed-CC1101.html | pin table, IDE settings (flash, PSRAM, USB mode) | official, partly older than S1 |
| S3 | LILYGO store listing for the Plus | Plus = T-Embed CC1101 plus an nRF24L01 module; external-antenna SKU | official (retail) |
| S4 | VARSYS, a third-party firmware for this board - https://github.com/mildcrime/VARSYS (`platformio.ini`, `src/hal/board_pins.h`) | cross-check of every pin, TFT_eSPI flags, side key polarity. No code copied. | third party |
| S5 | TFT_eSPI issue #3329 - https://github.com/Bodmer/TFT_eSPI/issues/3329 | ESP32-S3 + Arduino-ESP32 > 2.0.14 needs `USE_HSPI_PORT` | community |
| S6 | TI BQ27220 Technical Reference Manual SLUUBD4A | fuel-gauge registers: Voltage 0x08, StateOfCharge 0x2C (16-bit, little endian) | vendor |
| S7 | Bruce firmware board file `boards/lilygo-t-embed-cc1101/lilygo-t-embed-cc1101.ini` | flash/PSRAM memory type (`qio_opi`) | third party |
| S8 | TFT_eSPI `Extensions/Sprite.cpp` | the sprite goes to PSRAM only when `CONFIG_SPIRAM_SUPPORT` is defined | library source |

LILYGO's own `platformio.ini` and its TFT_eSPI setup header could not be fetched (rate limit / robots
restrictions), so the display configuration is cross-checked against S4 instead of LILYGO's header.

## What is on the board

| Part | Detail | Source | NOU use |
|------|--------|--------|---------|
| MCU | ESP32-S3, 16 MB flash, 8 MB PSRAM. S1 calls the module ESP32-S3-WROOM-1, S2 says ESP32-S3FN16R8 (**CONFLICT** in naming, same capacities) | S1, S2 | detected at run time and shown in About > Hardware Information |
| Display | ST7789 1.9" IPS, 170 x 320 native, used as 320 x 170 landscape | S1, S2 | yes |
| Sub-GHz | CC1101 with 3 filter paths: 300-348, 387-464, 779-928 MHz; RF path switch on two GPIOs | S1, S2 | Phase 7, receive only |
| NFC | PN532 on I2C 0x24 | S1, S2 | Phase 8, presence probe first |
| Plus extra | nRF24L01 module (CS 44, CE 43) | S1, S3 | not used by NOU |
| Fuel gauge / charger | BQ27220 at 0x55, BQ25896 at 0x6B | S1 | gauge: battery % in the status bar |
| LEDs | 8 x WS2812 on GPIO14 | S1 | not used yet |
| IR | LED driver enable GPIO2, receiver GPIO1 | S1, S2 | Phase 8, receive only |
| Audio | PDM microphone, I2S speaker amplifier | S1, S2 | not used yet |
| Storage | microSD slot on the shared SPI bus | S1, S2 | Phase 8 |
| Controls | rotary encoder with push button (= BOOT), RESET, side "user key" GPIO6 | S1, S2, S4 | yes |

## Pin map

`Board.h` is the only place pins live in source; `platformio.ini` repeats the display pins for
TFT_eSPI and `Board.h` `static_assert`s that both agree.

| Function | GPIO / address | Agreement |
|----------|----------------|-----------|
| SPI SCK / MOSI / MISO (shared) | 11 / 9 / 10 | S1, S2, S4 agree |
| LCD CS / DC | 41 / 16 | agree |
| LCD RST | 40 | **CONFLICT**: S1 says -1, S2 and S4 say 40. NOU uses 40 (harmless if unwired). |
| LCD backlight | 21, active high | agree, driven by LEDC |
| LCD MISO | not connected / unused | S1 says 10, S2 says -1; NOU sets `TFT_MISO=10` so one `SPI.begin()` configures the whole shared bus |
| Encoder A / B / push | 4 / 5 / 0 (active low) | agree |
| Side key | 6 (active low) | S1 `BOARD_USER_KEY`, S4; S2's text lists only RESET and BOOT buttons |
| Peripheral power enable | 15, must be HIGH | agree |
| I2C SDA / SCL | 8 / 18 | agree |
| PN532 IRQ / reset | 17 / 45 | S1, S2 |
| SD card CS | 13 | S1, S2 |
| CC1101 CS / GDO0 / GDO2 | 12 / 3 / 38 | S1, S2, S4 agree |
| CC1101 RF switch SW1 / SW0 | 47 / 48 | S1: SW1:1 SW0:0 = 315 MHz, SW1:0 SW0:1 = 868/915 MHz, SW1:1 SW0:1 = 434 MHz |
| IR LED enable / IR receiver | 2 / 1 | agree |
| WS2812 data | 14 (x8) | agree |
| Speaker BCLK / LRCLK / DIN | 46 / 40 / 7 | GPIO40 is also the LCD RST in S2 and S4: do not start audio without re-checking this |
| Microphone CLK / DATA | 39 / 42 | S1, S2 |
| nRF24 CS / CE (Plus) | 44 / 43 | S1 |

## Conflicts and what NOU does about them

1. **LCD RST (-1 vs 40).** NOU defaults to 40. If the screen stays black, set `-DTFT_RST=-1` and
   `Board::kLcdRst = -1` (a `static_assert` fails if they differ).
2. **LILYGO wiki "Quick Start" page** (https://wiki.lilygo.cc/products/t-embed-series/t-embed-cc1101/quick-start.html)
   shows CC1101 pins CS=5, GDO0=4, GDO2=36. That contradicts S1, S2 and S4 and looks like a generic
   snippet. It is ignored. Check the schematic before Phase 7.
3. **MCU naming** differs between S1 and S2; capacities agree. NOU never assumes: it reads chip model,
   flash size and PSRAM size at run time.
4. **Side key GPIO6** is in the official pin list but not in the wiki's button list. NOU treats it as
   an optional "Back" key and ignores it until it has been seen released (a stuck or inverted key
   cannot lock up the UI).

## Software environment

- Arduino-ESP32 **2.x** on PlatformIO: default env `platform = espressif32@6.11.0` (core 2.0.17),
  fallback env `espressif32@6.6.0` (core 2.0.14). NOU refuses to compile on core 3.x (`#error` in
  `Display.cpp`) because the LEDC API differs.
- TFT_eSPI `2.5.43`. On the ESP32-S3, cores newer than 2.0.14 need `-DUSE_HSPI_PORT=1` (S5); core
  2.0.14 must not use it. That is why there are two environments.
- Flash/PSRAM: `qio_opi`, 16 MB, partition table `default_16MB.csv` (two app slots for later OTA).
  LILYGO's Arduino IDE guidance is USB CDC on boot enabled, USB mode "Hardware CDC and JTAG", 240 MHz.
- TFT_eSPI places its sprite in PSRAM only when `CONFIG_SPIRAM_SUPPORT` is defined (S8). NOU defines it
  and checks where the 108 800-byte back buffer actually landed (serial log + System Information).
- Libraries LILYGO uses for the other peripherals (candidates for later phases): RadioLib 6.5.0
  (CC1101), Seeed PN532, XPowersLib (BQ25896), RotaryEncoder, FastLED, IRremoteESP8266 ^2.8.6.

## Not verified (needs the real board)

Display orientation (rotation 3 vs 1), colour order / inversion, the RST question, encoder direction
and counts per click, side-key polarity, fuel-gauge answers, PSRAM placement of the back buffer.
The exact checklist is in `docs/BUILD_STATUS.md`.

## Assumptions added in 0.2 (all UNVERIFIED on hardware)

- CC1101: 26 MHz crystal; async OOK receive configuration from the datasheet (PKTCTRL0 0x32, MDMCFG2 0x30,
  MDMCFG4/3 0x86/0xF8); RSSI offset 74 dB; antenna switch truth table as listed above; bands 300-348,
  387-464, 779-928 MHz. There is no transmit code.
- PN532 on I2C address 0x24 (SDA 8, SCL 18, IRQ 17, RST 45), polled for ISO 14443A tags.
- IR: receiver GPIO1, transmitter GPIO2 (IRremoteESP8266 drives it with a 38 kHz carrier).
- Speaker: I2S BCLK 46, LRCLK 40, DIN 7. GPIO40 is also listed as the LCD reset: if the display misbehaves
  with sound enabled, this is the reason (see TROUBLESHOOTING.md).
- Shutdown: deep sleep with the peripheral rail (GPIO15) and the backlight pin held low; wake source is the
  side key on GPIO6 (RTC pull-up, wake on low).
