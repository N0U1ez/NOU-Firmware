// All persistent settings live in one NVS blob (namespace "nou", key "cfg") so a save is a
// single atomic write. Older firmware stored single keys; those are migrated on first start.
#pragma once
#include <Preferences.h>
#include <stdint.h>

struct SettingsData {
  uint8_t version = 2;
  // look
  uint8_t theme = 0;        // built-in theme index
  uint8_t accent = 0;       // 0 = theme default
  uint8_t brightness = 70;  // 5..100 %
  uint8_t animations = 1;
  uint8_t menuStyle = 0;    // 0 carousel, 1 list
  uint8_t fontSize = 0;     // 0 normal, 1 large
  uint8_t flip = 0;         // rotate display 180 degrees
  // LEDs (8 x WS2812)
  uint8_t ledMode = 0;      // 0 off, 1 solid, 2 breathe, 3 rainbow, 4 chase
  uint8_t ledFollow = 1;    // use the theme accent as colour
  uint8_t ledR = 0, ledG = 140, ledB = 255;
  uint8_t ledBright = 40;   // 5..100 %
  uint8_t ledKeyFlash = 0;  // flash on every key press
  // sound
  uint8_t soundOn = 0;
  uint8_t soundClick = 0;   // beep on every key press
  uint8_t soundVolume = 2;  // 1..3
  // power / start-up
  uint8_t bootDelay = 1;    // index into SettingsTables::kBootSettleMs
  uint8_t screenTimeout = 3;// index into kScreenTimeoutSec (0 = never)
  uint8_t autoOff = 0;      // index into kAutoOffMin (0 = never)
  // network / time
  uint8_t wifiAuto = 1;     // join a saved network at start-up
  uint8_t webAuto = 0;      // start the Web UI when Wi-Fi connects
  uint8_t ntp = 1;
  uint8_t tz = 0;           // index into the time-zone table
  uint8_t storagePref = 0;  // 0 auto, 1 SD, 2 flash
  char customTheme[24] = "";  // active custom theme (empty = built-in)
  char hostname[16] = "nou";
};

namespace SettingsTables {
constexpr uint8_t kScreenTimeoutCount = 6;
constexpr uint16_t kScreenTimeoutSec[kScreenTimeoutCount] = {0, 15, 30, 60, 120, 300};
extern const char* const kScreenTimeoutName[kScreenTimeoutCount];
constexpr uint8_t kAutoOffCount = 6;
constexpr uint16_t kAutoOffMin[kAutoOffCount] = {0, 5, 10, 15, 30, 60};
extern const char* const kAutoOffName[kAutoOffCount];
constexpr uint8_t kBootCount = 4;
constexpr uint16_t kBootSettleMs[kBootCount] = {100, 400, 1000, 2000};
extern const char* const kBootName[kBootCount];
constexpr uint8_t kLedModeCount = 5;
extern const char* const kLedModeName[kLedModeCount];
}  // namespace SettingsTables

class Settings {
 public:
  enum class Flush : uint8_t { Idle, Saved, Failed };
  bool begin();
  const SettingsData& get() const { return data_; }
  SettingsData& edit();                 // live data; schedules a save
  Flush tick(uint32_t nowMs);           // saves ~1.5 s after the last edit
  bool saveNow();
  bool storageOk() const { return storageOk_; }
  uint16_t bootSettleMs() const;        // start-up pause chosen in Settings
  void resetToDefaults();               // wipes the blob, keeps nothing
 private:
  void sanitize();
  Preferences prefs_;
  SettingsData data_;
  bool dirty_ = false;
  bool storageOk_ = false;
  uint32_t lastEdit_ = 0;
};
