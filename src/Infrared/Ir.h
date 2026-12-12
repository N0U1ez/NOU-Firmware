// IR receiver (GPIO1) and sender (GPIO2, the IR LED). Receiving decodes common protocols and
// keeps a short history. Sending only happens on an explicit user action for a code the user
// captured or a remote file the user opened: it never repeats or sweeps codes on its own.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Ir {

struct Frame {
  int16_t proto;          // IRremoteESP8266 decode_type_t (-1 = unknown)
  char protoName[12];
  uint64_t value;
  uint16_t bits;
  uint32_t address;
  uint32_t command;
  uint16_t rawCount;
  uint16_t raw[128];      // microsecond durations (mark, space, mark, ...)
  uint32_t at;            // millis() when received
};

bool beginReceiver();
void endReceiver();
bool receiverActive();
bool poll();                          // true when a new frame was decoded and stored
int historyCount();
const Frame& history(int i);          // 0 = newest
void clearHistory();

bool sendFrame(const Frame& f);       // re-send a captured frame
bool sendProtocol(const char* flipperName, uint32_t address, uint32_t command);   // NEC, NECext, Samsung32, SIRC*
bool sendRaw(const uint16_t* us, int count, uint32_t freqHz);
bool protocolSendable(const char* flipperName);

// Text block for a Flipper-compatible .ir file (parsed when the protocol is known, else raw).
size_t toFlipper(const Frame& f, const char* name, char* out, size_t cap);

}  // namespace Ir
