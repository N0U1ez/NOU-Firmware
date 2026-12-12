# Host simulator

Compiles NOU's real sources against stand-ins for the Arduino/ESP32 libraries (`stubs/`), runs a scripted
session through every screen under AddressSanitizer + UBSan, and renders the recorded draw calls to PNGs.

```
bash tools/hostsim/build_and_run.sh      # needs g++, python3, Pillow and GNU FreeSans
bash tools/hostsim/syntax_check.sh       # fast per-file compile check
```

`jsontest.cpp` is a stand-alone test of the GitHub listing scanner (every chunk size from 1 to 60 bytes):
`g++ -std=gnu++17 -Isrc tools/hostsim/jsontest.cpp -o /tmp/jsontest && /tmp/jsontest`.

The stand-ins fake the radios (scan results, BLE devices, a CC1101 on the SPI stub, an NTAG/MIFARE tag, IR
frames) and a canned GitHub. They show that NOU's own logic, navigation, layout and memory use work; they say
nothing about the real libraries or the hardware.
