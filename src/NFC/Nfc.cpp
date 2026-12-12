#include "NFC/Nfc.h"

#include <Adafruit_PN532.h>
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "Core/Board.h"
#include "Core/Buses.h"
#include "Core/Log.h"
#include "Core/Util.h"

namespace Nfc {
namespace {

Adafruit_PN532* gNfc = nullptr;
bool gPresent = false;
uint32_t gFirmware = 0;

void parseNdef(const uint8_t* data, size_t len, TagInfo& t) {
  // find the NDEF message TLV (0x03)
  size_t i = 0;
  while (i + 1 < len) {
    const uint8_t tlv = data[i];
    if (tlv == 0x00) { i++; continue; }
    if (tlv == 0xFE) return;
    size_t l = data[i + 1];
    size_t hdr = 2;
    if (l == 0xFF && i + 3 < len) { l = ((size_t)data[i + 2] << 8) | data[i + 3]; hdr = 4; }
    if (tlv != 0x03) { i += hdr + l; continue; }
    const uint8_t* m = data + i + hdr;
    if (i + hdr + l > len || l < 4) return;
    const uint8_t flags = m[0];
    const uint8_t typeLen = m[1];
    const bool shortRec = (flags & 0x10) != 0;
    size_t off = 2;
    size_t payLen = 0;
    if (shortRec) { payLen = m[off++]; }
    else if (l >= off + 4) { payLen = ((size_t)m[off] << 24) | ((size_t)m[off + 1] << 16) | ((size_t)m[off + 2] << 8) | m[off + 3]; off += 4; }
    if (flags & 0x08) off++;                                   // ID length byte present
    if (off + typeLen + payLen > l) return;
    const uint8_t* type = m + off;
    const uint8_t* pay = m + off + typeLen;
    if ((flags & 0x07) == 0x01 && typeLen == 1 && type[0] == 'T' && payLen >= 1) {
      const size_t lang = pay[0] & 0x3F;
      const size_t n = payLen > 1 + lang ? payLen - 1 - lang : 0;
      char txt[80];
      const size_t c = n < sizeof(txt) - 1 ? n : sizeof(txt) - 1;
      memcpy(txt, pay + 1 + lang, c);
      txt[c] = '\0';
      for (char* p = txt; *p; p++) if ((uint8_t)*p < 32 || (uint8_t)*p > 126) *p = '?';
      snprintf(t.ndef, sizeof(t.ndef), "Text: %s", txt);
    } else if ((flags & 0x07) == 0x01 && typeLen == 1 && type[0] == 'U' && payLen >= 1) {
      static const char* const kPrefix[] = {"", "http://www.", "https://www.", "http://", "https://", "tel:", "mailto:"};
      const char* pre = pay[0] < 7 ? kPrefix[pay[0]] : "";
      char url[80];
      const size_t n = payLen - 1 < sizeof(url) - 1 ? payLen - 1 : sizeof(url) - 1;
      memcpy(url, pay + 1, n);
      url[n] = '\0';
      for (char* p = url; *p; p++) if ((uint8_t)*p < 32 || (uint8_t)*p > 126) *p = '?';
      snprintf(t.ndef, sizeof(t.ndef), "URL: %s%s", pre, url);
    } else {
      snprintf(t.ndef, sizeof(t.ndef), "NDEF record (%u bytes)", (unsigned)payLen);
    }
    return;
  }
}

}  // namespace

bool begin() {
  if (gPresent) return true;
  Buses::beginI2c();
  if (!gNfc) gNfc = new Adafruit_PN532(Board::kPn532Irq, Board::kPn532Reset, &Wire);
  gNfc->begin();
  gFirmware = gNfc->getFirmwareVersion();
  gPresent = gFirmware != 0;
  if (gPresent) gNfc->SAMConfig();
  LOGI("nfc", "PN532 %s (fw 0x%08lX)", gPresent ? "found" : "not found", (unsigned long)gFirmware);
  return gPresent;
}

void end() {
  gPresent = false;   // the next begin() re-initialises the chip
}

bool present() { return gPresent; }
uint32_t firmware() { return gFirmware; }

void uidText(const TagInfo& t, char* out, size_t cap) {
  size_t n = 0;
  for (int i = 0; i < t.uidLen && n + 4 < cap; i++) n += (size_t)snprintf(out + n, cap - n, i ? " %02X" : "%02X", t.uid[i]);
  if (n == 0 && cap) out[0] = '\0';
}

bool poll(TagInfo& t, uint16_t timeoutMs) {
  if (!gPresent && !begin()) return false;
  memset(&t, 0, sizeof(t));
  uint8_t len = 0;
  if (!gNfc->readPassiveTargetID(PN532_MIFARE_ISO14443A, t.uid, &len, timeoutMs)) return false;
  t.uidLen = len;
  if (len == 4) {
    copyStr(t.type, sizeof(t.type), "MIFARE Classic family");
    return true;
  }
  if (len != 7) {
    copyStr(t.type, sizeof(t.type), "ISO 14443A tag");
    return true;
  }
  // 7-byte UID: Ultralight / NTAG. The capability container (page 3) tells the size.
  copyStr(t.type, sizeof(t.type), "MIFARE Ultralight / NTAG");
  t.type2 = true;
  uint8_t cc[4];
  if (gNfc->mifareultralight_ReadPage(3, cc)) {
    t.ndefFormatted = cc[0] == 0xE1;
    t.userBytes = (uint16_t)cc[2] * 8;
    if (cc[0] == 0xE1) {
      if (cc[2] == 0x12) copyStr(t.type, sizeof(t.type), "NTAG213");
      else if (cc[2] == 0x3E) copyStr(t.type, sizeof(t.type), "NTAG215");
      else if (cc[2] == 0x6D) copyStr(t.type, sizeof(t.type), "NTAG216");
      else if (cc[2] == 0x06) copyStr(t.type, sizeof(t.type), "MIFARE Ultralight");
    }
    if (t.ndefFormatted) {
      uint8_t data[64];
      size_t got = 0;
      for (uint8_t pg = 4; pg < 20 && got + 4 <= sizeof(data); pg++) {
        if (!gNfc->mifareultralight_ReadPage(pg, data + got)) break;
        got += 4;
      }
      parseNdef(data, got, t);
    }
  }
  return true;
}

int dumpType2(uint8_t (*pages)[4], int maxPages) {
  if (!gPresent) return 0;
  int n = 0;
  for (int pg = 0; pg < maxPages; pg++) {
    if (!gNfc->mifareultralight_ReadPage((uint8_t)pg, pages[pg])) break;   // end of memory or tag lost
    n++;
  }
  return n;
}

void dumpClassic(const TagInfo& tag, ClassicDump& out) {
  memset(&out, 0, sizeof(out));
  if (!gPresent) return;
  uint8_t key[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};   // factory default key A only
  for (int sector = 0; sector < 16; sector++) {
    const uint8_t first = (uint8_t)(sector * 4);
    if (!gNfc->mifareclassic_AuthenticateBlock((uint8_t*)tag.uid, tag.uidLen, first, 0, key)) continue;
    bool any = false;
    for (int b = 0; b < 4; b++) {
      if (gNfc->mifareclassic_ReadDataBlock((uint8_t)(first + b), out.block[first + b])) {
        out.read[first + b] = true;
        any = true;
      }
    }
    if (any) out.sectorsOk++;
  }
}

}  // namespace Nfc
