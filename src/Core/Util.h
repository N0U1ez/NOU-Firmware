// Small dependency-free helpers (the Arduino min/max macros differ between cores).
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#define NOU_COUNT_OF(a) (sizeof(a) / sizeof((a)[0]))

inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline int mini(int a, int b) { return a < b ? a : b; }
inline int maxi(int a, int b) { return a > b ? a : b; }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Copies at most cap-1 characters and always terminates.
inline void copyStr(char* dst, size_t cap, const char* src) {
  if (cap == 0) return;
  size_t i = 0;
  for (; src && src[i] && i + 1 < cap; i++) dst[i] = src[i];
  dst[i] = '\0';
}

// Human readable size: 512 B, 1.5 KB, 23.4 MB, 7.2 GB (buffer of at least 12 bytes).
inline void fmtBytes(char* out, size_t cap, unsigned long long b) {
  if (b < 1024ULL) snprintf(out, cap, "%llu B", b);
  else if (b < 1024ULL * 1024ULL) snprintf(out, cap, "%.1f KB", (double)b / 1024.0);
  else if (b < 1024ULL * 1024ULL * 1024ULL) snprintf(out, cap, "%.1f MB", (double)b / 1048576.0);
  else snprintf(out, cap, "%.1f GB", (double)b / 1073741824.0);
}
