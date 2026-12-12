#include "Settings/Settings.h"

#include <Arduino.h>
#include <string.h>

#include "Core/Log.h"
#include "Core/Util.h"
#include "UI/Theme.h"

namespace SettingsTables {
const char* const kScreenTimeoutName[kScreenTimeoutCount] = {"Never", "15 s", "30 s", "1 min", "2 min", "5 min"};
const char* const kAutoOffName[kAutoOffCount] = {"Never", "5 min", "10 min", "15 min", "30 min", "1 hour"};
const char* const kBootName[kBootCount] = {"Fast", "Normal", "Slow", "Slowest"};
const char* const kLedModeName[kLedModeCount] = {"Off", "Solid", "Breathe", "Rainbow", "Chase"};
}  // namespace SettingsTables

namespace {
constexpr const char* kNamespace = "nou";
constexpr const char* kBlobKey = "cfg";
constexpr uint32_t kSaveDelayMs = 1500;
constexpr uint8_t kVersion = 2;
}  // namespace

bool Settings::begin() {
  storageOk_ = prefs_.begin(kNamespace, false);
  if (!storageOk_) {
    LOGE("settings", "NVS open failed: settings will not persist");
    sanitize();
    return false;
  }
  SettingsData tmp;
  const size_t n = prefs_.getBytesLength(kBlobKey);
  if (n == sizeof(SettingsData) && prefs_.getBytes(kBlobKey, &tmp, sizeof(tmp)) == sizeof(tmp) && tmp.version == kVersion) {
    data_ = tmp;
  } else {  // first start of this firmware, or a layout change: migrate what we can
    data_.theme = prefs_.getUChar("theme", data_.theme);
    data_.accent = prefs_.getUChar("accent", data_.accent);
    data_.brightness = prefs_.getUChar("bright", data_.brightness);
    data_.animations = prefs_.getUChar("anim", data_.animations);
    data_.menuStyle = prefs_.getUChar("menu", data_.menuStyle);
    data_.fontSize = prefs_.getUChar("font", data_.fontSize);
    data_.flip = prefs_.getUChar("flip", data_.flip);
  }
  sanitize();
  dirty_ = false;
  return true;
}

void Settings::sanitize() {
  data_.version = kVersion;
  if (data_.theme >= Theme::kThemeCount) data_.theme = 0;
  if (data_.accent >= Theme::kAccentCount) data_.accent = 0;
  data_.brightness = (uint8_t)clampi(data_.brightness, 5, 100);
  data_.animations = data_.animations ? 1 : 0;
  data_.menuStyle = data_.menuStyle ? 1 : 0;
  data_.fontSize = data_.fontSize ? 1 : 0;
  data_.flip = data_.flip ? 1 : 0;
  if (data_.ledMode >= SettingsTables::kLedModeCount) data_.ledMode = 0;
  data_.ledFollow = data_.ledFollow ? 1 : 0;
  data_.ledBright = (uint8_t)clampi(data_.ledBright, 5, 100);
  data_.ledKeyFlash = data_.ledKeyFlash ? 1 : 0;
  data_.soundOn = data_.soundOn ? 1 : 0;
  data_.soundClick = data_.soundClick ? 1 : 0;
  data_.soundVolume = (uint8_t)clampi(data_.soundVolume, 1, 3);
  if (data_.bootDelay >= SettingsTables::kBootCount) data_.bootDelay = 1;
  if (data_.screenTimeout >= SettingsTables::kScreenTimeoutCount) data_.screenTimeout = 3;
  if (data_.autoOff >= SettingsTables::kAutoOffCount) data_.autoOff = 0;
  data_.wifiAuto = data_.wifiAuto ? 1 : 0;
  data_.webAuto = data_.webAuto ? 1 : 0;
  data_.ntp = data_.ntp ? 1 : 0;
  if (data_.storagePref > 2) data_.storagePref = 0;
  data_.customTheme[sizeof(data_.customTheme) - 1] = '\0';
  data_.hostname[sizeof(data_.hostname) - 1] = '\0';
  if (!data_.hostname[0]) copyStr(data_.hostname, sizeof(data_.hostname), "nou");
}

uint16_t Settings::bootSettleMs() const {
  return SettingsTables::kBootSettleMs[data_.bootDelay < SettingsTables::kBootCount ? data_.bootDelay : 1];
}

SettingsData& Settings::edit() {
  dirty_ = true;
  lastEdit_ = millis();
  return data_;
}

bool Settings::saveNow() {
  dirty_ = false;  // never retry in a tight loop; the next edit schedules a new attempt
  sanitize();
  if (!storageOk_) return false;
  return prefs_.putBytes(kBlobKey, &data_, sizeof(data_)) == sizeof(data_);
}

Settings::Flush Settings::tick(uint32_t nowMs) {
  if (!dirty_ || (nowMs - lastEdit_) < kSaveDelayMs) return Flush::Idle;
  return saveNow() ? Flush::Saved : Flush::Failed;
}

void Settings::resetToDefaults() {
  const bool keep = storageOk_;
  if (keep) prefs_.clear();
  data_ = SettingsData();
  sanitize();
  dirty_ = false;
  if (keep) saveNow();
}
