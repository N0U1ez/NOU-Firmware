// Compile-time feature switches. Set one to 0 in platformio.ini (build_flags,
// e.g. -DNOU_FEATURE_BLE=0) to drop that feature, its menu entries and its library.
// Nothing is ever shown in a menu unless it is compiled in and working.
#pragma once

#ifndef NOU_FEATURE_WIFI
#define NOU_FEATURE_WIFI 1    // Wi-Fi scanning, connection, time sync (needed by WEBUI / STORE)
#endif
#ifndef NOU_FEATURE_BLE
#define NOU_FEATURE_BLE 1     // passive BLE scanner (NimBLE)
#endif
#ifndef NOU_FEATURE_SUBGHZ
#define NOU_FEATURE_SUBGHZ 1  // CC1101, receive only
#endif
#ifndef NOU_FEATURE_NFC
#define NOU_FEATURE_NFC 1     // PN532 reader (13.56 MHz)
#endif
#ifndef NOU_FEATURE_IR
#define NOU_FEATURE_IR 1      // IR receiver / saved remotes
#endif
#ifndef NOU_FEATURE_LED
#define NOU_FEATURE_LED 1     // WS2812 x8
#endif
#ifndef NOU_FEATURE_SOUND
#define NOU_FEATURE_SOUND 1   // I2S speaker beeps
#endif
#ifndef NOU_FEATURE_WEBUI
#define NOU_FEATURE_WEBUI 1   // browser file transfer and device control
#endif
#ifndef NOU_FEATURE_STORE
#define NOU_FEATURE_STORE 1   // App Store (downloads to SD / flash)
#endif
#ifndef NOU_FEATURE_GAMES
#define NOU_FEATURE_GAMES 1
#endif
#ifndef NOU_FEATURE_APPS
#define NOU_FEATURE_APPS 1
#endif

#if !NOU_FEATURE_WIFI
#undef NOU_FEATURE_WEBUI
#define NOU_FEATURE_WEBUI 0
#undef NOU_FEATURE_STORE
#define NOU_FEATURE_STORE 0
#endif
