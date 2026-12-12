# Architecture

## Layers

```
main.cpp         setup() / loop() only
Core/            App, Boot (crash guard), PowerMgr, ScreenManager, Screen, Input, Power (fuel gauge),
                 Buses, Board (pin map), Watchdog, Log, Util, Version
Display/         Display: TFT_eSPI + back buffer + LEDC backlight, shared SPI bus accessor
UI/              Theme (+ custom .nth), Gfx, Icons, Logo, Widgets, ListNav, ListScreen, Keyboard, Pickers,
                 Qr, Splash, Screens (info table, dialogs, busy screen)
Menus/           MenuTree (data), FeatureRegistry (leaf -> screen), MenuScreen (carousel + list)
Settings/        Settings (one NVS blob), Apply, and the settings pages
Storage/         SD + LittleFS volumes, file manager
Wireless/        Wifi (scan, station, saved networks, hotspot), Ble (passive scan), screens
SubGHz/          Cc1101 driver (receive only) and screens
NFC/ Infrared/   Nfc (PN532, read only); Ir + FlipperIr (.ir parser) and screens
WebUI/ Store/    web server and its page; HTTPS download helper, GitHub listing scanner, store screens
Time/ Led/ Sound/ services
Applications/    System Information, About, tools
Games/           GameBase + 13 games
tools/hostsim/   host simulator, library stand-ins, renderer
```

Dependencies point downwards. Screens receive an `AppContext` (display, input, settings, power, status,
screen manager) instead of reaching for globals; the globals live in `Core/App.cpp`. Modules that own
hardware (`Cc1101`, `Nfc`, `Ir`, `Wifi`, `Ble`, `Leds`, `Sound`, `Web`) are small namespaces with a
`begin()` and an `end()`, and only start when a screen needs them.

## Boot (`App::begin`)

1. release pins frozen by a previous shutdown, park every chip select high (`Board::idlePins`),
2. `Boot::begin()` reads the reset reason; two abnormal resets in a row = safe mode,
3. load settings; enable the board's peripheral rail; wait the configured start-up delay,
4. display and splash; knob held = safe mode; fuel gauge; mount flash and SD (not in safe mode);
   load custom themes; time zone; Wi-Fi/LED/sound set-up (LED and Wi-Fi auto-connect not in safe mode),
5. menu appears; after 10 s of stable running the crash counter is cleared; Wi-Fi radio starts 3.5 s later.

## Main loop

Poll input (queued, up to 16 events) -> services (Wi-Fi, time, LEDs, web server) -> fuel gauge and status
bar -> settings flush (1.5 s after the last edit) -> power manager (dim, blank, auto-off; a screen can say
`keepAwake()`) -> `ScreenManager::tick()` and `render()` (at most every 28 ms). The loop never blocks except
in `BusyScreen` work (downloads, formatting) and short radio waits; long work feeds the task watchdog.

## Screens and drawing

`Screen` has `onEnter / onResume / onInput / onTick / onDraw`; `push()` / `pop()` are deferred so a screen
may close itself in `onInput()`. A frame is painted from scratch (clear, status bar, screen, overlays, toast,
`flush()` of the 320 x 170 back buffer). Colours only come from `Theme::pal()`.

Most pages derive from `ListScreen`: override `rebuild()` (fill rows with `add()`) and `onItem()`.
`InfoScreen` shows a read-only table from a provider function. `BusyScreen` draws one message, then runs a
blocking job.

## Menus and features

The menu is constant data (`Menus/MenuTree.cpp`); every leaf has a `FeatureId` and entries only exist when
their `NOU_FEATURE_*` flag is on, so there is no placeholder in the UI. `FeatureRegistry.cpp` maps ids to
screen factories.

### Add a feature

1. Write a `Screen` and a factory `makeX(AppContext&)` in its module folder.
2. Add a `FeatureId`, a menu leaf and a `case` in `FeatureRegistry.cpp`.
3. Hardware features: initialise the hardware in `onEnter`, show the exact error ("CC1101 not detected").

### Add a theme

Built-in: append a `Palette` to `kThemes` in `UI/Theme.cpp`. Custom: a text `.nth` file in `/NOU/themes`
(`name=`, twelve `RRGGBB` colours, `radius=`, `glow=`) - copy the file with the Web UI or edit it on the
device in Settings > Themes.

## Settings

One struct (`SettingsData`) in one NVS blob (`nou/cfg`), written 1.5 s after the last edit; every value is
clamped on load, so corrupt storage cannot break the UI. Settings from 0.1 are migrated. If NVS cannot be
opened the UI still works and warns.

## Radios and safety design

- **Sub-GHz:** `Cc1101` has no transmit path at all (no PA table write, no `STX`). The RF switch is set from
  the chosen frequency. Pulse capture is gated by RSSI so noise cannot flood the interrupt.
- **Wi-Fi scan** is passive (beacons only). **BLE** is observer-only. Nothing injects frames.
- **NFC:** read-only; MIFARE Classic with the factory key only.
- **IR:** sending happens only on an explicit press; the receiver is switched off while sending.
- **Shared SPI bus** (LCD, SD, CC1101): everyone uses TFT_eSPI's `SPIClass` inside transactions; chip selects
  are parked high at boot.

## Memory

Back buffer 108 800 bytes (PSRAM when possible, logged and shown in System Information). Static tables are
small (BLE 40 devices, IR history 12 frames, store listing 150 entries). BLE is shut down when its screens
close. Downloads stream to a file; nothing is held in RAM.

## Input

Encoder pin-change ISR with a DRAM quadrature table. Turn = `Next/Prev`; knob press = `Select` (short) /
`Back` (hold 0.6 s); side key = `Back` (short) / `Power` (hold 1.5 s). Keys are ignored until seen released once after boot.

## Host simulator

`tools/hostsim` compiles the real sources against stand-ins for the Arduino/ESP32 libraries (files backed by
a host directory, fake scan results, a canned GitHub, a fake CC1101 on the SPI stub, ...) and drives them
with a script of key presses; `render.py` turns the recorded draw calls into PNGs. It proves logic,
navigation, layout and memory safety of NOU's own code. It says nothing about the real libraries or the hardware.
