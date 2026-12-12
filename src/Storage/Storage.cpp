#include "Storage/Storage.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <SD.h>
#include <string.h>

#include "Core/Board.h"
#include "Core/Log.h"
#include "Core/Util.h"
#include "Core/Watchdog.h"
#include "Display/Display.h"

namespace Storage {
namespace {

bool gFlashOk = false;
bool gSdOk = false;
uint8_t gPref = 0;

}  // namespace

bool begin(bool withSd) {
  // First attempt without formatting; if the partition has never held a file system, format once.
  gFlashOk = LittleFS.begin(false, "/lfs", 10, "spiffs");
  if (!gFlashOk) {
    LOGW("storage", "flash FS not mountable, formatting once");
    gFlashOk = LittleFS.begin(true, "/lfs", 10, "spiffs");
  }
  if (withSd) mountSd();
  LOGI("storage", "flash %s, SD %s", gFlashOk ? "ok" : "FAILED", gSdOk ? "ok" : "absent");
  return gFlashOk || gSdOk;
}

bool mountSd() {
  if (gSdOk) return true;
  digitalWrite(Board::kSdCs, HIGH);
  gSdOk = SD.begin(Board::kSdCs, Display::spi(), 10000000, "/sd", 5, false) && SD.cardType() != CARD_NONE;
  if (!gSdOk) SD.end();
  return gSdOk;
}

void unmountSd() {
  if (!gSdOk) return;
  SD.end();
  gSdOk = false;
}

bool mounted(Vol v) { return v == Vol::Sd ? gSdOk : gFlashOk; }

fs::FS& fs(Vol v) {
  if (v == Vol::Sd) return SD;
  return LittleFS;
}

const char* volName(Vol v) { return v == Vol::Sd ? "SD card" : "Flash"; }

void setPreference(uint8_t pref) { gPref = pref > 2 ? 0 : pref; }

Vol preferred() {
  if (gPref == 2 && gFlashOk) return Vol::Flash;
  if (gPref == 1 && gSdOk) return Vol::Sd;
  if (gSdOk) return Vol::Sd;
  return Vol::Flash;
}

bool exists(Vol v, const char* path) { return mounted(v) && fs(v).exists(path); }

bool isDir(Vol v, const char* path) {
  if (!mounted(v)) return false;
  File f = fs(v).open(path, "r");
  const bool d = f && f.isDirectory();
  if (f) f.close();
  return d;
}

bool safePath(const char* path) {
  if (!path || path[0] != '/' || strlen(path) > 120) return false;
  for (const char* c = path; *c; c++) {
    if ((uint8_t)*c < 32 || *c == '\\') return false;
  }
  return strstr(path, "..") == nullptr;
}

bool ensureDir(Vol v, const char* path) {
  if (!mounted(v) || !safePath(path)) return false;
  char tmp[128];
  copyStr(tmp, sizeof(tmp), path);
  for (char* p = tmp + 1; *p; p++) {
    if (*p != '/') continue;
    *p = '\0';
    if (!fs(v).exists(tmp) && !fs(v).mkdir(tmp)) return false;
    *p = '/';
  }
  return fs(v).exists(tmp) || fs(v).mkdir(tmp);
}

bool writeFile(Vol v, const char* path, const void* data, size_t len) {
  if (!mounted(v) || !safePath(path)) return false;
  char dir[128];
  copyStr(dir, sizeof(dir), path);
  char* slash = strrchr(dir, '/');
  if (slash && slash != dir) {
    *slash = '\0';
    if (!ensureDir(v, dir)) return false;
  }
  File f = fs(v).open(path, FILE_WRITE);
  if (!f) return false;
  const size_t n = len ? f.write((const uint8_t*)data, len) : 0;
  f.close();
  return n == len;
}

size_t readFile(Vol v, const char* path, char* buf, size_t cap) {
  if (!mounted(v) || !safePath(path) || cap == 0) return 0;
  File f = fs(v).open(path, "r");
  if (!f || f.isDirectory()) return 0;
  const size_t n = f.read((uint8_t*)buf, cap);
  f.close();
  return n;
}

bool removeTree(Vol v, const char* path) {
  if (!mounted(v) || !safePath(path) || !strcmp(path, "/")) return false;
  if (!isDir(v, path)) return fs(v).remove(path);
  char child[128];
  for (int guard = 0; guard < 2000; guard++) {  // re-open each round: removing while iterating is unsafe
    Watchdog::feed();
    File d = fs(v).open(path, "r");
    if (!d) return false;
    File e = d.openNextFile();
    if (!e) {
      d.close();
      break;
    }
    const char* nm = e.name();
    const char* sl = strrchr(nm, '/');
    joinPath(child, sizeof(child), path, sl ? sl + 1 : nm);
    e.close();
    d.close();
    if (!removeTree(v, child)) return false;
  }
  return fs(v).rmdir(path);
}

bool copyFile(Vol from, const char* fromPath, Vol to, const char* toPath) {
  if (!mounted(from) || !mounted(to) || !safePath(fromPath) || !safePath(toPath)) return false;
  File in = fs(from).open(fromPath, "r");
  if (!in || in.isDirectory()) return false;
  char dir[128];
  copyStr(dir, sizeof(dir), toPath);
  char* slash = strrchr(dir, '/');
  if (slash && slash != dir) {
    *slash = '\0';
    ensureDir(to, dir);
  }
  File out = fs(to).open(toPath, FILE_WRITE);
  if (!out) {
    in.close();
    return false;
  }
  uint8_t buf[512];
  bool ok = true;
  for (;;) {
    Watchdog::feed();
    const size_t n = in.read(buf, sizeof(buf));
    if (n == 0) break;
    if (out.write(buf, n) != n) {
      ok = false;
      break;
    }
  }
  in.close();
  out.close();
  return ok;
}

void joinPath(char* out, size_t cap, const char* dir, const char* name) {
  if (!strcmp(dir, "/")) snprintf(out, cap, "/%s", name);
  else snprintf(out, cap, "%s/%s", dir, name);
}

uint64_t totalBytes(Vol v) {
  if (!mounted(v)) return 0;
  return v == Vol::Sd ? SD.totalBytes() : LittleFS.totalBytes();
}

uint64_t usedBytes(Vol v) {
  if (!mounted(v)) return 0;
  return v == Vol::Sd ? SD.usedBytes() : LittleFS.usedBytes();
}

bool formatFlash() {
  LittleFS.end();
  gFlashOk = LittleFS.format() && LittleFS.begin(false, "/lfs", 10, "spiffs");
  return gFlashOk;
}

}  // namespace Storage
