#include "Applications/AboutApp.h"

#include <Arduino.h>

#include "Core/Power.h"
#include "Core/ScreenManager.h"
#include "Core/Version.h"
#include "Display/Display.h"
#include "UI/Gfx.h"
#include "UI/Logo.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

namespace {

void versionRows(AppContext&, InfoRows& r) {
  r.add("Firmware", "%s", NOU_FW_NAME);
  r.add("Version", "%s", NOU_VERSION_STR);
  r.add("Build", "%s %s", __DATE__, __TIME__);
  r.add("Scope", "%s", NOU_PHASE_TEXT);
  r.add("Board", "%s", NOU_BOARD_SHORT);
  r.add("Verified on HW", "%s", NOU_HW_VERIFIED_TEXT);
}

// "found" = detected at run time, "doc" = taken from the LILYGO documentation, not probed.
void hardwareRows(AppContext& ctx, InfoRows& r) {
  r.add("Board", "%s", NOU_BOARD_SHORT);
  r.add("MCU", "%s rev %d (found)", ESP.getChipModel(), (int)ESP.getChipRevision());
  r.add("Flash", "%u MB (found)", (unsigned)(ESP.getFlashChipSize() / (1024UL * 1024UL)));
  if (ESP.getPsramSize() > 0) {
    r.add("PSRAM", "%u MB (found)", (unsigned)(ESP.getPsramSize() / (1024UL * 1024UL)));
  } else {
    r.add("PSRAM", "not found");
  }
  r.add("Display", "ST7789 320x170 (doc)");
  r.add("Sub-GHz", "CC1101 (doc)");
  r.add("NFC", "PN532, I2C 0x24 (doc)");
  r.add("IR", "TX + RX (doc)");
  r.add("LEDs", "8 x WS2812 (doc)");
  r.add("Speaker", "I2S amplifier (doc)");
  r.add("SD card", "microSD slot (doc)");
  r.add("Fuel gauge", "%s", ctx.power.gaugePresent() ? "BQ27220 (found)" : "BQ27220 not answering");
}

void creditsRows(AppContext&, InfoRows& r) {
  r.add("Firmware", "NOU");
  r.add("Hardware", "LILYGO");
  r.add("Graphics", "TFT_eSPI (Bodmer)");
  r.add("Framework", "Arduino-ESP32");
  r.add("Fonts", "GNU FreeFont (FreeSans)");
  r.add("Bluetooth LE", "NimBLE-Arduino (h2zero)");
  r.add("NFC", "Adafruit PN532");
  r.add("LEDs", "Adafruit NeoPixel");
  r.add("Infrared", "IRremoteESP8266");
  r.add("QR codes", "QRCode (R. Moore)");
  r.add("IR remotes", "Flipper-IRDB community");
  r.add("Games", "classic designs, see intro");
  r.add("Pin data", "LILYGO docs");
}

class DeveloperScreen : public Screen {
 public:
  const char* title() const override { return "Developer: NOU"; }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Select || key == Key::Back) ctx.nav->pop();
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    Logo::draw(g, Widgets::kScreenW / 2, 64, 40, 1000, p.bg);
    Gfx::text(g, Gfx::Font::MediumBold, "Developer: NOU", Widgets::kScreenW / 2, 118, p.text, MC_DATUM);
    Gfx::text(g, Gfx::Font::Small, NOU_FW_NAME " " NOU_VERSION_STR, Widgets::kScreenW / 2, 140,
              p.textDim, MC_DATUM);
  }
};

}  // namespace

std::unique_ptr<Screen> makeAboutVersion(AppContext&) {
  return std::unique_ptr<Screen>(new InfoScreen("Firmware Version", versionRows));
}
std::unique_ptr<Screen> makeAboutHardware(AppContext&) {
  return std::unique_ptr<Screen>(new InfoScreen("Hardware Information", hardwareRows));
}
std::unique_ptr<Screen> makeAboutDeveloper(AppContext&) {
  return std::unique_ptr<Screen>(new DeveloperScreen());
}
std::unique_ptr<Screen> makeAboutCredits(AppContext&) {
  return std::unique_ptr<Screen>(new InfoScreen("Credits", creditsRows));
}
