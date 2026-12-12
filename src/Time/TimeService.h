// Wall-clock time: time zone table, NTP sync over Wi-Fi, or a manually set clock.
#pragma once
#include <stdint.h>
#include <time.h>

namespace TimeSvc {
void begin(uint8_t tzIndex, bool ntp);
void configure(uint8_t tzIndex, bool ntp);        // after the settings changed
void tick(uint32_t nowMs, bool wifiConnected);    // starts NTP once when the network comes up
bool valid();                                     // clock holds a plausible date
bool local(struct tm& out);                       // local time, false while not valid
bool setManual(int year, int month, int day, int hour, int minute);   // in the chosen time zone
void syncNow();                                   // force an NTP request
uint8_t tzCount();
const char* tzLabel(uint8_t index);
}  // namespace TimeSvc
