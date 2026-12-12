#include "Time/TimeService.h"

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "Core/Util.h"

namespace TimeSvc {
namespace {

struct Zone {
  const char* label;
  const char* posix;
};
const Zone kZones[] = {
    {"UTC", "UTC0"},
    {"London", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Paris / Berlin / Rome", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Athens / Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Moscow / Istanbul", "<+03>-3"},
    {"Dubai", "<+04>-4"},
    {"Karachi", "PKT-5"},
    {"Delhi", "IST-5:30"},
    {"Dhaka", "<+06>-6"},
    {"Bangkok / Jakarta", "<+07>-7"},
    {"Beijing / Singapore", "CST-8"},
    {"Tokyo / Seoul", "JST-9"},
    {"Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"},
    {"Sao Paulo", "<-03>3"},
    {"New York", "EST5EDT,M3.2.0,M11.1.0"},
    {"Chicago", "CST6CDT,M3.2.0,M11.1.0"},
    {"Mexico City", "CST6"},
    {"Denver", "MST7MDT,M3.2.0,M11.1.0"},
    {"Phoenix", "MST7"},
    {"Los Angeles", "PST8PDT,M3.2.0,M11.1.0"},
    {"Anchorage", "AKST9AKDT,M3.2.0,M11.1.0"},
    {"Honolulu", "HST10"},
};
constexpr uint8_t kZoneCount = sizeof(kZones) / sizeof(kZones[0]);

uint8_t gTz = 0;
bool gNtp = true;
bool gSynced = false;       // an NTP request has been issued for this connection
bool gWasConnected = false;

void applyZone() {
  setenv("TZ", kZones[gTz < kZoneCount ? gTz : 0].posix, 1);
  tzset();
}

}  // namespace

uint8_t tzCount() { return kZoneCount; }
const char* tzLabel(uint8_t i) { return kZones[i < kZoneCount ? i : 0].label; }

void begin(uint8_t tzIndex, bool ntp) {
  gTz = tzIndex < kZoneCount ? tzIndex : 0;
  gNtp = ntp;
  applyZone();
}

void configure(uint8_t tzIndex, bool ntp) {
  gTz = tzIndex < kZoneCount ? tzIndex : 0;
  gNtp = ntp;
  applyZone();
  gSynced = false;   // issue a fresh request on the next tick when connected
}

void syncNow() {
  configTzTime(kZones[gTz < kZoneCount ? gTz : 0].posix, "pool.ntp.org", "time.nist.gov");
  gSynced = true;
}

void tick(uint32_t, bool wifiConnected) {
  if (wifiConnected && gNtp && (!gSynced || !gWasConnected)) syncNow();
  if (!wifiConnected) gSynced = false;
  gWasConnected = wifiConnected;
}

bool valid() { return time(nullptr) > 1700000000L; }   // after Nov 2023 = it has been set

bool local(struct tm& out) {
  if (!valid()) return false;
  const time_t t = time(nullptr);
  localtime_r(&t, &out);
  return true;
}

bool setManual(int year, int month, int day, int hour, int minute) {
  struct tm tmv = {};
  tmv.tm_year = year - 1900;
  tmv.tm_mon = month - 1;
  tmv.tm_mday = day;
  tmv.tm_hour = hour;
  tmv.tm_min = minute;
  tmv.tm_isdst = -1;
  const time_t t = mktime(&tmv);
  if (t < 1700000000L) return false;
  struct timeval tv = {t, 0};
  return settimeofday(&tv, nullptr) == 0;
}

}  // namespace TimeSvc
