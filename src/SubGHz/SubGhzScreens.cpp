#include "SubGHz/SubGhzScreens.h"

#include <Arduino.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Storage/Storage.h"
#include "SubGHz/Cc1101.h"
#include "UI/Gfx.h"
#include "UI/ListScreen.h"
#include "UI/Pickers.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;
using Widgets::ToastKind;

namespace {

struct Preset {
  const char* name;
  float mhz;
};
const Preset kPresets[] = {{"315.00 MHz", 315.00f}, {"433.92 MHz", 433.92f}, {"868.35 MHz", 868.35f}, {"915.00 MHz", 915.00f}};
constexpr int kPresetCount = 4;

// next frequency inside a valid CC1101 band (300-348, 387-464, 779-928 MHz)
float stepValid(float mhz, float delta) {
  float f = mhz + delta;
  struct Band { float lo, hi; };
  static const Band bands[3] = {{300.0f, 348.0f}, {387.0f, 464.0f}, {779.0f, 928.0f}};
  for (int i = 0; i < 3; i++) if (f >= bands[i].lo && f <= bands[i].hi) return f;
  if (delta > 0) {
    for (int i = 0; i < 3; i++) if (f < bands[i].lo) return bands[i].lo;
    return bands[2].hi;
  }
  for (int i = 2; i >= 0; i--) if (f > bands[i].hi) return bands[i].hi;
  return bands[0].lo;
}

// Base for screens that need the radio: initialises it and draws the "not found" panel.
class RadioScreen : public Screen {
 public:
  bool keepAwake() const override { return ok_; }
  void onEnter(AppContext&) override {
    ok_ = Cc1101::begin();
    if (ok_) Cc1101::startRx();
  }
  void onResume(AppContext&) override {
    ok_ = Cc1101::begin();
    if (ok_) Cc1101::startRx();
  }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Back) {
      Cc1101::captureClose();
      ctx.nav->pop();
      return;
    }
    if (ok_) onKey(ctx, key);
    ctx.nav->invalidate();
  }
  bool onTick(AppContext& ctx, uint32_t now) override {
    if (!ok_) return false;
    return tickRadio(ctx, now);
  }
  void onDraw(AppContext& ctx) override {
    if (!ok_) {
      TFT_eSPI& g = ctx.display.g();
      const Theme::Palette& p = Theme::pal();
      Widgets::drawPanel(g, 20, 36, 280, 100);
      Gfx::text(g, Font::MediumBold, "CC1101 not detected", 160, 62, p.warn, MC_DATUM);
      Gfx::text(g, Font::Small, "The chip did not answer on the SPI bus.", 160, 88, p.textDim, MC_DATUM);
      Gfx::text(g, Font::Small, "Check the antenna and chip-select wiring.", 160, 106, p.textDim, MC_DATUM);
      Widgets::drawHint(g, "Back to leave");
      return;
    }
    drawRadio(ctx);
  }

 protected:
  virtual void onKey(AppContext&, Key) {}
  virtual bool tickRadio(AppContext&, uint32_t) { return false; }
  virtual void drawRadio(AppContext&) = 0;
  bool ok_ = false;
};

// --------------------------------------------- info ---------------------------------------------

void infoProvider(AppContext&, InfoRows& r) {
  const bool ok = Cc1101::begin();
  r.add("Detected", "%s", ok ? "yes" : "NO");
  r.add("Part number", "0x%02X", (unsigned)Cc1101::partNumber());
  r.add("Version", "0x%02X%s", (unsigned)Cc1101::version(), Cc1101::version() == 0x14 ? " (genuine CC1101)" : "");
  if (ok) {
    r.add("Frequency", "%.3f MHz", (double)Cc1101::frequencyMHz());
    r.add("RF path", "%s", Cc1101::pathName());
    r.add("State", "%s", Cc1101::marcName(Cc1101::marcState()));
    r.add("RSSI", "%d dBm", Cc1101::rssiDbm());
  }
  r.add("Crystal", "26 MHz (assumed)");
  r.add("Mode", "Receive only");
  r.add("Transmit code", "not in this firmware");
}

// ----------------------------------------- frequency viewer ------------------------------------------

class PresetList : public ListScreen {
 public:
  PresetList(int* stepIdx) : ListScreen("Frequency"), stepIdx_(stepIdx) {}

 protected:
  void rebuild(AppContext&) override {
    static const char* const kSteps[3] = {"25 kHz", "100 kHz", "1 MHz"};
    clear();
    for (int i = 0; i < kPresetCount; i++) {
      add(kPresets[i].name, "", i, fabsf(Cc1101::frequencyMHz() - kPresets[i].mhz) < 0.01f ? kLiCheck : 0);
    }
    add("Custom frequency...", "", 10, kLiChevron);
    add("Step size", kSteps[*stepIdx_], 11);
  }
  void onItem(AppContext& ctx, int i) override {
    const int tag = (int)at(i).tag;
    if (tag < kPresetCount) {
      Cc1101::setFrequencyMHz(kPresets[tag].mhz);
      ctx.nav->pop();
    } else if (tag == 10) {
      ctx.nav->push(std::unique_ptr<Screen>(new NumberInputScreen("Frequency", 300000, 928000, (int)(Cc1101::frequencyMHz() * 1000.0f), "kHz", [](AppContext& c, bool ok, int khz) {
        if (!ok) return;
        if (!Cc1101::setFrequencyMHz((float)khz / 1000.0f)) c.nav->toast("Outside the CC1101 bands", ToastKind::Warn);
      })));
    } else {
      *stepIdx_ = (*stepIdx_ + 1) % 3;
      rebuildKeepSelection(ctx);
    }
  }
  const char* hint() const override { return "Bands: 300-348, 387-464, 779-928 MHz"; }

 private:
  int* stepIdx_;
};

class FrequencyViewer : public RadioScreen {
 public:
  const char* title() const override { return "Frequency Viewer"; }

 protected:
  void onKey(AppContext& ctx, Key key) override {
    static const float kStep[3] = {0.025f, 0.1f, 1.0f};
    if (key == Key::Next) Cc1101::setFrequencyMHz(stepValid(Cc1101::frequencyMHz(), kStep[stepIdx_]));
    else if (key == Key::Prev) Cc1101::setFrequencyMHz(stepValid(Cc1101::frequencyMHz(), -kStep[stepIdx_]));
    else if (key == Key::Select) ctx.nav->push(std::unique_ptr<Screen>(new PresetList(&stepIdx_)));
    peak_ = -127;
  }
  bool tickRadio(AppContext&, uint32_t now) override {
    if (now - last_ < 80) return false;
    last_ = now;
    rssi_ = Cc1101::rssiDbm();
    if (rssi_ > peak_) peak_ = rssi_;
    for (int i = 0; i + 1 < kN; i++) hist_[i] = hist_[i + 1];
    hist_[kN - 1] = (int16_t)rssi_;
    return true;
  }
  void drawRadio(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    static const char* const kStepName[3] = {"25 kHz", "100 kHz", "1 MHz"};
    char b[40];
    snprintf(b, sizeof(b), "%.3f MHz", (double)Cc1101::frequencyMHz());
    Gfx::text(g, Font::Large, b, 160, 50, p.text, MC_DATUM);
    Gfx::text(g, Font::Small, Cc1101::pathName(), 160, 76, p.textDim, MC_DATUM);
    snprintf(b, sizeof(b), "%d dBm", rssi_);
    Gfx::text(g, Font::MediumBold, b, 12, 100, p.accent2, ML_DATUM);
    snprintf(b, sizeof(b), "peak %d", peak_);
    Gfx::text(g, Font::Small, b, 308, 100, p.textDim, MR_DATUM);
    Widgets::drawBar(g, 12, 112, 296, 8, (float)(rssi_ + 110) / 80.0f, p.accent);
    Widgets::drawLineGraph(g, 12, 124, 296, 28, hist_, kN, -110, -30, p.accent2);
    snprintf(b, sizeof(b), "Turn: step %s   Press: presets", kStepName[stepIdx_]);
    Widgets::drawHint(g, b);
  }

 private:
  static constexpr int kN = 80;
  int16_t hist_[kN] = {0};
  int rssi_ = -127, peak_ = -127, stepIdx_ = 0;
  uint32_t last_ = 0;
  bool init_ = false;
};

// ------------------------------------------ signal strength ------------------------------------------

class SignalStrength : public RadioScreen {
 public:
  const char* title() const override { return "Signal Strength"; }

 protected:
  void onEnter(AppContext& ctx) override {
    RadioScreen::onEnter(ctx);
    for (int i = 0; i < kN; i++) hist_[i] = -127;
  }
  void onKey(AppContext&, Key key) override {
    if (key == Key::Select) { peak_ = -127; return; }
    int cur = 0;
    for (int i = 0; i < kPresetCount; i++) if (fabsf(Cc1101::frequencyMHz() - kPresets[i].mhz) < 0.01f) cur = i;
    cur = (cur + (key == Key::Next ? 1 : kPresetCount - 1)) % kPresetCount;
    Cc1101::setFrequencyMHz(kPresets[cur].mhz);
    peak_ = -127;
  }
  bool tickRadio(AppContext&, uint32_t now) override {
    if (now - last_ < 60) return false;
    last_ = now;
    rssi_ = Cc1101::rssiDbm();
    if (rssi_ > peak_) peak_ = rssi_;
    for (int i = 0; i + 1 < kN; i++) hist_[i] = hist_[i + 1];
    hist_[kN - 1] = (int16_t)rssi_;
    return true;
  }
  void drawRadio(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    char b[40];
    snprintf(b, sizeof(b), "%d dBm", rssi_);
    Gfx::text(g, Font::Large, b, 12, 46, rssi_ > -70 ? p.ok : p.text, ML_DATUM);
    snprintf(b, sizeof(b), "%.2f MHz", (double)Cc1101::frequencyMHz());
    Gfx::text(g, Font::MediumBold, b, 308, 40, p.accent2, MR_DATUM);
    snprintf(b, sizeof(b), "peak %d dBm", peak_);
    Gfx::text(g, Font::Small, b, 308, 58, p.textDim, MR_DATUM);
    Widgets::drawLineGraph(g, 12, 72, 296, 80, hist_, kN, -110, -30, p.accent);
    Widgets::drawHint(g, "Turn: band preset   Press: reset peak");
  }

 private:
  static constexpr int kN = 100;
  int16_t hist_[kN];
  int rssi_ = -127, peak_ = -127;
  uint32_t last_ = 0;
};

// ----------------------------------------------- spectrum -----------------------------------------------

class Spectrum : public RadioScreen {
 public:
  const char* title() const override { return "Spectrum"; }
  ~Spectrum() override {
    if (ok_ && saved_ > 0) Cc1101::setFrequencyMHz(saved_);   // the sweep must not change the tuned frequency
  }

 protected:
  void onEnter(AppContext& ctx) override {
    RadioScreen::onEnter(ctx);
    saved_ = ok_ ? Cc1101::frequencyMHz() : 0.0f;
    reset();
  }
  void onKey(AppContext&, Key key) override {
    if (key == Key::Select || key == Key::Next) band_ = (band_ + 1) % 3;
    else if (key == Key::Prev) band_ = (band_ + 2) % 3;
    reset();
  }
  bool tickRadio(AppContext&, uint32_t now) override {
    if (now - last_ < 40) return false;
    last_ = now;
    const float lo = kBands[band_].lo, hi = kBands[band_].hi;
    for (int i = 0; i < kPts; i++) {
      const float f = lo + (hi - lo) * (float)i / (float)(kPts - 1);
      Cc1101::setFrequencyMHz(f);
      delayMicroseconds(500);
      cur_[i] = (int8_t)Cc1101::rssiDbm();
      if (cur_[i] > max_[i]) max_[i] = cur_[i];
    }
    return true;
  }
  void drawRadio(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    const int x0 = 12, y0 = 46, w = 296, h = 96;
    g.drawRect(x0, y0, w, h, p.line);
    int peak = 0;
    for (int i = 0; i < kPts; i++) {
      const int x = x0 + 1 + (i * (w - 2)) / kPts;
      const int bw = maxi(1, (w - 2) / kPts);
      const int bh = clampi(((int)cur_[i] + 110) * (h - 2) / 80, 0, h - 2);
      const int mh = clampi(((int)max_[i] + 110) * (h - 2) / 80, 0, h - 2);
      g.fillRect(x, y0 + h - 1 - bh, bw, bh, p.accent);
      g.drawFastHLine(x, y0 + h - 1 - mh, bw, p.accent2);
      if (max_[i] > max_[peak]) peak = i;
    }
    char b[56];
    const float pf = kBands[band_].lo + (kBands[band_].hi - kBands[band_].lo) * (float)peak / (float)(kPts - 1);
    snprintf(b, sizeof(b), "%.0f - %.0f MHz", (double)kBands[band_].lo, (double)kBands[band_].hi);
    Gfx::text(g, Font::SmallBold, b, 12, 34, p.text, ML_DATUM);
    snprintf(b, sizeof(b), "peak %.1f  %d dBm", (double)pf, (int)max_[peak]);
    Gfx::textFit(g, Font::Small, b, 308, 34, 160, p.textDim, MR_DATUM);
    Widgets::drawHint(g, "Turn or press: next band");
  }

 private:
  struct Band { float lo, hi; };
  static constexpr Band kBands[3] = {{300.0f, 348.0f}, {387.0f, 464.0f}, {779.0f, 928.0f}};
  static constexpr int kPts = 74;
  void reset() {
    for (int i = 0; i < kPts; i++) { cur_[i] = -110; max_[i] = -110; }
  }
  int8_t cur_[kPts], max_[kPts];
  float saved_ = 0.0f;
  int band_ = 1;
  uint32_t last_ = 0;
};
constexpr Spectrum::Band Spectrum::kBands[3];

// ----------------------------------------------- receive ------------------------------------------------

struct Frame {
  std::vector<uint16_t> pulses;
  uint32_t totalUs = 0;
};

class ReceiveMode;

class ReceiveMenu : public ListScreen {
 public:
  ReceiveMenu(ReceiveMode* rm) : ListScreen("Receive Options"), rm_(rm) {}

 protected:
  void rebuild(AppContext&) override;
  void onItem(AppContext& ctx, int i) override;

 private:
  ReceiveMode* rm_;
};

class ReceiveMode : public RadioScreen {
 public:
  const char* title() const override { return "Receive Mode"; }
  int gate_ = -80;
  std::vector<Frame> frames_;
  int noisyCount_ = 0;

  bool save(AppContext& ctx) {
    if (frames_.empty()) { ctx.nav->toast("No frame captured yet", ToastKind::Warn); return false; }
    const Frame& f = frames_.back();
    const Storage::Vol v = Storage::preferred();
    char path[64];
    for (int n = 1; n < 1000; n++) {
      snprintf(path, sizeof(path), "/NOU/subghz/capture_%03d.sub", n);
      if (!Storage::exists(v, path)) break;
    }
    std::string text = "Filetype: Flipper SubGhz RAW File\nVersion: 1\n";
    char line[96];
    snprintf(line, sizeof(line), "Frequency: %lu\nPreset: FuriHalSubGhzPresetOok650Async\nProtocol: RAW\n", (unsigned long)(Cc1101::frequencyMHz() * 1e6f + 0.5f));
    text += line;
    for (size_t i = 0; i < f.pulses.size(); i += 40) {
      text += "RAW_Data:";
      for (size_t k = i; k < f.pulses.size() && k < i + 40; k++) {
        snprintf(line, sizeof(line), " %s%u", (k % 2) ? "-" : "", (unsigned)f.pulses[k]);
        text += line;
      }
      text += "\n";
    }
    const bool ok = Storage::writeFile(v, path, text.data(), text.size());
    ctx.nav->toast(ok ? "Frame saved to /NOU/subghz" : "Could not save", ok ? ToastKind::Ok : ToastKind::Error);
    return ok;
  }

 protected:
  void onEnter(AppContext& ctx) override {
    RadioScreen::onEnter(ctx);
    cur_.clear();
  }
  void onResume(AppContext& ctx) override { RadioScreen::onResume(ctx); }
  void onKey(AppContext& ctx, Key key) override {
    if (key == Key::Select) ctx.nav->push(std::unique_ptr<Screen>(new ReceiveMenu(this)));
    else if (key == Key::Next) gate_ = mini(gate_ + 5, -50);
    else if (key == Key::Prev) gate_ = maxi(gate_ - 5, -100);
  }
  bool tickRadio(AppContext&, uint32_t now) override {
    bool changed = false;
    if (now - lastRssi_ >= 4) {
      lastRssi_ = now;
      rssi_ = Cc1101::rssiDbm();
      if (rssi_ >= gate_ && now >= noisyUntil_) {
        lastAbove_ = now;
        if (!Cc1101::captureIsOpen()) Cc1101::captureOpen();
      } else if (Cc1101::captureIsOpen() && (now - lastAbove_) > 60) {
        Cc1101::captureClose();
        finish();
        changed = true;
      }
    }
    if (Cc1101::captureIsOpen()) {
      uint16_t buf[64];
      const size_t n = Cc1101::captureRead(buf, 64);
      for (size_t i = 0; i < n; i++) {
        if (first_) { first_ = false; continue; }   // time since the gate opened, not a pulse
        if (buf[i] > 6000 && cur_.size() >= 12) finish();   // long silence ends a frame
        else if (cur_.size() < 600) cur_.push_back(buf[i]);
      }
      if (n) { lastPulse_ = now; changed = true; }
      if (Cc1101::captureOverflowed()) {   // noise flood: close the gate for a moment
        Cc1101::captureClose();
        noisyUntil_ = now + 400;
        noisyCount_++;
        cur_.clear();
        changed = true;
      }
      if (!cur_.empty() && (now - lastPulse_) > 40) { finish(); changed = true; }
    }
    if (now - lastDraw_ > 150) { lastDraw_ = now; changed = true; }
    return changed;
  }
  void drawRadio(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    char b[64];
    snprintf(b, sizeof(b), "%.2f MHz", (double)Cc1101::frequencyMHz());
    Gfx::text(g, Font::MediumBold, b, 12, 34, p.text, ML_DATUM);
    snprintf(b, sizeof(b), "%d dBm  gate %d", rssi_, gate_);
    Gfx::text(g, Font::Small, b, 308, 34, p.textDim, MR_DATUM);
    Widgets::drawBar(g, 12, 46, 296, 6, (float)(rssi_ + 110) / 80.0f, rssi_ >= gate_ ? p.ok : p.accent);
    const char* state = millis() < noisyUntil_ ? "Too noisy: raise the gate" : (Cc1101::captureIsOpen() ? "Receiving..." : "Listening");
    Gfx::text(g, Font::SmallBold, state, 12, 64, Cc1101::captureIsOpen() ? p.ok : p.textDim, ML_DATUM);
    if (frames_.empty()) {
      Gfx::text(g, Font::Small, "Waiting for a signal (e.g. a key fob).", 160, 108, p.textDim, MC_DATUM);
      Gfx::text(g, Font::Small, "Frames appear here; press to save one.", 160, 126, p.textDim, MC_DATUM);
    }
    int row = 0;
    for (int i = (int)frames_.size() - 1; i >= 0 && row < 4; i--, row++) {
      const Frame& f = frames_[(size_t)i];
      uint16_t mn = 65535, mx = 0;
      for (uint16_t v : f.pulses) { if (v < mn) mn = v; if (v > mx) mx = v; }
      snprintf(b, sizeof(b), "#%d  %u pulses  %lu ms", i + 1, (unsigned)f.pulses.size(), (unsigned long)(f.totalUs / 1000));
      Gfx::text(g, Font::SmallBold, b, 12, 86 + row * 18, p.text, ML_DATUM);
      snprintf(b, sizeof(b), "%u-%u us", (unsigned)mn, (unsigned)mx);
      Gfx::text(g, Font::Small, b, 308, 86 + row * 18, p.textDim, MR_DATUM);
    }
    Widgets::drawHint(g, "Turn: gate level   Press: options");
  }

 private:
  void finish() {
    first_ = true;
    if (cur_.size() >= 12) {
      Frame f;
      f.pulses = cur_;
      for (uint16_t v : cur_) f.totalUs += v;
      frames_.push_back(f);
      if (frames_.size() > 4) frames_.erase(frames_.begin());
    }
    cur_.clear();
  }
  std::vector<uint16_t> cur_;
  int rssi_ = -127;
  bool first_ = true;
  uint32_t lastRssi_ = 0, lastAbove_ = 0, lastPulse_ = 0, noisyUntil_ = 0, lastDraw_ = 0;
};

void ReceiveMenu::rebuild(AppContext&) {
  char b[24];
  clear();
  add("Save newest frame", "", 0);
  snprintf(b, sizeof(b), "%d dBm", rm_->gate_);
  add("Gate level", b, 1);
  add("Frequency...", "", 2, kLiChevron);
  add("Clear frames", "", 3, kLiDim);
}

void ReceiveMenu::onItem(AppContext& ctx, int i) {
  switch (at(i).tag) {
    case 0:
      rm_->save(ctx);
      ctx.nav->pop();
      return;
    case 1: rm_->gate_ = rm_->gate_ >= -60 ? -95 : rm_->gate_ + 5; break;
    case 2: {
      static int step = 0;
      ctx.nav->push(std::unique_ptr<Screen>(new PresetList(&step)));
      return;
    }
    case 3: rm_->frames_.clear(); break;
  }
  rebuildKeepSelection(ctx);
}

}  // namespace

std::unique_ptr<Screen> makeCc1101Info(AppContext&) { return std::unique_ptr<Screen>(new InfoScreen("CC1101 Information", infoProvider, 1000)); }
std::unique_ptr<Screen> makeFrequencyViewer(AppContext&) { return std::unique_ptr<Screen>(new FrequencyViewer()); }
std::unique_ptr<Screen> makeSignalStrength(AppContext&) { return std::unique_ptr<Screen>(new SignalStrength()); }
std::unique_ptr<Screen> makeSpectrum(AppContext&) { return std::unique_ptr<Screen>(new Spectrum()); }
std::unique_ptr<Screen> makeReceiveMode(AppContext&) { return std::unique_ptr<Screen>(new ReceiveMode()); }
