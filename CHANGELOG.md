# Changelog

## 0.2.0-dev (unreleased)

Full feature expansion, checked on a host computer only (see docs/BUILD_STATUS.md).

- New: Wi-Fi analyzer / networks / signal monitor / join flow with saved networks, BLE scanner, network tools.
- New: CC1101 receive-only suite (info, frequency, RSSI, spectrum, OOK capture to `.sub`).
- New: PN532 tag information and reader (NDEF, memory dumps), IR receiver, code viewer, Flipper `.ir` remotes.
- New: File Manager (SD + flash), Web UI with PIN login, App Store (GitHub), QR codes.
- New: 13 original games with credits and high scores; calculator, stopwatch, timer, clock, notes, password
  generator, dice and coin, flashlight.
- New: custom themes (`.nth`), on-device theme editor, LED modes and colour, sound, date and time, Power menu,
  shutdown with side-key wake, screen timeout, auto power-off, start-up delay, crash-loop safe mode, watchdog.
- Changed: no menu entry is a placeholder any more; entries exist only when the feature is compiled in.
- Changed: settings are one NVS blob (0.1 settings are migrated).

## 0.1.0-dev (unreleased)

Phases 1-5 written, not yet compiled for the device (see docs/BUILD_STATUS.md).

- Hardware report from official documentation (docs/HARDWARE.md), project structure, PlatformIO
  environments for Arduino-ESP32 2.0.17 and a 2.0.14 fallback.
- Display driver with back buffer and LEDC backlight, four themes with accent override, vector icons,
  NOU logo, boot splash.
- Rotary encoder navigation, carousel and list menus, dialog, toast, info tables, "not implemented" panel.
- Persistent settings (theme, accent, brightness, animations, menu style, font size, flip).
- Applications: System Information. About NOU: version, hardware information, developer, credits.
- Host simulator and rendered previews (tools/hostsim, docs/screens).
