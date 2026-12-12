// Host simulator: runs the real NOU Firmware sources against the stubs in stubs/ and dumps display
// lists for render.py. It validates logic, navigation and layout - it is NOT an ESP32 build and
// says nothing about the real library APIs, timing or the hardware.
#include <Adafruit_NeoPixel.h>
#include <Adafruit_PN532.h>
#include <Arduino.h>
#include <IRrecv.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <TFT_eSPI.h>
#include <esp_system.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/time.h>

#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>

#include "Core/App.h"
#include "Core/Boot.h"
#include "Core/ScreenManager.h"
#include "Menus/FeatureRegistry.h"
#include "Settings/Settings.h"
#include "Storage/Storage.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

namespace hostsim {
uint32_t now = 5000;
uint32_t fakePsramFree = 8u * 1024u * 1024u - 70000u;
uint32_t fakeHeapFree = 290000;
}  // namespace hostsim

// A fixed wall clock so screenshots are reproducible (2026-11-29 10:09 UTC) - but only once the
// firmware has been told the clock is set: before that it must look like a fresh boot (1970).
static bool gClockSet = false;
extern "C" time_t time(time_t* t) noexcept {
  const time_t v = gClockSet ? (time_t)((1795000000 / 86400) * 86400 + 10 * 3600 + 9 * 60 + (hostsim::now / 1000) % 60) : 1000;
  if (t) *t = v;
  return v;
}
extern "C" int settimeofday(const struct timeval*, const struct timezone*) noexcept {
  gClockSet = true;
  return 0;
}

static int gSeq = 0;
static void save(const std::string& name) {
  if (hostsim::lastFrame.empty()) return;
  char prefix[16];
  snprintf(prefix, sizeof(prefix), "%03d_", ++gSeq);
  std::ofstream f("out/" + std::string(prefix) + name + ".ops");
  for (const auto& l : hostsim::lastFrame) f << l << "\n";
  printf("[sim] saved %-28s (%zu ops)\n", name.c_str(), hostsim::lastFrame.size());
}

static void settle(uint32_t ms) {
  const uint32_t end = hostsim::now + ms;
  while (hostsim::now < end) {
    hostsim::bleTick();
    App::loop();
    hostsim::now += 8;
  }
}
static void press(Key k, uint32_t settleMs = 300) {
  App::injectKey(k);
  settle(settleMs);
}
static void times(Key k, int n, uint32_t settleMs = 300) {
  for (int i = 0; i < n; i++) press(k, i == n - 1 ? settleMs : 40);
}

struct Step {
  Key key;
  uint32_t ms;
  const char* save;
};

// Opens a feature screen the way the menu does, plays a few key presses, saves frames, goes home.
static void tour(const char* name, FeatureId id, std::initializer_list<Step> steps, uint32_t firstMs = 500,
                 bool saveFirst = true) {
  MenuNode n{name, Icon::About, nullptr, 0, id};
  App::navigator().push(Features::create(App::context(), n));
  settle(firstMs);
  if (saveFirst) save(name);
  for (const Step& s : steps) {
    press(s.key, s.ms);
    if (s.save) save(s.save);
  }
  App::navigator().popToRoot();
  settle(120);
}

static void writeFile(const std::string& path, const std::string& text) {
  std::filesystem::create_directories(std::filesystem::path(path).parent_path());
  std::ofstream(path) << text;
}

static void seedStorage() {
  std::filesystem::remove_all("/tmp/nou_sim");
  const std::string sd = hostsim::rootSd, fl = hostsim::rootFlash;
  std::filesystem::create_directories(sd + "/NOU/downloads");
  std::filesystem::create_directories(fl + "/NOU");
  writeFile(sd + "/readme.txt", "NOU Firmware test file\nLine two of the text viewer.\nIt wraps long lines at about forty-six characters so everything stays readable on the small display.\n");
  writeFile(sd + "/NOU/notes/note_001.txt", "Buy IR LEDs and a new SD card");
  writeFile(sd + "/NOU/themes/Sunset.nth",
            "name=Sunset\nbg=1A0B14\npanel=2A1020\npanelHi=3D1A30\nline=5A2A44\ntext=FFE8D6\ntextDim=C99A8A\naccent=FF7849\n"
            "accent2=FFC145\nonAccent=1A0B14\nok=7DDE92\nwarn=FFC145\nerr=FF5C5C\nradius=10\nglow=1\n");
  writeFile(sd + "/NOU/ir/TVs/Samsung/Samsung_TV.ir",
            "Filetype: IR signals file\nVersion: 1\n#\nname: Power\ntype: parsed\nprotocol: Samsung32\naddress: 07 00 00 00\ncommand: 02 00 00 00\n#\n"
            "name: Vol_up\ntype: parsed\nprotocol: NECext\naddress: 86 6B 00 00\ncommand: 19 E6 00 00\n#\n"
            "name: Mute\ntype: raw\nfrequency: 38000\nduty_cycle: 0.330000\ndata: 4500 4500 560 1690 560 560 560 560 560 1690 560 560\n#\n"
            "name: Odd_one\ntype: parsed\nprotocol: Kaseikyo\naddress: 01 00 00 00\ncommand: 02 00 00 00\n#\n");
}

static void queueIr(decode_type_t t, uint64_t value, uint16_t bits) {
  decode_results r;
  r.decode_type = t;
  r.value = value;
  r.bits = bits;
  r.address = (uint32_t)(value >> 16);
  r.command = (uint32_t)(value & 0xFFFF);
  const uint16_t base[] = {9000, 4500, 560, 560, 560, 1690, 560, 560, 560, 1690, 560, 1690, 560, 560, 560};
  for (uint16_t v : base) r.raw.push_back(v);
  r.rawlen = (uint16_t)r.raw.size();
  hostsim::irQueue.push_back(r);
}

int main(int argc, char** argv) {
  setenv("TZ", "UTC", 1);
  tzset();
  mkdir("out", 0755);
  const std::string mode = argc > 1 ? argv[1] : "full";
  seedStorage();
  if (mode == "nvsfail") hostsim::prefsFail = true;
  if (mode == "nobuffer") hostsim::spriteFail = true;
  if (mode == "nosd") hostsim::sdPresent = false;
  if (mode == "safe") {
    hostsim::resetReason = ESP_RST_PANIC;
    Boot::begin();  // first crash recorded; App::begin() records the second -> safe mode
  }

  int splashSaved = 0;
  hostsim::frameHook = [&]() {
    if (hostsim::frameCount == 14 && splashSaved == 0) { save("splash_a"); splashSaved = 1; }
    if (hostsim::frameCount == 70 && splashSaved == 1) { save("splash_b"); splashSaved = 2; }
  };

  App::begin();
  save("splash_final");
  App::context().settings.edit().screenTimeout = 0;   // the sim has no real key events: never blank the screen
  settle(400);

  if (mode == "nvsfail" || mode == "safe") save(mode + "_boot");
  if (mode != "full") {  // degraded modes: prove nothing crashes while using the main areas
    MenuNode n{"x", Icon::About, nullptr, 0, FeatureId::FileBrowser};
    App::navigator().push(Features::create(App::context(), n));
    settle(300);
    press(Key::Select, 300);
    save(mode + "_files");
    App::navigator().popToRoot();
    settle(150);
    for (FeatureId id : {FeatureId::SetPower, FeatureId::SetDeviceInfo, FeatureId::SystemInfo, FeatureId::Snake}) {
      MenuNode m{"y", Icon::About, nullptr, 0, id};
      App::navigator().push(Features::create(App::context(), m));
      settle(300);
      press(Key::Select, 200);
      App::navigator().popToRoot();
      settle(100);
    }
    printf("[sim] mode %s ok, frames=%d\n", mode.c_str(), hostsim::frameCount);
    return 0;
  }

  // ---- root carousel: the new cards ------------------------------------------------------
  save("root_wireless");
  times(Key::Next, 5);  save("root_games");
  times(Key::Next, 1);  save("root_store");
  times(Key::Next, 2);  save("root_settings");
  times(Key::Next, 1);  save("root_power");
  times(Key::Prev, 9);

  // ---- Wireless ---------------------------------------------------------------------------
  tour("wifi_analyzer", FeatureId::WifiAnalyzer, {{Key::Select, 100, "wifi_analyzer_paused"}}, 1800);
  tour("wifi_networks", FeatureId::WifiNetworks, {{Key::Next, 200, nullptr}, {Key::Select, 300, "wifi_network_detail"}}, 1200);
  tour("signal_monitor", FeatureId::SignalMonitor, {{Key::Next, 300, nullptr}, {Key::Select, 2500, "signal_graph"}}, 1200);
  tour("network_info_offline", FeatureId::NetworkInfo, {}, 400);
  tour("network_tools", FeatureId::NetworkTools, {{Key::Select, 300, "network_tools_nowifi"}}, 300);
  tour("ble_scanner", FeatureId::BleScanner, {{Key::Next, 800, "ble_scanner_sel"}, {Key::Select, 1500, "ble_device_detail"}}, 1500);
  tour("ble_devices", FeatureId::BluetoothDevices, {}, 1500);

  // ---- Settings pages ---------------------------------------------------------------------
  tour("set_display", FeatureId::SetDisplay, {}, 300);
  {  // custom theme "Sunset" from the SD card, then the editor
    MenuNode n{"themes", Icon::About, nullptr, 0, FeatureId::SetThemes};
    App::navigator().push(Features::create(App::context(), n));
    settle(300);
    times(Key::Next, 4);   // NOU Dark -> Blue -> Cyber -> Minimal -> Sunset
    save("themes_list");
    press(Key::Select, 300);
    save("theme_sunset_applied");
    // on-device editor: create a theme from the current one, change the accent colour, save it
    times(Key::Next, 1 + Theme::kAccentCount, 200);   // from "Sunset" down to "New theme from the current one"
    press(Key::Select, 300);
    save("theme_editor_list");
    times(Key::Next, 7, 100);                         // "Accent"
    press(Key::Select, 300);
    save("theme_color_picker");
    times(Key::Next, 4, 100);
    press(Key::Select, 100);
    press(Key::Select, 100);
    press(Key::Select, 300);                          // third press confirms the colour
    times(Key::Next, 8, 100);                         // "Save and use"
    press(Key::Select, 400);
    save("theme_saved");
    App::navigator().popToRoot();
    settle(150);
    // back to the default NOU Dark theme so the following screens show the stock look
    App::navigator().push(Features::create(App::context(), n));
    settle(300);
    press(Key::Select, 300);   // the first selectable row is "NOU Dark"
    App::navigator().popToRoot();
    settle(150);
  }
  tour("set_leds", FeatureId::SetLeds, {{Key::Select, 200, "led_mode_solid"}, {Key::Select, 200, "led_mode_breathe"}}, 300);
  tour("set_sound", FeatureId::SetSound, {{Key::Select, 200, "sound_on"}}, 300);
  tour("set_power", FeatureId::SetPower, {{Key::Next, 100, nullptr}}, 300);
  tour("set_bluetooth", FeatureId::SetBluetooth, {}, 300);
  tour("set_webui", FeatureId::SetWebUi, {{Key::Select, 500, "web_settings_running"}, {Key::Next, 100, nullptr}, {Key::Select, 400, "web_info_hotspot"}}, 300);
  {  // Wi-Fi: scan, join the open network, check the info page
    MenuNode n{"wifi", Icon::About, nullptr, 0, FeatureId::SetWifi};
    App::navigator().push(Features::create(App::context(), n));
    settle(300);
    save("wifi_settings");
    press(Key::Select, 1200);
    save("wifi_picker");
    times(Key::Next, 1, 100);
    press(Key::Select, 300);
    save("wifi_connecting");
    settle(1800);
    save("wifi_connected_back");
    App::navigator().popToRoot();
    settle(150);
  }
  tour("network_info_online", FeatureId::NetworkInfo, {}, 600);
  tour("network_tools_online", FeatureId::NetworkTools, {{Key::Select, 300, nullptr}}, 300);
  tour("set_datetime", FeatureId::SetDateTime, {}, 300);
  {  // manual clock: accept the defaults of the five number pickers
    MenuNode n{"dt", Icon::About, nullptr, 0, FeatureId::SetDateTime};
    App::navigator().push(Features::create(App::context(), n));
    settle(300);
    times(Key::Next, 4, 100);
    press(Key::Select, 300);
    save("datetime_year");
    for (int i = 0; i < 5; i++) press(Key::Select, 200);
    save("datetime_after_set");
    App::navigator().popToRoot();
    settle(150);
  }
  tour("device_info", FeatureId::SetDeviceInfo, {}, 300);

  // ---- Sub-GHz (simulated CC1101 on the fake SPI bus) --------------------------------------
  tour("cc1101_info", FeatureId::Cc1101Info, {}, 800);
  tour("frequency_viewer", FeatureId::FrequencyViewer, {{Key::Select, 300, "frequency_presets"}}, 800);
  tour("signal_strength", FeatureId::SignalStrength, {}, 1500);
  tour("spectrum", FeatureId::Spectrum, {{Key::Select, 600, "spectrum_band2"}}, 1500);
  tour("receive_mode", FeatureId::ReceiveMode, {{Key::Select, 300, "receive_menu"}}, 1200);

  // ---- NFC ------------------------------------------------------------------------------------
  hostsim::nfcTag = 0;
  tour("nfc_detect", FeatureId::NfcDetect, {}, 900);
  hostsim::nfcTag = 1;
  tour("tag_info_ntag", FeatureId::TagInfo, {}, 1200);
  tour("tag_reader_ntag", FeatureId::TagReader, {{Key::Select, 600, "tag_dump_ntag"}, {Key::Next, 100, nullptr}, {Key::Next, 100, "tag_dump_ntag_scrolled"}}, 1200);
  hostsim::nfcTag = 2;
  tour("tag_reader_classic", FeatureId::TagReader, {{Key::Select, 900, "tag_dump_classic"}}, 1200);
  hostsim::nfcTag = 0;

  // ---- IR -----------------------------------------------------------------------------------
  tour("ir_receiver_wait", FeatureId::IrReceiver, {}, 400);
  {
    MenuNode n{"ir", Icon::About, nullptr, 0, FeatureId::IrReceiver};
    App::navigator().push(Features::create(App::context(), n));
    settle(300);
    queueIr(NEC, 0x20DF10EF, 32);
    settle(300);
    queueIr(SAMSUNG, 0xE0E040BF, 32);
    queueIr(SONY, 0xA90, 12);
    settle(500);
    save("ir_receiver_frames");
    press(Key::Select, 300);
    save("ir_saved_toast");
    App::navigator().popToRoot();
    settle(150);
  }
  tour("ir_viewer", FeatureId::IrCodeViewer, {{Key::Select, 300, "ir_signal_detail"}}, 400);
  tour("ir_remotes", FeatureId::IrRemotes, {{Key::Next, 100, nullptr}, {Key::Prev, 100, nullptr}, {Key::Select, 300, "ir_folder"}, {Key::Select, 300, nullptr}, {Key::Select, 300, "ir_files"}, {Key::Select, 300, "ir_remote_signals"}, {Key::Select, 300, "ir_remote_sent"}}, 400);
  tour("ir_protocols", FeatureId::IrProtocols, {}, 300);

  // ---- Files, store, web -------------------------------------------------------------------
  tour("file_chooser", FeatureId::FileBrowser, {{Key::Select, 300, "file_root"}}, 300);
  {
    MenuNode n{"files", Icon::About, nullptr, 0, FeatureId::FileBrowser};
    App::navigator().push(Features::create(App::context(), n));
    settle(300);
    press(Key::Select, 300);          // SD card
    times(Key::Next, 3, 100);
    save("file_selection");
    press(Key::Select, 300);          // a file or folder
    save("file_actions");
    press(Key::Next, 100);
    press(Key::Select, 300);          // view as text
    save("file_text_view");
    App::navigator().popToRoot();
    settle(150);
  }
  tour("storage_info", FeatureId::StorageInfo, {}, 300);
  tour("app_store", FeatureId::AppStore, {{Key::Select, 3200, "store_irdb_listing"}, {Key::Next, 100, nullptr}, {Key::Next, 100, nullptr}, {Key::Select, 1500, "store_downloaded"}}, 300);
  tour("web_transfer", FeatureId::WebTransfer, {{Key::Next, 200, "web_qr_url"}}, 500);

  // ---- Applications ---------------------------------------------------------------------------
  tour("calculator", FeatureId::Calculator, {{Key::Select, 150, nullptr}, {Key::Prev, 100, nullptr}, {Key::Prev, 100, nullptr}, {Key::Select, 150, nullptr}, {Key::Next, 80, nullptr}, {Key::Next, 80, nullptr}, {Key::Next, 80, nullptr}, {Key::Select, 200, "calculator_result"}}, 300);
  tour("stopwatch", FeatureId::Stopwatch, {{Key::Select, 1700, "stopwatch_running"}, {Key::Next, 800, nullptr}, {Key::Next, 100, "stopwatch_laps"}}, 300);
  tour("timer", FeatureId::Timer, {{Key::Select, 1500, "timer_running"}}, 300);
  tour("clock", FeatureId::Clock, {}, 700);
  tour("notes", FeatureId::Notes, {{Key::Next, 100, nullptr}, {Key::Select, 300, "note_actions"}}, 400);
  tour("qr_tool", FeatureId::QrTool, {{Key::Next, 100, nullptr}, {Key::Select, 300, "qr_view"}}, 300);
  tour("password_tool", FeatureId::PasswordTool, {{Key::Next, 100, nullptr}, {Key::Next, 100, nullptr}, {Key::Select, 300, "password_view"}}, 300);
  tour("dice", FeatureId::DiceCoin, {{Key::Select, 1200, "dice_result"}, {Key::Next, 100, nullptr}, {Key::Next, 100, nullptr}, {Key::Select, 1200, "dice_d20"}}, 300);
  tour("flashlight", FeatureId::Flashlight, {}, 300);

  // ---- Games: intro (credits) and a few seconds of play -------------------------------------
  struct G { FeatureId id; const char* name; };
  const G games[] = {{FeatureId::Snake, "snake"}, {FeatureId::Pong, "pong"}, {FeatureId::Blocks, "blocks"}, {FeatureId::Breakout, "breakout"},
                     {FeatureId::Flap, "flap"}, {FeatureId::Game2048, "g2048"}, {FeatureId::Minesweeper, "minesweeper"}, {FeatureId::Life, "life"},
                     {FeatureId::TicTacToe, "tictactoe"}, {FeatureId::ConnectFour, "connect4"}, {FeatureId::Memory, "memory"},
                     {FeatureId::Reaction, "reaction"}, {FeatureId::LightsOut, "lightsout"}};
  for (const G& g : games) {
    MenuNode n{g.name, Icon::About, nullptr, 0, g.id};
    App::navigator().push(Features::create(App::context(), n));
    settle(250);
    save(std::string("game_") + g.name + "_intro");
    press(Key::Select, 200);
    for (int i = 0; i < 6; i++) {
      press(i % 2 ? Key::Next : Key::Prev, 120);
      if (i == 3) press(Key::Select, 200);
    }
    settle(1500);
    save(std::string("game_") + g.name + "_play");
    press(Key::Back, 200);
    if (std::string(g.name) == "snake") save("game_pause_menu");
    App::navigator().popToRoot();
    settle(120);
  }

  // ---- Power / About -----------------------------------------------------------------------
  tour("power_menu", FeatureId::PowerMenu, {{Key::Select, 300, "shutdown_dialog"}}, 300);
  tour("about_credits", FeatureId::AboutCredits, {}, 300);
  tour("about_hardware", FeatureId::AboutHardware, {}, 300);

  printf("[sim] done, frames=%d, led shows=%d, ir sent=%d\n", hostsim::frameCount, hostsim::ledShows, hostsim::irSent);
  printf("[sim] store file present: %s\n", std::filesystem::exists(hostsim::rootSd + "/NOU/ir/Generic_Power.ir") ? "yes" : "NO");
  printf("[sim] saved custom theme file: %s\n", std::filesystem::exists(hostsim::rootSd + "/NOU/themes/My_theme_2.nth") ? "yes" : "NO");
  printf("[sim] captured IR file present: %s\n", std::filesystem::exists(hostsim::rootSd + "/NOU/ir/Captured.ir") ? "yes" : "NO");
  return 0;
}
