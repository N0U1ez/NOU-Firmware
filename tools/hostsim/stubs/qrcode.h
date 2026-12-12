// Fake QR generator for the simulator: deterministic pattern with correct finder squares.
#pragma once
#include <stdint.h>
#include <string.h>
#define ECC_LOW 0
struct QRCode { uint8_t size; uint8_t* data; uint32_t seed; };
inline uint16_t qrcode_getBufferSize(uint8_t v) { const int s = 17 + 4 * v; return (uint16_t)((s * s + 7) / 8); }
inline int8_t qrcode_initText(QRCode* q, uint8_t* buf, uint8_t v, uint8_t, const char* t) {
  if (strlen(t) > (size_t)(10 + 10 * v)) return -1;
  q->size = (uint8_t)(17 + 4 * v); q->data = buf; q->seed = 2166136261u;
  for (const char* c = t; *c; c++) q->seed = (q->seed ^ (uint8_t)*c) * 16777619u;
  return 0;
}
inline bool qrcode_getModule(QRCode* q, uint8_t x, uint8_t y) {
  const int s = q->size;
  auto finder = [&](int fx, int fy) { const int dx = x - fx, dy = y - fy; if (dx < 0 || dy < 0 || dx > 6 || dy > 6) return -1; return (dx == 0 || dy == 0 || dx == 6 || dy == 6 || (dx >= 2 && dx <= 4 && dy >= 2 && dy <= 4)) ? 1 : 0; };
  int f = finder(0, 0); if (f < 0) f = finder(s - 7, 0); if (f < 0) f = finder(0, s - 7);
  if (f >= 0) return f == 1;
  uint32_t h = q->seed ^ (uint32_t)(x * 73856093u) ^ (uint32_t)(y * 19349663u);
  h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
  return (h & 1) != 0;
}
