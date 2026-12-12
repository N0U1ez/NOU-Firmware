#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <map>
#include <string>
#include "Arduino.h"
namespace hostsim { inline bool prefsFail = false; inline std::map<std::string, std::map<std::string, std::string>> prefsStore; }
class Preferences {
 public:
  bool begin(const char* ns, bool = false) { ns_ = ns; return !hostsim::prefsFail; }
  void end() {}
  bool clear() { hostsim::prefsStore[ns_].clear(); return true; }
  bool remove(const char* k) { return hostsim::prefsStore[ns_].erase(k) > 0; }
  bool isKey(const char* k) { return hostsim::prefsStore[ns_].count(k) > 0; }
  uint8_t getUChar(const char* k, uint8_t d = 0) { auto& m = hostsim::prefsStore[ns_]; auto it = m.find(k); return it == m.end() ? d : (uint8_t)it->second[0]; }
  size_t putUChar(const char* k, uint8_t v) { hostsim::prefsStore[ns_][k] = std::string(1, (char)v); return 1; }
  uint32_t getUInt(const char* k, uint32_t d = 0) { auto& m = hostsim::prefsStore[ns_]; auto it = m.find(k); if (it == m.end()) return d; uint32_t v; memcpy(&v, it->second.data(), 4); return v; }
  size_t putUInt(const char* k, uint32_t v) { hostsim::prefsStore[ns_][k] = std::string((const char*)&v, 4); return 4; }
  size_t putBytes(const char* k, const void* v, size_t n) { hostsim::prefsStore[ns_][k] = std::string((const char*)v, n); return n; }
  size_t getBytesLength(const char* k) { auto& m = hostsim::prefsStore[ns_]; auto it = m.find(k); return it == m.end() ? 0 : it->second.size(); }
  size_t getBytes(const char* k, void* buf, size_t max) { auto& m = hostsim::prefsStore[ns_]; auto it = m.find(k); if (it == m.end()) return 0; size_t n = it->second.size() < max ? it->second.size() : max; memcpy(buf, it->second.data(), n); return n; }
  String getString(const char* k, const char* d = "") { auto& m = hostsim::prefsStore[ns_]; auto it = m.find(k); return String(it == m.end() ? d : it->second.c_str()); }
  size_t putString(const char* k, const char* v) { hostsim::prefsStore[ns_][k] = v; return strlen(v); }
 private:
  std::string ns_;
};
