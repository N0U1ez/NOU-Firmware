#include "Core/PowerMgr.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

#include "Core/Board.h"
#include "Core/Log.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Settings/Settings.h"

namespace PowerMgr {
namespace {

enum class ScreenState : uint8_t { On, Dim, Off };

Display* gDisplay = nullptr;
Settings* gSettings = nullptr;
Hook gHooks[10];
int gHookCount = 0;
ScreenState gState = ScreenState::On;

void runHooks() {
  for (int i = 0; i < gHookCount; i++) gHooks[i]();
}

void restoreBrightness() {
  if (gDisplay && gSettings) gDisplay->setBrightness(gSettings->get().brightness);
  gState = ScreenState::On;
}

}  // namespace

void begin(Display* display, Settings* settings) {
  gDisplay = display;
  gSettings = settings;
  gState = ScreenState::On;
}

void addShutdownHook(Hook hook) {
  if (gHookCount < (int)NOU_COUNT_OF(gHooks)) gHooks[gHookCount++] = hook;
}

bool screenOff() { return gState == ScreenState::Off; }

void blankNow() {
  if (!gDisplay) return;
  gState = ScreenState::Off;
  gDisplay->setBrightness(0);
}

bool wakeOnKey() {
  if (gState == ScreenState::On) return false;
  const bool wasOff = gState == ScreenState::Off;
  restoreBrightness();
  return wasOff;  // a key that wakes a dark screen is not also a click on something unseen
}

void tick(uint32_t nowMs, uint32_t lastInputMs, bool keepAwake) {
  if (!gSettings || !gDisplay) return;
  const SettingsData& s = gSettings->get();
  const uint32_t idle = nowMs - lastInputMs;
  const uint32_t timeoutMs = (uint32_t)SettingsTables::kScreenTimeoutSec[s.screenTimeout] * 1000UL;

  if (keepAwake || timeoutMs == 0) {
    if (gState != ScreenState::On) restoreBrightness();
  } else if (gState == ScreenState::On && idle >= timeoutMs) {
    gState = ScreenState::Dim;
    gDisplay->setBrightness((uint8_t)maxi(3, s.brightness / 6));
  } else if (gState == ScreenState::Dim && idle >= timeoutMs + 8000UL) {
    gState = ScreenState::Off;
    gDisplay->setBrightness(0);
  } else if (gState != ScreenState::On && idle < 400) {
    restoreBrightness();
  }

  const uint32_t offMs = (uint32_t)SettingsTables::kAutoOffMin[s.autoOff] * 60000UL;
  if (!keepAwake && offMs != 0 && idle >= offMs) shutdown();
}

void shutdown() {
  LOGI("power", "shutting down");
  runHooks();
  if (gSettings) gSettings->saveNow();
  if (gDisplay) {
    gDisplay->setBrightness(0);
    gDisplay->sleepPanel();
  }
  // Wait for the keys to be released, otherwise the wake-up line would fire immediately.
  const uint32_t t0 = millis();
  while ((digitalRead(Board::kSideKey) == LOW || digitalRead(Board::kEncoderKey) == LOW) &&
         (millis() - t0) < 3000) {
    delay(10);
  }
  // Freeze the peripheral rail and the backlight off through deep sleep.
  pinMode(Board::kLcdBacklight, OUTPUT);
  digitalWrite(Board::kLcdBacklight, LOW);
  digitalWrite(Board::kPowerEnable, LOW);
  gpio_hold_en((gpio_num_t)Board::kLcdBacklight);
  gpio_hold_en((gpio_num_t)Board::kPowerEnable);
  gpio_deep_sleep_hold_en();
  esp_sleep_enable_ext0_wakeup((gpio_num_t)Board::kSideKey, 0);  // side key pulls the line low
  rtc_gpio_pullup_en((gpio_num_t)Board::kSideKey);               // after the call above: it sets up the RTC pad
  rtc_gpio_pulldown_dis((gpio_num_t)Board::kSideKey);
  esp_deep_sleep_start();
}

void restart() {
  runHooks();
  if (gSettings) gSettings->saveNow();
  delay(100);
  ESP.restart();
}

}  // namespace PowerMgr
