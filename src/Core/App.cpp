#include "Core/App.h"

#include <Arduino.h>
#include <time.h>

#include "Config.h"
#include "Core/AppContext.h"
#include "Core/Board.h"
#include "Core/Boot.h"
#include "Core/Log.h"
#include "Core/Power.h"
#include "Core/PowerMgr.h"
#include "Core/ScreenManager.h"
#include "Core/Version.h"
#include "Core/Watchdog.h"
#include "Display/Display.h"
#include "Led/Led.h"
#include "Menus/MenuScreen.h"
#include "Menus/MenuTree.h"
#include "NFC/Nfc.h"
#include "Settings/Apply.h"
#include "Settings/Settings.h"
#include "Settings/SettingsScreens.h"
#include "Sound/Sound.h"
#include "Storage/Storage.h"
#include "SubGHz/Cc1101.h"
#include "Time/TimeService.h"
#include "UI/Splash.h"
#include "UI/StatusInfo.h"
#include "UI/Theme.h"
#include "WebUI/Web.h"
#include "Wireless/Ble.h"
#include "Wireless/Wifi.h"

namespace {

constexpr uint32_t kFrameIntervalMs = 28;      // ~35 fps cap while animating
constexpr uint32_t kStatusIntervalMs = 1000;
constexpr uint32_t kWifiStartDelayMs = 3500;   // radios start after the UI is up (avoids a boot-time current spike)
constexpr int kMaxEventsPerLoop = 16;

Display gDisplay;
Input gInput;
Settings gSettings;
Power gPower;
StatusInfo gStatus;
AppContext gCtx(gDisplay, gInput, gSettings, gPower, gStatus);
ScreenManager gNav(gCtx);

uint32_t gLastFrame = 0;
uint32_t gLastStatus = 0;
Key gInjected = Key::None;
bool gWebAutoTried = false;

// Mirrors power, network and clock state into the status bar. Returns true when something changed.
bool updateStatus() {
  bool changed = false;
  if (gStatus.batteryPercent != gPower.percent()) {
    gStatus.batteryPercent = gPower.percent();
    changed = true;
  }
  const Wifi::State ws = Wifi::state();
  const WifiState mapped = (ws == Wifi::State::Connected || ws == Wifi::State::Hotspot) ? WifiState::Connected
                           : ws == Wifi::State::Connecting                             ? WifiState::Connecting
                                                                                       : WifiState::Off;
  if (gStatus.wifi != mapped) {
    gStatus.wifi = mapped;
    changed = true;
  }
  if (gStatus.web != Web::running()) {
    gStatus.web = Web::running();
    changed = true;
  }
  struct tm t;
  if (TimeSvc::local(t)) {
    if (!gStatus.timeValid || gStatus.hour != t.tm_hour || gStatus.minute != t.tm_min) {
      gStatus.timeValid = true;
      gStatus.hour = (uint8_t)t.tm_hour;
      gStatus.minute = (uint8_t)t.tm_min;
      changed = true;
    }
  } else if (gStatus.timeValid) {
    gStatus.timeValid = false;
    changed = true;
  }
  return changed;
}

void registerShutdownHooks() {
  PowerMgr::addShutdownHook([] { Leds::off(); });
  PowerMgr::addShutdownHook([] { Web::stop(); });
  PowerMgr::addShutdownHook([] { Ble::stop(); });
  PowerMgr::addShutdownHook([] { Cc1101::end(); });
  PowerMgr::addShutdownHook([] { Nfc::end(); });
  PowerMgr::addShutdownHook([] { Wifi::turnOff(); });
  PowerMgr::addShutdownHook([] { Sound::end(); });
  PowerMgr::addShutdownHook([] { Storage::unmountSd(); });
}

}  // namespace

namespace App {

void begin() {
  // 1. quiet the shared bus and release anything frozen by a previous shutdown
  Board::releaseHolds();
  Board::idlePins();
  Serial.begin(115200);
  Boot::begin();
  LOGI("boot", "%s %s on %s, reset: %s", NOU_FW_NAME, NOU_VERSION_STR, NOU_BOARD_NAME, Boot::resetReasonText());
  Watchdog::begin(30);

  // 2. settings first: they decide how patient the start-up is
  const bool storageOk = gSettings.begin();
  const SettingsData& s = gSettings.get();

  // 3. power the board's rails, then wait before anything draws current
  Board::powerOn();
  delay(gSettings.bootSettleMs());

  // 4. display and splash
  gDisplay.begin();
  Theme::apply(s.theme < Theme::kThemeCount ? s.theme : 0, s.accent);   // custom themes need storage
  gDisplay.setFlipped(s.flip != 0);

  Splash splash(gDisplay, 5);
  splash.start(s.brightness);

  gInput.begin();
  if (digitalRead(Board::kEncoderKey) == LOW) Boot::requestSafeMode();   // knob held at power-up
  if (Boot::safeMode()) splash.setNote("SAFE MODE");
  splash.advance("Controls");
  delay(gSettings.bootSettleMs() / 2);

  gPower.begin();
  splash.advance("Battery");
  delay(gSettings.bootSettleMs() / 2);

  Storage::begin(!Boot::safeMode());
  Storage::setPreference(s.storagePref);
  Theme::reloadCustom();
  Theme::applyByName(s.theme, s.customTheme, s.accent);
  splash.advance("Storage");

  TimeSvc::begin(s.tz, s.ntp != 0);
  Wifi::begin(s, s.wifiAuto != 0 && !Boot::safeMode());
  Web::setContext(&gCtx);
  Sound::apply(s);
  if (!Boot::safeMode()) {
    Leds::begin();
    Leds::apply(s, Theme::pal().accent);
  }
  PowerMgr::begin(&gDisplay, &gSettings);
  registerShutdownHooks();
  splash.advance("Services");

  gNav.push(std::unique_ptr<Screen>(new MenuScreen(&kRootMenu, true)));
  gNav.applyPending();
  updateStatus();
  splash.advance("Interface");
  splash.finish();

  if (Boot::safeMode()) {
    gNav.toast("SAFE MODE: optional features are off", Widgets::ToastKind::Warn, 5000);
  } else if (Boot::recoveredFromCrash()) {
    char m[48];
    snprintf(m, sizeof(m), "Recovered: %s", Boot::resetReasonText());
    gNav.toast(m, Widgets::ToastKind::Warn, 4000);
  } else if (!storageOk) {
    gNav.toast("Settings storage unavailable", Widgets::ToastKind::Warn, 3500);
  } else if (!gDisplay.buffered()) {
    gNav.toast("No back buffer: animations off", Widgets::ToastKind::Warn, 3500);
  }
  gNav.invalidate();
  LOGI("boot", "ready, free heap %u, psram %u", (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
}

void injectKey(Key key) { gInjected = key; }

ScreenManager& navigator() { return gNav; }
AppContext& context() { return gCtx; }

void loop() {
  const uint32_t now = millis();
  Watchdog::feed();
  Boot::tick(now);

  // input
  if (gInjected != Key::None) {
    gNav.handleInput(gInjected);
    gInjected = Key::None;
  }
  for (int i = 0; i < kMaxEventsPerLoop; i++) {
    const Key k = gInput.poll(now);
    if (k == Key::None) break;
    if (PowerMgr::wakeOnKey()) continue;           // the key that wakes a dark screen is not a click
    if (k == Key::Power) {
      if (!gNav.topTitleIs("Power")) gNav.push(makePowerMenu(gCtx));
      continue;
    }
    Sound::click();
    Leds::flash();
    gNav.handleInput(k);
  }

  // services
  if (now > kWifiStartDelayMs) Wifi::tick(now);
  TimeSvc::tick(now, Wifi::connected());
  Leds::tick(now);
  if (Web::running()) Web::tick(now);

  if (!Wifi::connected()) gWebAutoTried = false;
  if (gSettings.get().webAuto && Wifi::connected() && !Web::running() && !gWebAutoTried && !Boot::safeMode()) {
    gWebAutoTried = true;
    Web::start();
  }

  if (gPower.update(now)) {
    updateStatus();
    gNav.invalidate();
  }
  if ((now - gLastStatus) >= kStatusIntervalMs) {
    gLastStatus = now;
    if (updateStatus()) gNav.invalidate();
  }

  const Settings::Flush fl = gSettings.tick(now);
  if (fl == Settings::Flush::Failed) gNav.toast("Could not save settings", Widgets::ToastKind::Error, 3000);

  PowerMgr::tick(now, gInput.lastActivityMs(), gNav.keepAwake() || Web::recentlyActive(now, 25000));

  // screens
  gNav.tick(now);
  if (gNav.needsFrame() && !PowerMgr::screenOff() && (now - gLastFrame) >= kFrameIntervalMs) {
    gLastFrame = now;
    gNav.render(now);
  }
  delay(gNav.needsFrame() ? 1 : 4);
}

}  // namespace App
