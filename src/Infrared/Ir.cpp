#include "Infrared/Ir.h"

#include <Arduino.h>
#include <IRrecv.h>
#include <IRremoteESP8266.h>
#include <IRsend.h>
#include <IRutils.h>
#include <stdio.h>
#include <string.h>

#include "Core/Board.h"
#include "Core/Log.h"
#include "Core/Util.h"

namespace Ir {
namespace {

constexpr int kHistory = 12;
Frame gHist[kHistory];
int gCount = 0;
IRrecv* gRecv = nullptr;
IRsend* gSend = nullptr;
bool gActive = false;

uint8_t rev8(uint8_t v) {
  v = (uint8_t)(((v & 0xF0) >> 4) | ((v & 0x0F) << 4));
  v = (uint8_t)(((v & 0xCC) >> 2) | ((v & 0x33) << 2));
  v = (uint8_t)(((v & 0xAA) >> 1) | ((v & 0x55) << 1));
  return v;
}

void ensureSender() {
  if (gSend) return;
  gSend = new IRsend(Board::kIrTx);
  gSend->begin();
}

}  // namespace

bool beginReceiver() {
  if (!gRecv) {
    gRecv = new IRrecv(Board::kIrRx, 1024, 15, true);
    gRecv->setUnknownThreshold(12);
  }
  gRecv->enableIRIn();
  gActive = true;
  return true;
}

void endReceiver() {
  if (gRecv) gRecv->disableIRIn();
  gActive = false;
}

bool receiverActive() { return gActive; }

bool poll() {
  if (!gActive || !gRecv) return false;
  decode_results r;
  if (!gRecv->decode(&r)) return false;
  Frame f;
  memset(&f, 0, sizeof(f));
  f.proto = (int16_t)r.decode_type;
  copyStr(f.protoName, sizeof(f.protoName), typeToString(r.decode_type).c_str());
  f.value = r.value;
  f.bits = r.bits;
  f.address = r.address;
  f.command = r.command;
  f.at = millis();
  uint16_t* raw = resultToRawArray(&r);
  const uint16_t n = getCorrectedRawLength(&r);
  f.rawCount = n < 128 ? n : 128;
  if (raw) {
    for (uint16_t i = 0; i < f.rawCount; i++) f.raw[i] = raw[i];
    delete[] raw;
  }
  gRecv->resume();
  if (r.repeat || f.rawCount < 6) return false;   // repeat codes and noise are not stored
  for (int i = kHistory - 1; i > 0; i--) gHist[i] = gHist[i - 1];
  gHist[0] = f;
  if (gCount < kHistory) gCount++;
  return true;
}

int historyCount() { return gCount; }
const Frame& history(int i) { return gHist[clampi(i, 0, kHistory - 1)]; }
void clearHistory() { gCount = 0; }

bool sendRaw(const uint16_t* us, int count, uint32_t freqHz) {
  if (!us || count < 2 || count > 600) return false;
  ensureSender();
  const bool wasActive = gActive;
  if (wasActive) endReceiver();   // do not decode our own transmission
  gSend->sendRaw(us, (uint16_t)count, (uint16_t)(freqHz / 1000));
  if (wasActive) beginReceiver();
  return true;
}

bool protocolSendable(const char* p) {
  return !strcmp(p, "NEC") || !strcmp(p, "NECext") || !strcmp(p, "Samsung32") || !strcmp(p, "SIRC") ||
         !strcmp(p, "SIRC15") || !strcmp(p, "SIRC20");
}

bool sendProtocol(const char* p, uint32_t address, uint32_t command) {
  if (!protocolSendable(p)) return false;
  ensureSender();
  const bool wasActive = gActive;
  if (wasActive) endReceiver();
  bool ok = true;
  if (!strcmp(p, "NEC")) {
    const uint8_t a = (uint8_t)address, c = (uint8_t)command;
    const uint32_t d = ((uint32_t)rev8(a) << 24) | ((uint32_t)rev8((uint8_t)~a) << 16) | ((uint32_t)rev8(c) << 8) | rev8((uint8_t)~c);
    gSend->send(NEC, d, 32);
  } else if (!strcmp(p, "NECext")) {
    const uint32_t d = ((uint32_t)rev8((uint8_t)address) << 24) | ((uint32_t)rev8((uint8_t)(address >> 8)) << 16) |
                       ((uint32_t)rev8((uint8_t)command) << 8) | rev8((uint8_t)(command >> 8));
    gSend->send(NEC, d, 32);
  } else if (!strcmp(p, "Samsung32")) {
    const uint8_t a = (uint8_t)address, c = (uint8_t)command;
    const uint32_t d = ((uint32_t)rev8(a) << 24) | ((uint32_t)rev8(a) << 16) | ((uint32_t)rev8(c) << 8) | rev8((uint8_t)~c);
    gSend->send(SAMSUNG, d, 32);
  } else {   // SIRC family: 12 / 15 / 20 bits
    const uint16_t nbits = !strcmp(p, "SIRC") ? 12 : (!strcmp(p, "SIRC15") ? 15 : 20);
    // Sony sends the 7 command bits, then the address bits, each LSB first; sendSony() sends the
    // data word MSB first, so the stream is stored mirrored.
    uint32_t d = 0;
    for (uint16_t k = 0; k < nbits; k++) {
      const uint32_t bit = k < 7 ? (command >> k) & 1u : (address >> (k - 7)) & 1u;
      d |= bit << (nbits - 1 - k);
    }
    gSend->send(SONY, d, nbits, 2);
  }
  if (wasActive) beginReceiver();
  return ok;
}

bool sendFrame(const Frame& f) {
  ensureSender();
  if (f.proto == NEC || f.proto == SAMSUNG || f.proto == SONY) {
    const bool wasActive = gActive;
    if (wasActive) endReceiver();
    gSend->send((decode_type_t)f.proto, f.value, f.bits, f.proto == SONY ? 2 : 0);
    if (wasActive) beginReceiver();
    return true;
  }
  return f.rawCount >= 6 && sendRaw(f.raw, f.rawCount, 38000);
}

size_t toFlipper(const Frame& f, const char* name, char* out, size_t cap) {
  int n = 0;
  if (f.proto == NEC && f.bits == 32) {
    const uint8_t aLo = rev8((uint8_t)(f.value >> 24)), aHi = rev8((uint8_t)(f.value >> 16));
    const uint8_t cLo = rev8((uint8_t)(f.value >> 8)), cHi = rev8((uint8_t)f.value);
    if ((uint8_t)~aLo == aHi && (uint8_t)~cLo == cHi) {
      n = snprintf(out, cap, "name: %s\ntype: parsed\nprotocol: NEC\naddress: %02X 00 00 00\ncommand: %02X 00 00 00\n#\n", name, aLo, cLo);
    } else {
      n = snprintf(out, cap, "name: %s\ntype: parsed\nprotocol: NECext\naddress: %02X %02X 00 00\ncommand: %02X %02X 00 00\n#\n", name, aLo, aHi, cLo, cHi);
    }
  } else if (f.proto == SAMSUNG && f.bits == 32) {
    const uint8_t a = rev8((uint8_t)(f.value >> 24)), c = rev8((uint8_t)(f.value >> 8));
    n = snprintf(out, cap, "name: %s\ntype: parsed\nprotocol: Samsung32\naddress: %02X 00 00 00\ncommand: %02X 00 00 00\n#\n", name, a, c);
  } else if (f.proto == SONY && (f.bits == 12 || f.bits == 15 || f.bits == 20)) {
    n = snprintf(out, cap, "name: %s\ntype: parsed\nprotocol: %s\naddress: %02lX 00 00 00\ncommand: %02lX 00 00 00\n#\n", name,
                 f.bits == 12 ? "SIRC" : (f.bits == 15 ? "SIRC15" : "SIRC20"), (unsigned long)f.address, (unsigned long)f.command);
  } else {
    n = snprintf(out, cap, "name: %s\ntype: raw\nfrequency: 38000\nduty_cycle: 0.330000\ndata:", name);
    for (uint16_t i = 0; i < f.rawCount && n > 0 && (size_t)n + 8 < cap; i++) n += snprintf(out + n, cap - (size_t)n, " %u", (unsigned)f.raw[i]);
    if (n > 0 && (size_t)n + 4 < cap) n += snprintf(out + n, cap - (size_t)n, "\n#\n");
  }
  return n > 0 ? (size_t)n : 0;
}

}  // namespace Ir
