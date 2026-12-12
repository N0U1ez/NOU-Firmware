# NOU Firmware

Custom firmware for the **LILYGO T-Embed CC1101 Plus** (ESP32-S3, external antenna). Original code and its
own UI - inspired by community firmware, not a fork of any. Version `0.2.0-dev`.

> **Status - read first.** Everything below is written, and checked **on a host computer only**: all 56
> source files compile warning-free against stand-ins for the Arduino/ESP32 libraries, and a scripted
> session through every screen runs clean under AddressSanitizer/UBSan. The code has **never been compiled
> for the ESP32 and never run on the device** (the environment it was written in has no ESP32 toolchain and
> no network). Expect a first-compile round with library API mismatches. Details and the hardware test
> list: [docs/BUILD_STATUS.md](docs/BUILD_STATUS.md). No binary is included because none could be built.

## Install from your browser

This repository includes a ready-to-publish installer website (`site/`) and an automatic build
(`.github/workflows/site.yml`): GitHub compiles the firmware, bundles the web flasher, checks the site against its
own security rules and publishes it. Follow **[SETUP-WEBSITE.md](SETUP-WEBSITE.md)**; it also covers free domain names
and hardening. Security design and reporting: [SECURITY.md](SECURITY.md).

![UI overview](docs/screens/overview.png)

*Rendered by the host simulator from the real NOU sources - not photographs. The simulated radios are fake.*

## What is in it

| Menu | Contents |
|------|----------|
| **Wireless** | Wi-Fi analyzer (channel load, quietest channel), network list + details, signal monitor graph, BLE scanner and device list (passive, manufacturer names), network information, DNS / TCP tools |
| **Sub-GHz** | CC1101 information, frequency viewer (315 / 433.92 / 868 / 915 MHz or any frequency in the chip's bands), RSSI monitor, spectrum sweep, receive mode with OOK pulse capture saved as Flipper-compatible `.sub` text. **Receive only - the firmware contains no transmit code.** |
| **NFC / RFID** | PN532 detection, tag information (UID, NTAG/Ultralight type, NDEF text/URL), tag reader that dumps memory to `/NOU/nfc`. 13.56 MHz only; MIFARE Classic is read with the factory default key only. The hardware has no 125 kHz reader |
| **IR** | Receiver with history, code viewer (send / save a code), remote-control browser for Flipper `.ir` files (NEC, NECext, Samsung32, SIRC, raw), protocol list |
| **Applications** | Calculator, stopwatch, timer, clock, notes, QR code, password generator, dice and coin, flashlight, system information |
| **Games** | Snake, Pong, Blocks, Breakout, Flap, 2048, Minesweeper, Life, Tic-Tac-Toe, Connect Four, Memory, Reaction Test, Lights Out - original implementations; each intro screen credits the designers of the original game; high scores are saved |
| **App Store** | Browse and download from GitHub: the Flipper-IRDB remote library, your own repositories (`/NOU/store/sources.txt`), or any `https://` URL. Downloads go to the SD card, or to flash when no card is present |
| **File Manager** | Browse SD and flash, view text / hex, copy, move, rename, delete, install `.nth` themes, open `.ir` remotes; storage information, mount / unmount, erase flash; **Web Transfer** |
| **Settings** | Display, brightness, themes (4 built-in, accent colours, custom themes, on-device theme editor), LEDs (mode, colour, brightness), sound, Wi-Fi (scan, join, saved networks), Bluetooth, Date & Time (zones, NTP, manual), Web UI, Power & Startup, device information |
| **Power** | Shut down (deep sleep, wake with the side key), restart, screen off |
| **About NOU** | version, hardware, developer, credits |

Also: crash-loop protection (two abnormal resets in a row -> **safe mode** with SD, LEDs, Wi-Fi auto-connect
and Web UI off; hold the knob at power-up to force it), configurable start-up delay, screen timeout,
auto power-off, 30 s task watchdog.

### Web UI

Settings > Web UI (or File Manager > Web Transfer) starts a small web server. Open the address shown on the
device (or scan its QR code) from a browser on the same Wi-Fi - or on the device's own hotspot when no
network is available - and type the 6-digit PIN shown on the device. You can browse, upload, download,
rename and delete files on both storage volumes, switch theme and LED mode, and restart or shut down.
It is plain HTTP protected by that PIN: use it on networks you trust.

### What is deliberately not here

NOU is a legitimate-use tool. There is **no** Wi-Fi deauthentication, evil portal / captive-portal attack,
jamming, credential capture, replay or Sub-GHz transmission, and the Wi-Fi/BLE scanners are passive. IR codes
are only sent when you press a button for a code you captured or a remote file you opened. Other things that
are not included, and why, are listed in [docs/ROADMAP.md](docs/ROADMAP.md) (no JavaScript app runtime, no
125 kHz RFID, no copy of Bruce's own app store).

## Build and flash

1. Install [PlatformIO](https://platformio.org/) (CLI or the VS Code extension).
2. `pio run` builds the default environment (Arduino-ESP32 2.0.17). Libraries are fetched automatically.
3. Connect the T-Embed over USB-C and run `pio run -t upload`. If no port appears, hold BOOT (the knob
   push), tap RESET (small button on the back), release BOOT. **This replaces whatever firmware is on the
   device**; the SD card is not touched.
4. `pio device monitor` shows the boot log (115200 baud, native USB).

If the screen stays black or the device reboots at display init, use the fallback environment:
`pio run -e nou-tembed-core2014 -t upload`. More in [docs/TROUBLESHOOTING.md](docs/TROUBLESHOOTING.md).
Features can be removed at compile time (e.g. `-DNOU_FEATURE_BLE=0`), see `platformio.ini`.

## Controls

| Action | Result |
|--------|--------|
| Turn the knob | move / change value |
| Press the knob | select |
| Hold the knob 0.6 s, or short-press the side key | back |
| Hold the side key 1.5 s | power menu |
| Knob held while powering on | safe mode |

On-screen keyboard: turn to move, press to type; `Del` or Back deletes, `Esc` cancels, `OK` accepts.

## Files NOU creates (SD card or flash)

```
/NOU/themes/*.nth        custom themes (text, editable on a PC)
/NOU/ir/                 IR remotes (Flipper .ir), Captured.ir, Flipper-IRDB downloads
/NOU/subghz/*.sub        captured Sub-GHz frames (Flipper RAW text)
/NOU/nfc/*.txt           tag dumps
/NOU/notes/*.txt         notes
/NOU/downloads/          App Store URL downloads and user-source repositories
/NOU/store/sources.txt   one "owner/repo[/folder]" per line
```

## Project layout

```
src/
  main.cpp            entry point
  Core/               app loop, boot guard, power manager, input, board pin map, watchdog
  Display/ UI/        TFT_eSPI wrapper, themes, widgets, lists, keyboard, pickers, QR
  Menus/ Settings/    menu tree and registry, persistent settings and pages
  Wireless/ SubGHz/ NFC/ Infrared/    radio drivers + screens
  Storage/ WebUI/ Store/ Time/ Led/ Sound/
  Applications/ Games/
tools/hostsim/        host simulator, library stand-ins, screenshot renderer
site/                 the installer website (static files) - see SETUP-WEBSITE.md
tools/site/           website build, security checks, image check, tests
.github/              CI workflow (firmware build + website) and Dependabot
docs/                 hardware report, architecture, build status, troubleshooting, roadmap
```

## Credits

TFT_eSPI (Bodmer), Arduino-ESP32 (Espressif), NimBLE-Arduino (h2zero), Adafruit PN532 and NeoPixel,
IRremoteESP8266 (David Conran and contributors), QRCode (Richard Moore), GNU FreeFont, the Flipper-IRDB
community, and the designers named on each game's intro screen. Hardware data: LILYGO documentation.
Developer: **NOU**.
# NOU-Firmware
