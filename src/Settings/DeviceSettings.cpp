// LED, sound, power & start-up, device information and the Power menu.
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "Config.h"
#include "Core/Boot.h"
#include "Core/Power.h"
#include "Core/PowerMgr.h"
#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Core/Version.h"
#include "Display/Display.h"
#include "Led/Led.h"
#include "Settings/Apply.h"
#include "Settings/Settings.h"
#include "Settings/SettingsScreens.h"
#include "Sound/Sound.h"
#include "Storage/Storage.h"
#include "UI/ListScreen.h"
#include "UI/Pickers.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"
#include "Wireless/Wifi.h"

using Widgets::ToastKind;

namespace {

// ---------------------------------------------- LEDs ----------------------------------------------

class LedSettings : public ListScreen {
 public:
  LedSettings() : ListScreen("LEDs") {}

 protected:
  void rebuild(AppContext& ctx) override {
    const SettingsData& s = ctx.settings.get();
    char b[8];
    clear();
    add("Mode", SettingsTables::kLedModeName[s.ledMode], 0);
    add("Colour source", s.ledFollow ? "Theme accent" : "Custom", 1);
    uint8_t flags = kLiSwatch;
    if (s.ledFollow) flags |= kLiDisabled;
    add("Custom colour", "", 2, flags, Theme::rgb(s.ledR, s.ledG, s.ledB));
    snprintf(b, sizeof(b), "%u%%", (unsigned)s.ledBright);
    add("Brightness", b, 3);
    add("Flash on key press", s.ledKeyFlash ? "On" : "Off", 4);
  }
  void onItem(AppContext& ctx, int i) override {
    SettingsData& s = ctx.settings.edit();
    switch (at(i).tag) {
      case 0: s.ledMode = (uint8_t)((s.ledMode + 1) % SettingsTables::kLedModeCount); break;
      case 1: s.ledFollow = !s.ledFollow; break;
      case 2:
        ctx.nav->push(std::unique_ptr<Screen>(new ColorPickerScreen(
            "LED colour", Theme::rgb(s.ledR, s.ledG, s.ledB),
            [](AppContext& c, uint16_t col) {
              SettingsData& d = c.settings.edit();
              d.ledR = (uint8_t)(((col >> 11) & 31) * 255 / 31);
              d.ledG = (uint8_t)(((col >> 5) & 63) * 255 / 63);
              d.ledB = (uint8_t)((col & 31) * 255 / 31);
              SettingsApply::led(c);
            },
            [](AppContext&, bool, uint16_t) {})));
        return;
      case 3:
        ctx.nav->push(std::unique_ptr<Screen>(new NumberInputScreen("LED brightness", 5, 100, s.ledBright, "percent", [](AppContext& c, bool ok, int v) {
          if (!ok) return;
          c.settings.edit().ledBright = (uint8_t)v;
          SettingsApply::led(c);
        })));
        return;
      case 4: s.ledKeyFlash = !s.ledKeyFlash; break;
    }
    SettingsApply::led(ctx);
    rebuildKeepSelection(ctx);
  }
  const char* hint() const override { return "Brightness is capped to protect the battery"; }
};

// ---------------------------------------------- sound ---------------------------------------------

class SoundSettings : public ListScreen {
 public:
  SoundSettings() : ListScreen("Sound") {}

 protected:
  void rebuild(AppContext& ctx) override {
    const SettingsData& s = ctx.settings.get();
    static const char* const kVol[3] = {"Low", "Medium", "High"};
    clear();
    add("Sound", s.soundOn ? "On" : "Off", 0);
    add("Key click", s.soundClick ? "On" : "Off", 1, s.soundOn ? 0 : kLiDisabled);
    add("Volume", kVol[clampi(s.soundVolume, 1, 3) - 1], 2, s.soundOn ? 0 : kLiDisabled);
    add("Test beep", "", 3, s.soundOn ? 0 : kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    SettingsData& s = ctx.settings.edit();
    switch (at(i).tag) {
      case 0: s.soundOn = !s.soundOn; break;
      case 1: s.soundClick = !s.soundClick; break;
      case 2: s.soundVolume = (uint8_t)(s.soundVolume % 3 + 1); break;
      case 3: break;
    }
    SettingsApply::sound(ctx);
    if (at(i).tag == 3 || at(i).tag == 2) Sound::beep(1200, 120);
    rebuildKeepSelection(ctx);
  }
  const char* hint() const override { return "Display flickers with sound on? Turn it off."; }
};

// ------------------------------------------ power & start-up ------------------------------------------

class PowerSettings : public ListScreen {
 public:
  PowerSettings() : ListScreen("Power & Startup") {}

 protected:
  void rebuild(AppContext& ctx) override {
    const SettingsData& s = ctx.settings.get();
    static const char* const kPref[3] = {"Automatic", "SD card", "Flash"};
    clear();
    add("Screen off after", SettingsTables::kScreenTimeoutName[s.screenTimeout], 0);
    add("Power off after", SettingsTables::kAutoOffName[s.autoOff], 1);
    add("Start-up delay", SettingsTables::kBootName[s.bootDelay], 2);
    add("Save files to", kPref[s.storagePref % 3], 3);
    add("Reset all settings", "", 4, kLiDim);
    add("Forget Wi-Fi networks", "", 5, kLiDim);
  }
  void onItem(AppContext& ctx, int i) override {
    SettingsData& s = ctx.settings.edit();
    switch (at(i).tag) {
      case 0: s.screenTimeout = (uint8_t)((s.screenTimeout + 1) % SettingsTables::kScreenTimeoutCount); break;
      case 1: s.autoOff = (uint8_t)((s.autoOff + 1) % SettingsTables::kAutoOffCount); break;
      case 2: s.bootDelay = (uint8_t)((s.bootDelay + 1) % SettingsTables::kBootCount); break;
      case 3: s.storagePref = (uint8_t)((s.storagePref + 1) % 3); SettingsApply::storage(ctx); break;
      case 4:
        ctx.nav->push(std::unique_ptr<Screen>(new ConfirmDialog("Reset settings", "All settings return to their defaults.", "Reset", [](AppContext& c, bool ok) {
          if (!ok) return;
          c.settings.resetToDefaults();
          SettingsApply::all(c);
          c.nav->toast("Settings reset", ToastKind::Ok);
        })));
        return;
      case 5:
        ctx.nav->push(std::unique_ptr<Screen>(new ConfirmDialog("Forget networks", "Saved Wi-Fi passwords are deleted.", "Forget", [](AppContext& c, bool ok) {
          if (!ok) return;
          Wifi::forgetAll();
          c.nav->toast("Networks forgotten", ToastKind::Ok);
        })));
        return;
    }
    rebuildKeepSelection(ctx);
  }
  const char* hint() const override { return "Start-up delay: longer = gentler on weak batteries"; }
};

// ------------------------------------------ device information -------------------------------------------

void deviceInfoProvider(AppContext& ctx, InfoRows& r) {
  const uint32_t up = millis() / 1000;
  r.add("Firmware", "%s %s", NOU_FW_NAME, NOU_VERSION_STR);
  r.add("Board", "%s", NOU_BOARD_SHORT);
  r.add("Chip", "%s r%u, %u MHz", ESP.getChipModel(), (unsigned)ESP.getChipRevision(), (unsigned)ESP.getCpuFreqMHz());
  r.add("Flash", "%u MB", (unsigned)(ESP.getFlashChipSize() / (1024 * 1024)));
  r.add("Free heap", "%u KB (min %u)", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getMinFreeHeap() / 1024));
  r.add("PSRAM free", "%u KB", (unsigned)(ESP.getFreePsram() / 1024));
  r.add("Uptime", "%lu:%02lu:%02lu", (unsigned long)(up / 3600), (unsigned long)((up / 60) % 60), (unsigned long)(up % 60));
  r.add("Last reset", "%s", Boot::resetReasonText());
  if (ctx.power.gaugePresent()) r.add("Battery", "%d%%  %d mV", ctx.power.percent(), ctx.power.millivolts());
  else r.add("Battery", "gauge not answering");
  r.add("Display buffer", "%s", ctx.display.buffered() ? (ctx.display.bufferInPsram() ? "PSRAM" : "internal RAM") : "none");
  for (int vi = 0; vi < Storage::kVolCount; vi++) {
    const Storage::Vol v = (Storage::Vol)vi;
    if (!Storage::mounted(v)) {
      r.add(Storage::volName(v), "not available");
      continue;
    }
    char used[16], total[16];
    fmtBytes(used, sizeof(used), Storage::usedBytes(v));
    fmtBytes(total, sizeof(total), Storage::totalBytes(v));
    r.add(Storage::volName(v), "%s / %s", used, total);
  }
  if (Boot::safeMode()) r.add("Mode", "SAFE MODE");
}

// -------------------------------------------- power menu ----------------------------------------------

class PowerMenu : public ListScreen {
 public:
  PowerMenu() : ListScreen("Power") {}

 protected:
  void rebuild(AppContext&) override {
    clear();
    add("Shut down", "", 0);
    add("Restart", "", 1);
    add("Screen off", "any key wakes", 2);
  }
  void onItem(AppContext& ctx, int i) override {
    switch (at(i).tag) {
      case 0: ctx.nav->push(makeShutdownDialog(ctx)); break;
      case 1: ctx.nav->push(makeRestartDialog(ctx)); break;
      case 2:
        ctx.nav->pop();
        PowerMgr::blankNow();
        break;
    }
  }
  const char* hint() const override { return "Hold the side key 1.5 s to open this menu"; }
};

}  // namespace

std::unique_ptr<Screen> makeLedSettings(AppContext&) { return std::unique_ptr<Screen>(new LedSettings()); }
std::unique_ptr<Screen> makeSoundSettings(AppContext&) { return std::unique_ptr<Screen>(new SoundSettings()); }
std::unique_ptr<Screen> makePowerSettings(AppContext&) { return std::unique_ptr<Screen>(new PowerSettings()); }
std::unique_ptr<Screen> makeDeviceInfo(AppContext&) { return std::unique_ptr<Screen>(new InfoScreen("Device Information", deviceInfoProvider, 2000)); }
std::unique_ptr<Screen> makePowerMenu(AppContext&) { return std::unique_ptr<Screen>(new PowerMenu()); }

std::unique_ptr<Screen> makeShutdownDialog(AppContext&) {
  return std::unique_ptr<Screen>(new ConfirmDialog("Shut down", "NOU powers off. Press the side key to wake it.", "Shut down", [](AppContext&, bool ok) {
    if (ok) PowerMgr::shutdown();
  }));
}

std::unique_ptr<Screen> makeRestartDialog(AppContext&) {
  return std::unique_ptr<Screen>(new ConfirmDialog("Restart", "The device reboots and shows the start-up screen.", "Restart", [](AppContext&, bool ok) {
    if (ok) PowerMgr::restart();
  }));
}
