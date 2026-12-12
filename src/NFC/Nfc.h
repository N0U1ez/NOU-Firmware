// PN532 NFC reader (13.56 MHz, ISO 14443A), READ ONLY: identify tags, read NDEF text/URLs, dump
// memory. MIFARE Classic sectors are read with the factory default key only; there is no key
// guessing, no writing and no emulation. 125 kHz RFID tags are not supported by this hardware.
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace Nfc {

struct TagInfo {
  uint8_t uid[10];
  uint8_t uidLen;
  char type[32];          // e.g. "NTAG215", "MIFARE Classic family"
  uint16_t userBytes;     // user memory (NTAG / Ultralight), 0 if unknown
  bool type2;             // NTAG / Ultralight style (page based)
  bool ndefFormatted;
  char ndef[96];          // first NDEF text / URL record, "" if none
};

struct ClassicDump {
  uint8_t block[64][16];
  bool read[64];
  int sectorsOk;
};

bool begin();                       // I2C + PN532 start-up; true when the chip answered
void end();                         // put the chip to sleep
bool present();
uint32_t firmware();                // IC<<24 | version<<16 | revision<<8 | support
bool poll(TagInfo& out, uint16_t timeoutMs);        // identify a tag in the field
int dumpType2(uint8_t (*pages)[4], int maxPages);   // pages actually read (tag must still be present)
void dumpClassic(const TagInfo& tag, ClassicDump& out);   // default key only
void uidText(const TagInfo& tag, char* out, size_t cap);  // "04 A2 3B ..."

}  // namespace Nfc
