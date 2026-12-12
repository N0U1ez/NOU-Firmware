#include "Infrared/FlipperIr.h"

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

#include "Infrared/Ir.h"
#include "Core/Util.h"
#include "Storage/Storage.h"

namespace FlipperIr {
namespace {

uint16_t gRaw[600];

// "04 00 00 00" -> little endian number
uint32_t parseBytes(const char* s) {
  uint32_t v = 0;
  int shift = 0;
  while (*s && shift < 32) {
    while (*s == ' ') s++;
    if (!*s) break;
    char* end;
    const unsigned long b = strtoul(s, &end, 16);
    if (end == s) break;
    v |= (uint32_t)(b & 0xFF) << shift;
    shift += 8;
    s = end;
  }
  return v;
}

struct Reader {
  File f;
  uint8_t buf[128];
  int n = 0, pos = 0;
  int next() {
    if (pos >= n) {
      n = (int)f.read(buf, sizeof(buf));
      pos = 0;
      if (n <= 0) return -1;
    }
    return buf[pos++];
  }
};

// Parses the file; calls emit(signal, index) for each complete signal; stops when emit returns true.
template <typename Fn>
int parse(uint8_t vol, const char* path, Fn emit) {
  Reader r;
  r.f = Storage::fs((Storage::Vol)vol).open(path, "r");
  if (!r.f || r.f.isDirectory()) return -1;
  Signal cur;
  memset(&cur, 0, sizeof(cur));
  bool have = false;
  int index = 0;
  char line[128];
  int ll = 0;
  bool inData = false;
  bool inNum = false;
  uint32_t num = 0;
  int rawN = 0;
  auto flush = [&]() -> bool {
    bool stop = false;
    if (have && cur.name[0]) {
      cur.rawCount = (uint16_t)rawN;
      cur.sendable = cur.raw ? (rawN >= 2) : Ir::protocolSendable(cur.protocol);
      stop = emit(cur, index++);
    }
    memset(&cur, 0, sizeof(cur));
    have = false;
    rawN = 0;
    return stop;
  };
  bool stopped = false;
  for (int c = r.next(); c >= 0 && !stopped; c = r.next()) {
    if (inData) {   // stream the numbers of a (possibly very long) raw data line
      if (c >= '0' && c <= '9') { num = num * 10 + (uint32_t)(c - '0'); inNum = true; continue; }
      if (inNum) {
        if (rawN < 600) gRaw[rawN++] = (uint16_t)(num > 65535 ? 65535 : num);
        num = 0;
        inNum = false;
      }
      if (c == '\n') inData = false;
      continue;
    }
    if (c == '\r') continue;
    if (c != '\n') {
      if (ll < (int)sizeof(line) - 1) line[ll++] = (char)c;
      if (ll == 5 && !memcmp(line, "data:", 5)) {   // long raw list: stream the numbers instead of buffering
        inData = true;
        inNum = false;
        num = 0;
        rawN = 0;
        ll = 0;
      }
      continue;
    }
    line[ll] = '\0';
    ll = 0;
    if (line[0] == '#') { stopped = flush(); continue; }
    char* colon = strchr(line, ':');
    if (!colon) continue;
    *colon = '\0';
    const char* key = line;
    const char* val = colon + 1;
    while (*val == ' ') val++;
    if (!strcmp(key, "name")) {
      if (have) stopped = flush();
      copyStr(cur.name, sizeof(cur.name), val);
      have = true;
    } else if (!strcmp(key, "type")) {
      cur.raw = !strcmp(val, "raw");
    } else if (!strcmp(key, "protocol")) {
      copyStr(cur.protocol, sizeof(cur.protocol), val);
    } else if (!strcmp(key, "address")) {
      cur.address = parseBytes(val);
    } else if (!strcmp(key, "command")) {
      cur.command = parseBytes(val);
    } else if (!strcmp(key, "frequency")) {
      cur.freqHz = (uint32_t)atol(val);
    }
  }
  if (!stopped) flush();
  r.f.close();
  return index;
}

}  // namespace

int list(uint8_t vol, const char* path, Signal* out, int max) {
  int count = 0;
  const int r = parse(vol, path, [&](const Signal& s, int) {
    if (count < max) out[count++] = s;
    return count >= max;
  });
  return r < 0 ? -1 : count;
}

bool send(uint8_t vol, const char* path, int index) {
  bool sent = false;
  parse(vol, path, [&](const Signal& s, int i) {
    if (i != index) return false;
    if (s.raw) sent = Ir::sendRaw(gRaw, s.rawCount, s.freqHz ? s.freqHz : 38000);
    else sent = Ir::sendProtocol(s.protocol, s.address, s.command);
    return true;
  });
  return sent;
}

}  // namespace FlipperIr
