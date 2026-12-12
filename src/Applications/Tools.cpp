#include "Applications/Tools.h"

#include <Arduino.h>
#include <esp_system.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>
#include <vector>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Led/Led.h"
#include "Settings/Apply.h"
#include "Settings/Settings.h"
#include "Settings/SettingsScreens.h"
#include "Sound/Sound.h"
#include "Storage/Storage.h"
#include "Time/TimeService.h"
#include "UI/Gfx.h"
#include "UI/Keyboard.h"
#include "UI/ListScreen.h"
#include "UI/Qr.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"
#include "WebUI/Web.h"
#include "Wireless/Wifi.h"

using Gfx::Font;
using Widgets::ToastKind;

namespace {

// ----------------------------------------- calculator -----------------------------------------

class CalculatorScreen : public Screen {
 public:
  const char* title() const override { return "Calculator"; }
  void onInput(AppContext& ctx, Key key) override {
    switch (key) {
      case Key::Next: sel_ = (sel_ + 1) % 20; break;
      case Key::Prev: sel_ = (sel_ + 19) % 20; break;
      case Key::Select: press(kKeys[sel_]); break;
      case Key::Back: ctx.nav->pop(); break;
      default: break;
    }
    ctx.nav->invalidate();
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    char top[40], num[32];
    fmt(acc_, num, sizeof(num));
    if (!error_ && op_) snprintf(top, sizeof(top), "%s %c", num, op_);
    else top[0] = '\0';
    Gfx::text(g, Font::Small, top, 308, 34, p.textDim, MR_DATUM);
    Gfx::textFit(g, Font::MediumBold, error_ ? "Error" : cur_, 308, 54, 290, error_ ? p.err : p.text, MR_DATUM);
    for (int i = 0; i < 20; i++) {
      const int x = 12 + (i % 5) * 60, y = 72 + (i / 5) * 24;
      const bool sel = i == sel_;
      const bool isOp = strchr("/*-+=", kKeys[i][0]) && kKeys[i][1] == '\0';
      Gfx::roundRect(g, x, y, 56, 22, mini((int)p.radius, 6), sel ? p.accent : (isOp ? p.panelHi : p.panel));
      Gfx::text(g, Font::SmallBold, kKeys[i], x + 28, y + 11, sel ? p.onAccent : (isOp ? p.accent2 : p.text), MC_DATUM);
    }
  }

 private:
  static void fmt(double v, char* out, size_t cap) { snprintf(out, cap, "%.10g", v); }
  void apply() {
    const double c = atof(cur_);
    switch (op_) {
      case '+': acc_ += c; break;
      case '-': acc_ -= c; break;
      case '*': acc_ *= c; break;
      case '/':
        if (c == 0) { error_ = true; return; }
        acc_ /= c;
        break;
      default: acc_ = c; break;
    }
  }
  void press(const char* k) {
    if (error_ && k[0] != 'C') return;
    const char c = k[0];
    if ((c >= '0' && c <= '9') && k[1] == '\0') {
      if (fresh_) { cur_[0] = '\0'; fresh_ = false; }
      if (strlen(cur_) < 14) {
        if (!strcmp(cur_, "0")) cur_[0] = '\0';
        const size_t n = strlen(cur_);
        cur_[n] = c;
        cur_[n + 1] = '\0';
      }
    } else if (c == '.') {
      if (fresh_) { copyStr(cur_, sizeof(cur_), "0"); fresh_ = false; }
      if (!strchr(cur_, '.') && strlen(cur_) < 14) strcat(cur_, ".");
    } else if (c == 'C') {
      copyStr(cur_, sizeof(cur_), "0");
      acc_ = 0; op_ = 0; fresh_ = true; error_ = false;
    } else if (c == '<') {
      const size_t n = strlen(cur_);
      if (!fresh_ && n > 1) cur_[n - 1] = '\0';
      else copyStr(cur_, sizeof(cur_), "0");
    } else if (c == '%') {
      fmt(atof(cur_) / 100.0, cur_, sizeof(cur_));
    } else if (!strcmp(k, "+/-")) {
      if (cur_[0] == '-') memmove(cur_, cur_ + 1, strlen(cur_));
      else if (strcmp(cur_, "0") != 0 && strlen(cur_) < 14) { memmove(cur_ + 1, cur_, strlen(cur_) + 1); cur_[0] = '-'; }
    } else if (c == '=') {
      if (op_) {
        apply();
        if (!error_) fmt(acc_, cur_, sizeof(cur_));
        op_ = 0;
        fresh_ = true;
      }
    } else if (strchr("+-*/", c)) {
      if (op_ && !fresh_) apply();
      else acc_ = atof(cur_);
      if (!error_) fmt(acc_, cur_, sizeof(cur_));
      op_ = c;
      fresh_ = true;
    }
  }
  static constexpr const char* kKeys[20] = {"7", "8", "9", "/", "C", "4", "5", "6", "*", "<",
                                            "1", "2", "3", "-", "%", "0", ".", "=", "+", "+/-"};
  int sel_ = 17;
  char cur_[24] = "0";
  double acc_ = 0;
  char op_ = 0;
  bool fresh_ = true, error_ = false;
};
constexpr const char* CalculatorScreen::kKeys[20];

// ----------------------------------------- stopwatch ------------------------------------------

class StopwatchScreen : public Screen {
 public:
  const char* title() const override { return "Stopwatch"; }
  bool keepAwake() const override { return running_; }
  void onInput(AppContext& ctx, Key key) override {
    switch (key) {
      case Key::Select:
        if (running_) { base_ += millis() - startAt_; running_ = false; }
        else { startAt_ = millis(); running_ = true; }
        animating_ = running_;
        break;
      case Key::Next:
        if (running_ && nLaps_ < 40) laps_[nLaps_++] = elapsed();
        break;
      case Key::Prev:
        if (!running_) { base_ = 0; nLaps_ = 0; }
        break;
      case Key::Back: ctx.nav->pop(); break;
      default: break;
    }
    ctx.nav->invalidate();
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    char b[40];
    fmt(elapsed(), b, sizeof(b));
    Gfx::text(g, Font::Large, b, 160, 56, running_ ? p.accent2 : p.text, MC_DATUM);
    for (int i = 0; i < 4 && i < nLaps_; i++) {
      const int idx = nLaps_ - 1 - i;
      char t[32], d[32];
      fmt(laps_[idx], t, sizeof(t));
      fmt(laps_[idx] - (idx > 0 ? laps_[idx - 1] : 0), d, sizeof(d));
      snprintf(b, sizeof(b), "Lap %d", idx + 1);
      Gfx::text(g, Font::Small, b, 20, 94 + i * 17, p.textDim, ML_DATUM);
      Gfx::text(g, Font::Small, t, 150, 94 + i * 17, p.text, ML_DATUM);
      Gfx::text(g, Font::Small, d, 304, 94 + i * 17, p.textDim, MR_DATUM);
    }
    Widgets::drawHint(g, running_ ? "Press: stop   Turn right: lap" : "Press: start   Turn left: reset");
  }

 private:
  uint32_t elapsed() const { return running_ ? base_ + (millis() - startAt_) : base_; }
  static void fmt(uint32_t ms, char* out, size_t cap) {
    snprintf(out, cap, "%02lu:%02lu.%02lu", (unsigned long)(ms / 60000), (unsigned long)((ms / 1000) % 60),
             (unsigned long)((ms / 10) % 100));
  }
  bool running_ = false;
  uint32_t base_ = 0, startAt_ = 0;
  uint32_t laps_[40];
  int nLaps_ = 0;
};

// ------------------------------------------- timer --------------------------------------------

class TimerScreen : public Screen {
 public:
  const char* title() const override { return "Timer"; }
  bool keepAwake() const override { return running_ || ringing_; }
  void onInput(AppContext& ctx, Key key) override {
    switch (key) {
      case Key::Next:
      case Key::Prev:
        if (!running_ && !ringing_) {
          const uint32_t now = millis();
          const bool fast = now - lastTurn_ < 90;
          lastTurn_ = now;
          const int32_t d = (fast ? 60000 : 10000) * (key == Key::Next ? 1 : -1);
          const int32_t v = (int32_t)setMs_ + d;
          setMs_ = (uint32_t)clampi(v, 10000, 99 * 60000);
          remain_ = 0;
        }
        break;
      case Key::Select:
        if (ringing_) { ringing_ = false; animating_ = false; Leds::off(); }
        else if (running_) { remain_ = endAt_ > millis() ? endAt_ - millis() : 0; running_ = false; animating_ = false; }
        else { if (remain_ == 0) remain_ = setMs_; endAt_ = millis() + remain_; running_ = true; animating_ = true; }
        break;
      case Key::Back:
        ringing_ = false;
        Leds::off();
        ctx.nav->pop();
        return;
      default: break;
    }
    ctx.nav->invalidate();
  }
  bool onTick(AppContext&, uint32_t now) override {
    if (running_ && (int32_t)(now - endAt_) >= 0) {
      running_ = false;
      ringing_ = true;
      remain_ = 0;
      lastBeep_ = 0;
    }
    if (ringing_ && now - lastBeep_ > 1600) {
      lastBeep_ = now;
      Sound::alarm();
      Leds::flash();
    }
    return running_ || ringing_;
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    const uint32_t ms = running_ ? (endAt_ > millis() ? endAt_ - millis() : 0) : (remain_ ? remain_ : setMs_);
    char b[24];
    const uint32_t s = (ms + 999) / 1000;
    snprintf(b, sizeof(b), "%02lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
    Gfx::text(g, Font::Large, b, 160, 66, ringing_ ? p.err : (running_ ? p.accent2 : p.text), MC_DATUM);
    Gfx::text(g, Font::SmallBold, ringing_ ? "TIME'S UP" : (running_ ? "running" : "ready"), 160, 106, ringing_ ? p.err : p.textDim, MC_DATUM);
    if (!running_ && !ringing_) Widgets::drawSlider(g, 40, 126, 240, 6, (int)(setMs_ * 100 / (30 * 60000UL)));
    Widgets::drawHint(g, ringing_ ? "Press to stop" : (running_ ? "Press: pause" : "Turn: set time   Press: start"));
  }

 private:
  uint32_t setMs_ = 5 * 60000, remain_ = 0, endAt_ = 0, lastBeep_ = 0, lastTurn_ = 0;
  bool running_ = false, ringing_ = false;
};

// ------------------------------------------- clock --------------------------------------------

class ClockScreen : public Screen {
 public:
  const char* title() const override { return "Clock"; }
  void onEnter(AppContext&) override { animating_ = false; }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Back) ctx.nav->pop();
    else if (key == Key::Next || key == Key::Prev) h24_ = !h24_;
    else if (key == Key::Select && !TimeSvc::valid()) ctx.nav->push(makeDateTimeSettings(ctx));
    ctx.nav->invalidate();
  }
  bool onTick(AppContext&, uint32_t now) override {
    if (now / 500 == last_) return false;
    last_ = now / 500;
    return true;
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    struct tm t;
    if (!TimeSvc::local(t)) {
      Gfx::text(g, Font::MediumBold, "Clock not set", 160, 66, p.text, MC_DATUM);
      Gfx::text(g, Font::Small, "Connect to Wi-Fi for network time", 160, 96, p.textDim, MC_DATUM);
      Gfx::text(g, Font::Small, "or set it by hand", 160, 114, p.textDim, MC_DATUM);
      Widgets::drawHint(g, "Press: Date & Time settings");
      return;
    }
    char b[24];
    int h = t.tm_hour;
    const char* ampm = "";
    if (!h24_) {
      ampm = h >= 12 ? " PM" : " AM";
      h = h % 12 == 0 ? 12 : h % 12;
    }
    snprintf(b, sizeof(b), "%02d:%02d", h, t.tm_min);
    Gfx::text(g, Font::Large, b, 150, 70, p.text, MC_DATUM);
    snprintf(b, sizeof(b), ":%02d%s", t.tm_sec, ampm);
    Gfx::text(g, Font::MediumBold, b, 246, 76, p.accent2, ML_DATUM);
    static const char* const kDays[7] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
    static const char* const kMon[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    snprintf(b, sizeof(b), "%s, %d %s %d", kDays[t.tm_wday % 7], t.tm_mday, kMon[t.tm_mon % 12], t.tm_year + 1900);
    Gfx::text(g, Font::Small, b, 160, 112, p.textDim, MC_DATUM);
    Gfx::text(g, Font::Small, TimeSvc::tzLabel(ctx.settings.get().tz), 160, 132, p.textDim, MC_DATUM);
    Widgets::drawHint(g, "Turn: 12 / 24 hour");
  }

 private:
  bool h24_ = true;
  uint32_t last_ = 0;
};

// ------------------------------------------- notes --------------------------------------------

using Storage::Vol;

class NoteActions : public ListScreen {
 public:
  NoteActions(Vol v, const char* path) : ListScreen("Note"), vol_(v) { copyStr(path_, sizeof(path_), path); }

 protected:
  void rebuild(AppContext&) override {
    char text[140] = "";
    const size_t n = Storage::readFile(vol_, path_, text, sizeof(text) - 1);
    text[n] = '\0';
    clear();
    add(text[0] ? text : "(empty)", "", 99, (uint8_t)(kLiDisabled | kLiDim));
    add("Edit", "", 0);
    add("Delete", "", 1);
  }
  void onItem(AppContext& ctx, int i) override {
    if (at(i).tag == 0) {
      char text[140] = "";
      const size_t n = Storage::readFile(vol_, path_, text, sizeof(text) - 1);
      text[n] = '\0';
      const Vol v = vol_;
      char path[96];
      copyStr(path, sizeof(path), path_);
      ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen(
          "Edit note", text, 120, false, [v, path](AppContext& c, bool ok, const char* t) {
            if (!ok) return;
            c.nav->toast(Storage::writeFile(v, path, t, strlen(t)) ? "Note saved" : "Could not save", ToastKind::Ok);
          })));
    } else if (at(i).tag == 1) {
      Storage::fs(vol_).remove(path_);
      ctx.nav->toast("Note deleted", ToastKind::Ok);
      ctx.nav->pop();
    }
  }

 private:
  Vol vol_;
  char path_[96];
};

class NotesScreen : public ListScreen {
 public:
  NotesScreen() : ListScreen("Notes") {}

 protected:
  struct Rec {
    Vol vol;
    char name[40];
  };
  void rebuild(AppContext&) override {
    recs_.clear();
    clear();
    add("New note", "", -1, kLiChevron);
    for (int vi = 0; vi < Storage::kVolCount; vi++) {
      const Vol v = (Vol)vi;
      if (!Storage::mounted(v) || !Storage::exists(v, "/NOU/notes")) continue;
      File dir = Storage::fs(v).open("/NOU/notes");
      File e = dir.openNextFile();
      while (e && recs_.size() < 60) {
        const char* nm = e.name();
        const char* sl = strrchr(nm, '/');
        Rec r;
        r.vol = v;
        copyStr(r.name, sizeof(r.name), sl ? sl + 1 : nm);
        const size_t l = strlen(r.name);
        const bool ok = !e.isDirectory() && l > 4 && strcasecmp(r.name + l - 4, ".txt") == 0;
        e.close();
        if (ok) recs_.push_back(r);
        e = dir.openNextFile();
      }
      dir.close();
    }
    for (size_t i = 0; i < recs_.size(); i++) {
      char path[96], text[40] = "";
      snprintf(path, sizeof(path), "/NOU/notes/%s", recs_[i].name);
      const size_t n = Storage::readFile(recs_[i].vol, path, text, sizeof(text) - 1);
      text[n] = '\0';
      for (char* c = text; *c; c++) if (*c == '\n' || *c == '\r') *c = ' ';
      add(text[0] ? text : recs_[i].name, recs_[i].vol == Vol::Sd ? "SD" : "flash", (int32_t)i, kLiChevron);
    }
  }
  void onItem(AppContext& ctx, int i) override {
    if (at(i).tag == -1) {
      ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen("New note", "", 120, false, [](AppContext& c, bool ok, const char* t) {
        if (!ok || !t[0]) return;
        const Vol v = Storage::preferred();
        if (!Storage::ensureDir(v, "/NOU/notes")) { c.nav->toast("No storage to save to", ToastKind::Error); return; }
        char path[64];
        for (int n = 1; n < 1000; n++) {
          snprintf(path, sizeof(path), "/NOU/notes/note_%03d.txt", n);
          if (!Storage::exists(v, path)) break;
        }
        c.nav->toast(Storage::writeFile(v, path, t, strlen(t)) ? "Note saved" : "Could not save", ToastKind::Ok);
      })));
      return;
    }
    const Rec& r = recs_[(size_t)at(i).tag];
    char path[96];
    snprintf(path, sizeof(path), "/NOU/notes/%s", r.name);
    ctx.nav->push(std::unique_ptr<Screen>(new NoteActions(r.vol, path)));
  }

 private:
  std::vector<Rec> recs_;
};

// ----------------------------------------- QR code --------------------------------------------

class QrView : public Screen {
 public:
  QrView(const char* text, const char* caption) {
    copyStr(text_, sizeof(text_), text);
    copyStr(caption_, sizeof(caption_), caption);
  }
  const char* title() const override { return "QR Code"; }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Back || key == Key::Select) ctx.nav->pop();
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    if (!Qr::draw(g, text_, 160, 92, 128, Theme::rgb(0, 0, 0), Theme::rgb(255, 255, 255))) {
      Gfx::text(g, Font::Small, "Text too long for a QR code", 160, 90, p.warn, MC_DATUM);
    }
    Gfx::textFit(g, Font::Small, caption_, 160, 160, 296, p.textDim, MC_DATUM);
  }

 private:
  char text_[120];
  char caption_[48];
};

class QrTool : public ListScreen {
 public:
  QrTool() : ListScreen("QR Code") {}

 protected:
  void rebuild(AppContext&) override {
    clear();
    add("Text or link", "", 0, kLiChevron);
    add("Web UI address", Web::running() ? "" : "not running", 1, (uint8_t)(kLiChevron | (Web::running() ? 0 : kLiDisabled)));
    add("Hotspot join code", Wifi::hotspotActive() ? "" : "hotspot off", 2, (uint8_t)(kLiChevron | (Wifi::hotspotActive() ? 0 : kLiDisabled)));
  }
  void onItem(AppContext& ctx, int i) override {
    switch (at(i).tag) {
      case 0:
        ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen("QR text", "https://", 100, false, [](AppContext& c, bool ok, const char* t) {
          if (ok && t[0]) c.nav->push(std::unique_ptr<Screen>(new QrView(t, t)));
        })));
        break;
      case 1: ctx.nav->push(std::unique_ptr<Screen>(new QrView(Web::url(), Web::url()))); break;
      case 2: {
        char t[100];
        snprintf(t, sizeof(t), "WIFI:T:WPA;S:%s;P:%s;;", Wifi::hotspotSsid(), Wifi::hotspotPass());
        ctx.nav->push(std::unique_ptr<Screen>(new QrView(t, Wifi::hotspotSsid())));
        break;
      }
    }
  }
};

// -------------------------------------- password generator ------------------------------------

class PasswordView : public Screen {
 public:
  PasswordView(int len, bool symbols) : len_(len), symbols_(symbols) { generate(); }
  const char* title() const override { return "Password"; }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Select) generate();
    else if (key == Key::Back) ctx.nav->pop();
    ctx.nav->invalidate();
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    const int half = (len_ + 1) / 2;
    char a[20], b[20];
    snprintf(a, sizeof(a), "%.*s", half, pw_);
    snprintf(b, sizeof(b), "%s", pw_ + half);
    Gfx::text(g, Font::MediumBold, a, 160, 70, p.accent2, MC_DATUM);
    Gfx::text(g, Font::MediumBold, b, 160, 100, p.accent2, MC_DATUM);
    char info[40];
    snprintf(info, sizeof(info), "%d characters%s", len_, symbols_ ? " with symbols" : "");
    Gfx::text(g, Font::Small, info, 160, 132, p.textDim, MC_DATUM);
    Widgets::drawHint(g, "Press: new password   Back: leave");
  }

 private:
  void generate() {
    static const char kBase[] = "abcdefghjkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    static const char kSym[] = "!@#$%^&*-_=+?";
    for (int i = 0; i < len_; i++) {
      const bool sym = symbols_ && (esp_random() % 5 == 0);
      pw_[i] = sym ? kSym[esp_random() % (sizeof(kSym) - 1)] : kBase[esp_random() % (sizeof(kBase) - 1)];
    }
    pw_[len_] = '\0';
  }
  int len_;
  bool symbols_;
  char pw_[40];
};

class PasswordTool : public ListScreen {
 public:
  PasswordTool() : ListScreen("Password Generator") {}

 protected:
  void rebuild(AppContext&) override {
    char b[8];
    clear();
    snprintf(b, sizeof(b), "%d", len_);
    add("Length", b, 0);
    add("Symbols", symbols_ ? "On" : "Off", 1);
    add("Generate", "", 2, kLiChevron);
  }
  void onItem(AppContext& ctx, int i) override {
    if (at(i).tag == 0) len_ = len_ >= 32 ? 8 : len_ + 4;
    else if (at(i).tag == 1) symbols_ = !symbols_;
    else {
      ctx.nav->push(std::unique_ptr<Screen>(new PasswordView(len_, symbols_)));
      return;
    }
    rebuildKeepSelection(ctx);
  }
  const char* hint() const override { return "Random bytes come from the hardware RNG"; }

 private:
  int len_ = 16;
  bool symbols_ = true;
};

// ------------------------------------------ dice & coin ---------------------------------------

class DiceScreen : public Screen {
 public:
  const char* title() const override { return "Dice & Coin"; }
  void onInput(AppContext& ctx, Key key) override {
    switch (key) {
      case Key::Next: mode_ = (mode_ + 1) % 6; result_ = 0; break;
      case Key::Prev: mode_ = (mode_ + 5) % 6; result_ = 0; break;
      case Key::Select: rollUntil_ = millis() + 700; animating_ = true; break;
      case Key::Back: ctx.nav->pop(); return;
      default: break;
    }
    ctx.nav->invalidate();
  }
  bool onTick(AppContext&, uint32_t now) override {
    if (!animating_) return false;
    if ((int32_t)(now - rollUntil_) >= 0) {
      animating_ = false;
      result_ = roll();
      Sound::beep(900, 40);
    } else if (now / 60 != lastFace_) {
      lastFace_ = now / 60;
      result_ = roll();
    }
    return true;
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    static const char* const kNames[6] = {"d6", "2 x d6", "d20", "d100", "Coin", "d4"};
    Gfx::text(g, Font::SmallBold, kNames[mode_], 160, 38, p.textDim, MC_DATUM);
    char b[24] = "";
    if (result_ > 0) {
      if (mode_ == 4) copyStr(b, sizeof(b), result_ == 1 ? "HEADS" : "TAILS");
      else snprintf(b, sizeof(b), "%d", result_);
    } else {
      copyStr(b, sizeof(b), "?");
    }
    Gfx::text(g, Font::Large, b, 160, 90, animating_ ? p.accent2 : p.text, MC_DATUM);
    Widgets::drawHint(g, "Turn: choose   Press: roll");
  }

 private:
  int roll() {
    switch (mode_) {
      case 0: return 1 + (int)(esp_random() % 6);
      case 1: return 2 + (int)(esp_random() % 6) + (int)(esp_random() % 6);
      case 2: return 1 + (int)(esp_random() % 20);
      case 3: return 1 + (int)(esp_random() % 100);
      case 4: return 1 + (int)(esp_random() % 2);
      default: return 1 + (int)(esp_random() % 4);
    }
  }
  int mode_ = 0, result_ = 0;
  uint32_t rollUntil_ = 0, lastFace_ = 0;
};

// ----------------------------------------- flashlight -----------------------------------------

class FlashlightScreen : public Screen {
 public:
  ~FlashlightScreen() override {
    if (ctx_) {  // put brightness and LEDs back exactly as the user set them
      SettingsApply::display(*ctx_);
      SettingsApply::led(*ctx_);
    }
  }
  const char* title() const override { return "Flashlight"; }
  bool keepAwake() const override { return true; }
  void onEnter(AppContext& ctx) override {
    ctx_ = &ctx;
    ctx.display.setBrightness(100);
    Leds::begin();
    apply(ctx);
  }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Next) bright_ = (uint8_t)clampi(bright_ + 10, 10, 100);
    else if (key == Key::Prev) bright_ = (uint8_t)clampi(bright_ - 10, 10, 100);
    else if (key == Key::Select || key == Key::Back) {
      ctx.nav->pop();
      return;
    }
    apply(ctx);
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    g.fillRect(0, 0, 320, 170, 0xFFFF);
    Gfx::text(g, Font::Small, "Turn: LED brightness   Press: off", 160, 156, Theme::rgb(90, 90, 90), MC_DATUM);
  }

 private:
  void apply(AppContext& ctx) {
    SettingsData tmp = ctx.settings.get();
    tmp.ledMode = 1;
    tmp.ledFollow = 0;
    tmp.ledR = tmp.ledG = tmp.ledB = 255;
    tmp.ledBright = bright_;
    Leds::apply(tmp, 0xFFFF);
  }
  AppContext* ctx_ = nullptr;
  uint8_t bright_ = 60;
};

}  // namespace

std::unique_ptr<Screen> makeCalculator(AppContext&) { return std::unique_ptr<Screen>(new CalculatorScreen()); }
std::unique_ptr<Screen> makeStopwatch(AppContext&) { return std::unique_ptr<Screen>(new StopwatchScreen()); }
std::unique_ptr<Screen> makeTimer(AppContext&) { return std::unique_ptr<Screen>(new TimerScreen()); }
std::unique_ptr<Screen> makeClock(AppContext&) { return std::unique_ptr<Screen>(new ClockScreen()); }
std::unique_ptr<Screen> makeNotes(AppContext&) { return std::unique_ptr<Screen>(new NotesScreen()); }
std::unique_ptr<Screen> makeQrTool(AppContext&) { return std::unique_ptr<Screen>(new QrTool()); }
std::unique_ptr<Screen> makePasswordTool(AppContext&) { return std::unique_ptr<Screen>(new PasswordTool()); }
std::unique_ptr<Screen> makeDiceCoin(AppContext&) { return std::unique_ptr<Screen>(new DiceScreen()); }
std::unique_ptr<Screen> makeFlashlight(AppContext&) { return std::unique_ptr<Screen>(new FlashlightScreen()); }
