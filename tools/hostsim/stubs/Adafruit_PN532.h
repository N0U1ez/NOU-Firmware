// Simulated PN532: hostsim::nfcTag = 0 none, 1 NTAG215 (7-byte UID), 2 MIFARE Classic (4-byte UID).
#pragma once
#include <stdint.h>
#include <string.h>
#include "Arduino.h"
#include "Wire.h"
#define PN532_MIFARE_ISO14443A 0x00
namespace hostsim { inline int nfcTag = 0; inline bool pn532Present = true; }
class Adafruit_PN532 {
 public:
  Adafruit_PN532(uint8_t, uint8_t, TwoWire* = nullptr) {}
  bool begin() { return true; }
  uint32_t getFirmwareVersion() { return hostsim::pn532Present ? 0x32010607u : 0u; }
  bool SAMConfig() { return true; }
  bool readPassiveTargetID(uint8_t, uint8_t* uid, uint8_t* len, uint16_t = 0) {
    if (!hostsim::nfcTag) return false;
    if (hostsim::nfcTag == 1) { const uint8_t u[7] = {0x04, 0xA2, 0x3B, 0x12, 0x7C, 0x55, 0x80}; memcpy(uid, u, 7); *len = 7; }
    else { const uint8_t u[4] = {0xDE, 0xAD, 0xBE, 0xEF}; memcpy(uid, u, 4); *len = 4; }
    return true;
  }
  uint8_t mifareclassic_AuthenticateBlock(uint8_t*, uint8_t, uint32_t block, uint8_t, uint8_t*) { return block / 4 < 5 ? 1 : 0; }
  uint8_t mifareclassic_ReadDataBlock(uint8_t block, uint8_t* d) { for (int i = 0; i < 16; i++) d[i] = (uint8_t)(block * 16 + i); return 1; }
  uint8_t mifareultralight_ReadPage(uint8_t page, uint8_t* buf) {
    static const uint8_t ndef[] = {0x03, 0x10, 0xD1, 0x01, 0x0C, 0x54, 0x02, 'e', 'n', 'H', 'e', 'l', 'l', 'o', ' ', 'N', 'O', 'U', 0xFE};
    memset(buf, 0, 4);
    if (page == 3) { buf[0] = 0xE1; buf[1] = 0x10; buf[2] = 0x3E; buf[3] = 0; }
    else if (page >= 4 && (page - 4) * 4 < (int)sizeof(ndef)) { for (int i = 0; i < 4; i++) { const int k = (page - 4) * 4 + i; buf[i] = k < (int)sizeof(ndef) ? ndef[k] : 0; } }
    else if (page < 3) { buf[0] = (uint8_t)(0x04 + page); }
    return page < 135 ? 1 : 0;
  }
};
