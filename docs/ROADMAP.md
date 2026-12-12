# Roadmap

## Done in 0.2.0-dev (untested on hardware)

Wireless, Sub-GHz (receive), NFC (read), IR, applications, games, App Store, file manager, Web UI,
custom themes, LEDs, sound, time, power management and crash-safe boot. See README.

## Next

1. First compile on the real toolchain, then the hardware checklist in BUILD_STATUS.md. Fix what differs.
2. OTA update from the SD card (the partition table already has two app slots).
3. More games and tools as requested.
4. Sub-GHz: decode well-known protocols (EV1527, PT2262, Princeton...) from captured pulses; protocol-specific viewers.
5. NFC: more tag types in the reader (ISO 15693 needs another chip).

## Considered and left out (on purpose)

| Item | Why |
|------|-----|
| Wi-Fi deauth, evil portal, jamming, credential capture, replay, Sub-GHz transmit | outside the project's scope: NOU is a legitimate-use tool |
| Bruce's own app store and its JavaScript apps | they need Bruce's JS runtime (mQuickJS) with its API; embedding one cannot be verified without a compile loop. NOU's store serves files (IR libraries, themes, notes, data) instead. A small script runtime can be added later if you want it |
| 125 kHz RFID | the board has a 13.56 MHz PN532 only; a 125 kHz reader would need extra hardware |
| Ported game code | all games are original NOU code, crediting the designers of the original games |
| Hidden / enterprise Wi-Fi | not needed so far; easy to add if wanted |
