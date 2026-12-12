# Tests

Nothing runs on the device yet. The checks that exist today are host-side:

    cd tools/hostsim && ./build_and_run.sh

This compiles every NOU source file with warnings and sanitizers against stand-ins for Arduino /
TFT_eSPI, runs a scripted UI session and renders PNGs. See `tools/hostsim/README.md` for what it
does and does not prove. On-device unit tests (Unity, `pio test`) will go in this folder when the first
hardware-facing modules (Phases 6-8) exist.
