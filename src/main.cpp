// NOU Firmware entry point. All logic lives in Core/App.cpp and the module folders.
#include <Arduino.h>

#include "Core/App.h"

// The HTTPS client (App Store) needs several KB of stack on top of the UI call chain, more than the
// default 8 KB of the Arduino loop task. Arduino-ESP32 asks this function for the size; if a core
// version does not, the line is simply unused.
size_t getArduinoLoopTaskStackSize(void) { return 16 * 1024; }

void setup() { App::begin(); }

void loop() { App::loop(); }
