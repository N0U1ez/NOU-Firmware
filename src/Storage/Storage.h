// Two volumes: the microSD card (shared SPI bus, CS 13) and the internal flash file system
// (LittleFS on the "spiffs" partition). Everything the firmware writes goes under /NOU.
#pragma once
#include <FS.h>
#include <stddef.h>
#include <stdint.h>

namespace Storage {

enum class Vol : uint8_t { Sd = 0, Flash = 1 };
constexpr int kVolCount = 2;

bool begin(bool mountSd);          // flash always; the SD card only when mountSd is true
bool mountSd();                    // (re)mount the card, returns true when usable
void unmountSd();
bool mounted(Vol v);
fs::FS& fs(Vol v);
const char* volName(Vol v);        // "SD card" / "Flash"
Vol preferred();                   // honours the setting, falls back to whatever is mounted
void setPreference(uint8_t pref);  // 0 auto (SD first), 1 SD, 2 flash

bool exists(Vol v, const char* path);
bool isDir(Vol v, const char* path);
bool ensureDir(Vol v, const char* path);   // creates every missing parent
bool writeFile(Vol v, const char* path, const void* data, size_t len);
size_t readFile(Vol v, const char* path, char* buf, size_t cap);   // bytes read (not terminated)
bool removeTree(Vol v, const char* path);
bool copyFile(Vol from, const char* fromPath, Vol to, const char* toPath);

bool safePath(const char* path);   // absolute, no "..", no control characters, short enough
void joinPath(char* out, size_t cap, const char* dir, const char* name);
uint64_t totalBytes(Vol v);
uint64_t usedBytes(Vol v);
bool formatFlash();

}  // namespace Storage
