// Host-simulator stand-in for Arduino.h (only what NOU Firmware uses).
#pragma once
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <string>

#define IRAM_ATTR
#define DRAM_ATTR
#define HIGH 1
#define LOW 0
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define CHANGE 1
#define digitalPinToInterrupt(p) (p)
#define ESP_ARDUINO_VERSION_MAJOR 2
#define ESP_ARDUINO_VERSION_MINOR 0
#define ESP_ARDUINO_VERSION_PATCH 17

namespace hostsim {
extern uint32_t now;            // fake clock, milliseconds
extern uint32_t fakePsramFree;  // shrinks when a sprite is "allocated"
extern uint32_t fakeHeapFree;
}  // namespace hostsim

inline uint32_t millis() { return hostsim::now; }
inline uint32_t micros() { static uint32_t extra = 0; extra += 13; return hostsim::now * 1000u + extra; }
inline void yield() {}
inline void delayMicroseconds(uint32_t) {}
#define portTICK_PERIOD_MS 1
#define PROGMEM
#define PGM_P const char*
#define FILE_READ "r"
#define FILE_WRITE "w"
#define FILE_APPEND "a"
inline void delay(uint32_t ms) { hostsim::now += ms; }
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t, uint8_t) {}
inline int digitalRead(uint8_t pin) { return pin == 10 ? LOW : HIGH; }  // nothing pressed; MISO low = chip ready
inline void attachInterrupt(uint8_t, void (*)(void), int) {}
inline void detachInterrupt(uint8_t) {}
inline void configTzTime(const char*, const char*, const char* = nullptr, const char* = nullptr) {}
inline double ledcSetup(uint8_t, double f, uint8_t) { return f; }
inline void ledcAttachPin(uint8_t, uint8_t) {}
inline void ledcWrite(uint8_t, uint32_t) {}
inline bool psramFound() { return true; }

typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(m) ((void)(m))
#define portEXIT_CRITICAL(m) ((void)(m))
#define portENTER_CRITICAL_ISR(m) ((void)(m))
#define portEXIT_CRITICAL_ISR(m) ((void)(m))

struct HostSerial {
  void begin(unsigned long) {}
  int printf(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    va_list ap;
    va_start(ap, fmt);
    const int n = vprintf(fmt, ap);
    va_end(ap);
    return n;
  }
};
inline HostSerial Serial;

struct EspClass {
  uint32_t getFreeHeap() { return hostsim::fakeHeapFree; }
  uint32_t getMinFreeHeap() { return hostsim::fakeHeapFree - 20000; }
  uint32_t getMaxAllocHeap() { return hostsim::fakeHeapFree - 60000; }
  uint32_t getFreePsram() { return hostsim::fakePsramFree; }
  uint32_t getPsramSize() { return 8u * 1024u * 1024u; }
  const char* getChipModel() { return "ESP32-S3"; }
  uint8_t getChipRevision() { return 2; }
  uint8_t getChipCores() { return 2; }
  uint32_t getCpuFreqMHz() { return 240; }
  uint32_t getFlashChipSize() { return 16u * 1024u * 1024u; }
  uint32_t getFlashChipSpeed() { return 80000000u; }
  const char* getSdkVersion() { return "v4.4.7"; }
  void restart() { printf("[sim] ESP.restart()\n"); }
};
inline EspClass ESP;

class String {
 public:
  String() {}
  String(const char* s) : s_(s ? s : "") {}
  String(const std::string& s) : s_(s) {}
  const char* c_str() const { return s_.c_str(); }
  size_t length() const { return s_.size(); }
  int indexOf(const char* t) const { auto p = s_.find(t); return p == std::string::npos ? -1 : (int)p; }
  int indexOf(char c) const { auto p = s_.find(c); return p == std::string::npos ? -1 : (int)p; }
  int lastIndexOf(char c) const { auto p = s_.rfind(c); return p == std::string::npos ? -1 : (int)p; }
  String substring(unsigned from) const { return String(s_.substr(from)); }
  String substring(unsigned from, unsigned to) const { return String(s_.substr(from, to - from)); }
  char operator[](size_t i) const { return s_[i]; }
  bool operator==(const char* o) const { return s_ == o; }
  bool operator!=(const char* o) const { return s_ != o; }
  long toInt() const { return atol(s_.c_str()); }
 private:
  std::string s_;
};
class IPAddress {
 public:
  IPAddress() {}
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d) { v_[0] = a; v_[1] = b; v_[2] = c; v_[3] = d; }
  uint8_t operator[](int i) const { return v_[i]; }
  String toString() const { char b[20]; snprintf(b, sizeof b, "%u.%u.%u.%u", v_[0], v_[1], v_[2], v_[3]); return String(b); }
 private:
  uint8_t v_[4] = {0, 0, 0, 0};
};
