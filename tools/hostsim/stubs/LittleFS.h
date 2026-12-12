#pragma once
#include "FS.h"
class LittleFSFS : public fs::FS {
 public:
  LittleFSFS() : FS(&hostsim::rootFlash) {}
  bool begin(bool = false, const char* = "/lfs", uint8_t = 10, const char* = "spiffs") { std::filesystem::create_directories(hostsim::rootFlash); return true; }
  void end() {}
  bool format() { return true; }
  uint64_t totalBytes() { return 3604480ULL; }
  uint64_t usedBytes() { return 262144ULL; }
};
inline LittleFSFS LittleFS;
