# Troubleshooting

## Build

- **`pio run` cannot find a platform or board**: the environments pin `espressif32@6.11.0` and
  `@6.6.0`. Try `pio pkg update`, or change the version after checking which Arduino-ESP32 2.x core it ships.
- **`#error NOU Firmware targets Arduino-ESP32 2.x`**: the resolved core is 3.x. Pin an older platform.
- **`static assertion failed: TFT_* ... != Board::...`**: a display pin in `platformio.ini` and `Board.h`
  disagree; change both.
- **Partition file not found**: the core lacks `default_16MB.csv`; point `board_build.partitions` at
  another 16 MB table that has two app slots, or a custom CSV.
- Anything else: send me the first error line, not the whole log.

## Flashing

- **No serial port**: hold BOOT (the knob push), tap RESET, release BOOT, then upload again.
- **No serial output**: the console is the native USB CDC (`ARDUINO_USB_CDC_ON_BOOT=1`); open the monitor
  after the device enumerates. Logging can be silenced with `-DNOU_LOG=0`.

## Screen

- **Stays black, backlight on**: change `-DTFT_RST=40` to `-DTFT_RST=-1` (and `Board::kLcdRst`); the
  sources disagree on this pin. Also try the fallback environment:
  `pio run -e nou-tembed-core2014 -t upload`.
- **Reboots at start (crash right after "I display")**: same fallback environment (TFT_eSPI vs core issue).
- **White or garbled image, shifted picture**: `CGRAM_OFFSET` must stay defined for the 170 px panel.
- **Upside down**: Settings > Display > Flip screen, or `Board::kDisplayRotation` 3 -> 1.
- **Colours inverted / red-blue swapped**: toggle `TFT_INVERSION_ON`, or add `-DTFT_RGB_ORDER=TFT_BGR`.
- **Toast "No back buffer: animations off"**: the 108 KB buffer could not be allocated; check free heap
  (System Information) and the "back buffer ... in ..." log line.

## Controls

- **Selection moves two items per click**: `Board::kEncoderCountsPerDetent` 2 -> 4.
- **Wrong direction**: `Board::kEncoderReverse = true`.
- **Side key does nothing / UI ignores it**: it is ignored until released once; hold the knob for Back instead,
  then check its polarity (GPIO6, active low assumed).

## New in 0.2

- **Boots straight into SAFE MODE**: two crashes in a row (or the knob was held at power-up). Look at the
  toast and the serial log; SD, LEDs, Wi-Fi auto-connect and the Web UI are off until the next normal boot.
- **Library not found at build time**: see "Likely first-compile problems" in BUILD_STATUS.md.
- **SD card not found**: try another card (FAT32, 32 GB or less is the safest), re-seat it, then
  File Manager > Storage Information > Mount. The card shares the SPI bus with the display.
- **Display flickers or resets when sound is on**: GPIO40 is listed both as the amplifier clock and as the
  LCD reset line; turn sound off (Settings > Sound).
- **Wi-Fi never connects**: only WPA/WPA2/WPA3-personal and open networks work; hidden networks do not.
- **Web UI: browser cannot connect**: phone and device must be on the same network, or join the device's
  hotspot (name and password shown on the Web Transfer screen). The PIN changes every time the server starts.
- **App Store: "Server answered HTTP 403"**: GitHub's anonymous API limit (60 requests/hour per address).
  Wait, or use a different network.
- **App Store says "TLS NOT verified"**: the core has no certificate bundle; downloads still work but the
  server certificate is not checked.
- **CC1101 not detected**: check Sub-GHz > CC1101 Information for the part/version bytes; both read 0x00 or
  0xFF means no SPI answer.
- **Frequencies are slightly off**: the driver assumes a 26 MHz crystal; compare with a known transmitter.
- **PN532 not detected**: I2C address 0x24 must answer; unplug/replug USB after flashing.
- **Shut down does not wake**: wake source is the side key (GPIO6); hold it for a second.

## Other

- **No battery percentage**: the fuel gauge (BQ27220, I2C 0x55) did not answer, see the boot log line.
- **Settings are not remembered**: a toast reports NVS problems; erase flash once
  (`pio run -t erase`) if the NVS partition is corrupt.
