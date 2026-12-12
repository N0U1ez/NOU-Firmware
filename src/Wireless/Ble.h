// Passive BLE scanner (NimBLE, observer role only): listens for advertisements, never connects.
#pragma once
#include <stdint.h>

namespace Ble {

struct Dev {
  char addr[18];
  char name[20];
  int8_t rssi;
  int32_t company;     // Bluetooth SIG company id from the manufacturer data, -1 if none
  uint32_t lastSeen;   // millis()
  uint16_t seen;       // advertisements received
};

bool start();                       // init the stack and start scanning
void stop();                        // stop scanning and release the stack (frees RAM)
bool running();
void clear();
// Copies the table (strongest first when sortBySignal) into out; returns how many.
int snapshot(Dev* out, int maxCount, bool sortBySignal);
const char* companyName(int32_t id);   // nullptr when unknown

}  // namespace Ble
