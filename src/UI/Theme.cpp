#include "UI/Theme.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <Arduino.h>

#include "Core/Util.h"
#include "Storage/Storage.h"

namespace Theme {
namespace {

//                      name        bg                 panel              panelHi            line
//                      text               textDim            accent             accent2
//                      onAccent           ok                 warn               err               r  glow
constexpr Palette kThemes[kThemeCount] = {
    {"NOU Dark", rgb(11, 14, 20), rgb(19, 24, 36), rgb(27, 36, 56), rgb(36, 48, 73),
     rgb(230, 237, 247), rgb(133, 147, 171), rgb(59, 130, 246), rgb(34, 211, 238),
     rgb(8, 12, 20), rgb(52, 211, 153), rgb(251, 191, 36), rgb(248, 113, 113), 8, true},
    {"NOU Blue", rgb(6, 14, 36), rgb(12, 26, 61), rgb(20, 41, 90), rgb(31, 58, 120),
     rgb(234, 242, 255), rgb(143, 168, 214), rgb(76, 154, 255), rgb(103, 232, 249),
     rgb(4, 10, 28), rgb(52, 211, 153), rgb(251, 191, 36), rgb(248, 113, 113), 8, true},
    {"NOU Cyber", rgb(4, 7, 12), rgb(10, 18, 28), rgb(15, 34, 51), rgb(18, 72, 92),
     rgb(216, 246, 255), rgb(111, 163, 181), rgb(0, 229, 255), rgb(41, 121, 255),
     rgb(2, 8, 12), rgb(52, 211, 153), rgb(251, 191, 36), rgb(248, 113, 113), 0, true},
    {"NOU Minimal", rgb(15, 15, 16), rgb(23, 24, 26), rgb(35, 37, 40), rgb(46, 49, 53),
     rgb(242, 243, 245), rgb(138, 143, 152), rgb(140, 180, 232), rgb(168, 199, 240),
     rgb(12, 14, 18), rgb(52, 211, 153), rgb(251, 191, 36), rgb(248, 113, 113), 4, false},
};

struct AccentOption {
  const char* name;
  uint16_t color;
};
constexpr AccentOption kAccents[kAccentCount] = {
    {"Theme default", 0},
    {"Blue", rgb(59, 130, 246)},
    {"Cyan", rgb(34, 211, 238)},
    {"Sky", rgb(56, 189, 248)},
    {"Indigo", rgb(99, 102, 241)},
    {"Teal", rgb(45, 212, 191)},
    {"Ice", rgb(186, 230, 253)},
};

Palette gCurrent = kThemes[0];

struct Custom {
  char name[24];
  Palette pal;
  uint8_t vol;
};
Custom gCustom[kMaxCustom];
uint8_t gCustomCount = 0;
char gWorkingName[24] = "Custom";

constexpr const char* kThemeDir = "/NOU/themes";

int hexNibble(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool parseColor(const char* s, uint16_t& out) {
  int v[6];
  for (int i = 0; i < 6; i++) {
    v[i] = hexNibble(s[i]);
    if (v[i] < 0) return false;
  }
  out = rgb((uint8_t)(v[0] * 16 + v[1]), (uint8_t)(v[2] * 16 + v[3]), (uint8_t)(v[4] * 16 + v[5]));
  return true;
}

void toRgb888(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) {
  r = (uint8_t)(((c >> 11) & 31) * 255 / 31);
  g = (uint8_t)(((c >> 5) & 63) * 255 / 63);
  b = (uint8_t)((c & 31) * 255 / 31);
}

void safeFileName(const char* name, char* out, size_t cap) {
  size_t n = 0;
  for (const char* c = name; *c && n + 1 < cap; c++) {
    const bool ok = (*c >= '0' && *c <= '9') || (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || *c == '-' || *c == '_';
    out[n++] = ok ? *c : '_';
  }
  out[n] = '\0';
  if (n == 0) copyStr(out, cap, "theme");
}

}  // namespace

uint16_t lerp565(uint16_t a, uint16_t b, uint8_t t) {
  const int ar = (a >> 11) & 31, ag = (a >> 5) & 63, ab = a & 31;
  const int br = (b >> 11) & 31, bg = (b >> 5) & 63, bb = b & 31;
  const int r = ar + ((br - ar) * t) / 255;
  const int g = ag + ((bg - ag) * t) / 255;
  const int bl = ab + ((bb - ab) * t) / 255;
  return (uint16_t)((r << 11) | (g << 5) | bl);
}

void apply(uint8_t themeIndex, uint8_t accentIndex) {
  if (themeIndex >= kThemeCount) themeIndex = 0;
  if (accentIndex >= kAccentCount) accentIndex = 0;
  gCurrent = kThemes[themeIndex];
  if (accentIndex != 0) {
    gCurrent.accent = kAccents[accentIndex].color;
    gCurrent.accent2 = lerp565(gCurrent.accent, 0xFFFF, 90);
  }
}

bool parseNth(const char* text, Palette& out, char* nameOut, size_t cap) {
  Palette p = kThemes[0];
  char name[24] = "";
  bool any = false;
  const char* c = text;
  while (*c) {
    const char* eol = strchr(c, '\n');
    const size_t len = eol ? (size_t)(eol - c) : strlen(c);
    char line[64];
    const size_t n = len < sizeof(line) - 1 ? len : sizeof(line) - 1;
    memcpy(line, c, n);
    line[n] = '\0';
    if (n && line[n - 1] == '\r') line[n - 1] = '\0';
    c += len + (eol ? 1 : 0);
    char* eq = strchr(line, '=');
    if (!eq) continue;
    *eq = '\0';
    const char* key = line;
    const char* val = eq + 1;
    uint16_t col = 0;
    if (!strcmp(key, "name")) { copyStr(name, sizeof(name), val); any = true; }
    else if (!strcmp(key, "radius")) { p.radius = (uint8_t)clampi(atoi(val), 0, 16); any = true; }
    else if (!strcmp(key, "glow")) { p.glow = atoi(val) != 0; any = true; }
    else if (strlen(val) >= 6 && parseColor(val, col)) {
      uint16_t* dst = nullptr;
      if (!strcmp(key, "bg")) dst = &p.bg;
      else if (!strcmp(key, "panel")) dst = &p.panel;
      else if (!strcmp(key, "panelHi")) dst = &p.panelHi;
      else if (!strcmp(key, "line")) dst = &p.line;
      else if (!strcmp(key, "text")) dst = &p.text;
      else if (!strcmp(key, "textDim")) dst = &p.textDim;
      else if (!strcmp(key, "accent")) dst = &p.accent;
      else if (!strcmp(key, "accent2")) dst = &p.accent2;
      else if (!strcmp(key, "onAccent")) dst = &p.onAccent;
      else if (!strcmp(key, "ok")) dst = &p.ok;
      else if (!strcmp(key, "warn")) dst = &p.warn;
      else if (!strcmp(key, "err")) dst = &p.err;
      if (dst) { *dst = col; any = true; }
    }
  }
  if (!any || !name[0]) return false;
  p.name = nullptr;
  out = p;
  if (nameOut && cap) copyStr(nameOut, cap, name);
  return true;
}

size_t formatNth(char* out, size_t cap, const char* name, const Palette& p) {
  struct Field { const char* key; uint16_t value; };
  const Field f[] = {{"bg", p.bg}, {"panel", p.panel}, {"panelHi", p.panelHi}, {"line", p.line}, {"text", p.text},
                     {"textDim", p.textDim}, {"accent", p.accent}, {"accent2", p.accent2}, {"onAccent", p.onAccent},
                     {"ok", p.ok}, {"warn", p.warn}, {"err", p.err}};
  int n = snprintf(out, cap, "name=%s\n", name);
  for (const Field& e : f) {
    uint8_t r, g, b;
    toRgb888(e.value, r, g, b);
    if (n > 0 && (size_t)n < cap) n += snprintf(out + n, cap - (size_t)n, "%s=%02X%02X%02X\n", e.key, r, g, b);
  }
  if (n > 0 && (size_t)n < cap) n += snprintf(out + n, cap - (size_t)n, "radius=%u\nglow=%u\n", (unsigned)p.radius, p.glow ? 1u : 0u);
  return n > 0 ? (size_t)n : 0;
}

void reloadCustom() {
  gCustomCount = 0;
  for (int vi = 0; vi < Storage::kVolCount; vi++) {
    const Storage::Vol v = (Storage::Vol)vi;
    if (!Storage::mounted(v) || !Storage::isDir(v, kThemeDir)) continue;
    File dir = Storage::fs(v).open(kThemeDir, "r");
    if (!dir) continue;
    File e = dir.openNextFile();
    while (e && gCustomCount < kMaxCustom) {
      const char* nm = e.name();
      const char* sl = strrchr(nm, '/');
      const char* leaf = sl ? sl + 1 : nm;
      const size_t l = strlen(leaf);
      const bool candidate = !e.isDirectory() && l > 4 && strcasecmp(leaf + l - 4, ".nth") == 0;
      char path[96];
      Storage::joinPath(path, sizeof(path), kThemeDir, leaf);
      e.close();
      if (candidate) {
        char text[640];
        const size_t got = Storage::readFile(v, path, text, sizeof(text) - 1);
        text[got] = '\0';
        Custom c;
        if (parseNth(text, c.pal, c.name, sizeof(c.name))) {
          c.pal.name = nullptr;
          c.vol = (uint8_t)vi;
          gCustom[gCustomCount] = c;
          gCustom[gCustomCount].pal.name = gCustom[gCustomCount].name;
          gCustomCount++;
        }
      }
      e = dir.openNextFile();
    }
    dir.close();
  }
}

uint8_t customCount() { return gCustomCount; }
const char* customName(uint8_t i) { return i < gCustomCount ? gCustom[i].name : ""; }
const Palette& customPalette(uint8_t i) { return gCustom[i < gCustomCount ? i : 0].pal; }
uint8_t customVolume(uint8_t i) { return i < gCustomCount ? gCustom[i].vol : 0; }

void applyPalette(const Palette& p) {
  gCurrent = p;
  if (!gCurrent.name) gCurrent.name = gWorkingName;
}

void applyByName(uint8_t builtinIndex, const char* customNameStr, uint8_t accentIndex) {
  if (customNameStr && customNameStr[0]) {
    for (uint8_t i = 0; i < gCustomCount; i++) {
      if (!strcmp(gCustom[i].name, customNameStr)) {
        gCurrent = gCustom[i].pal;
        if (accentIndex != 0 && accentIndex < kAccentCount) {
          gCurrent.accent = kAccents[accentIndex].color;
          gCurrent.accent2 = lerp565(gCurrent.accent, 0xFFFF, 90);
        }
        return;
      }
    }
  }
  apply(builtinIndex, accentIndex);
}

bool saveCustom(const char* name, const Palette& p) {
  const Storage::Vol v = Storage::preferred();
  char file[40], path[96], text[640];
  safeFileName(name, file, sizeof(file) - 5);
  snprintf(path, sizeof(path), "%s/%s.nth", kThemeDir, file);
  const size_t n = formatNth(text, sizeof(text), name, p);
  const bool ok = n > 0 && Storage::writeFile(v, path, text, n);
  if (ok) reloadCustom();
  return ok;
}

bool deleteCustom(const char* name) {
  for (uint8_t i = 0; i < gCustomCount; i++) {
    if (strcmp(gCustom[i].name, name) != 0) continue;
    // The file name is derived from the theme name, but may differ for hand-made files: scan.
    const Storage::Vol v = (Storage::Vol)gCustom[i].vol;
    char file[40], path[96];
    safeFileName(name, file, sizeof(file) - 5);
    snprintf(path, sizeof(path), "%s/%s.nth", kThemeDir, file);
    bool ok = Storage::fs(v).remove(path);
    if (!ok) {
      File dir = Storage::fs(v).open(kThemeDir, "r");
      File e = dir ? dir.openNextFile() : File();
      while (e && !ok) {
        const char* nm = e.name();
        const char* sl = strrchr(nm, '/');
        char cand[96], text[640];
        Storage::joinPath(cand, sizeof(cand), kThemeDir, sl ? sl + 1 : nm);
        e.close();
        const size_t got = Storage::readFile(v, cand, text, sizeof(text) - 1);
        text[got] = '\0';
        Palette tmp;
        char nmBuf[24];
        if (parseNth(text, tmp, nmBuf, sizeof(nmBuf)) && !strcmp(nmBuf, name)) ok = Storage::fs(v).remove(cand);
        if (!ok) e = dir.openNextFile();
      }
      if (dir) dir.close();
    }
    reloadCustom();
    return ok;
  }
  return false;
}

bool installNthFile(uint8_t vol, const char* path) {
  char text[640];
  const size_t got = Storage::readFile((Storage::Vol)vol, path, text, sizeof(text) - 1);
  text[got] = '\0';
  Palette p;
  char name[24];
  if (!parseNth(text, p, name, sizeof(name))) return false;
  return saveCustom(name, p);
}

const Palette& pal() { return gCurrent; }
const Palette& themePalette(uint8_t index) { return kThemes[index < kThemeCount ? index : 0]; }
const char* themeName(uint8_t index) { return kThemes[index < kThemeCount ? index : 0].name; }
const char* accentName(uint8_t index) { return kAccents[index < kAccentCount ? index : 0].name; }

uint16_t accentSwatch(uint8_t accentIndex, uint8_t themeIndex) {
  if (accentIndex == 0 || accentIndex >= kAccentCount) return themePalette(themeIndex).accent;
  return kAccents[accentIndex].color;
}

}  // namespace Theme
