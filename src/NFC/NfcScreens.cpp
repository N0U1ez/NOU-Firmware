#include "NFC/NfcScreens.h"

#include <Arduino.h>
#include <stdio.h>
#include <string>
#include <string.h>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "NFC/Nfc.h"
#include "Storage/Storage.h"
#include "UI/Gfx.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;
using Widgets::ToastKind;

namespace {

void detectProvider(AppContext&, InfoRows& r) {
  const bool ok = Nfc::begin();
  r.add("PN532", "%s", ok ? "detected" : "NOT detected");
  if (ok) {
    const uint32_t f = Nfc::firmware();
    r.add("Firmware", "%u.%u", (unsigned)((f >> 16) & 0xFF), (unsigned)((f >> 8) & 0xFF));
    r.add("Chip", "PN5%02X", (unsigned)((f >> 24) & 0xFF));
  }
  r.add("Bus", "I2C 0x24");
  r.add("Frequency", "13.56 MHz");
  r.add("Supports", "ISO 14443A tags");
  r.add("Mode", "Read only");
  r.add("125 kHz tags", "not supported (hardware)");
}

// Polls for a tag and shows what it is. With dump = true, Select reads and saves the memory.
class TagScreen : public Screen {
 public:
  explicit TagScreen(bool reader) : reader_(reader) {}
  const char* title() const override { return reader_ ? "Tag Reader" : "Tag Information"; }
  bool keepAwake() const override { return true; }
  void onEnter(AppContext&) override { ok_ = Nfc::begin(); }
  void onResume(AppContext&) override { ok_ = Nfc::begin(); }
  void onInput(AppContext& ctx, Key key) override;
  bool onTick(AppContext& ctx, uint32_t now) override {
    if (!ok_ || now - last_ < 250) return false;
    last_ = now;
    Nfc::TagInfo t;
    const bool found = Nfc::poll(t, 60);
    if (found != have_ || (found && memcmp(t.uid, tag_.uid, sizeof(t.uid)) != 0)) {
      have_ = found;
      if (found) tag_ = t;
      return true;
    }
    return false;
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    if (!ok_) {
      Widgets::drawPanel(g, 20, 40, 280, 90);
      Gfx::text(g, Font::MediumBold, "PN532 not detected", 160, 70, p.warn, MC_DATUM);
      Gfx::text(g, Font::Small, "No answer on the I2C bus (address 0x24).", 160, 98, p.textDim, MC_DATUM);
      return;
    }
    if (!have_) {
      g.drawCircle(160, 78, 22, p.line);
      g.drawCircle(160, 78, 34, p.line);
      Gfx::text(g, Font::Medium, "Hold a tag to the antenna", 160, 128, p.text, MC_DATUM);
      Gfx::text(g, Font::Small, "13.56 MHz cards, key fobs and stickers", 160, 148, p.textDim, MC_DATUM);
      return;
    }
    char b[64];
    Nfc::uidText(tag_, b, sizeof(b));
    Widgets::drawPanel(g, 10, 30, 300, 120);
    Gfx::textFit(g, Font::MediumBold, tag_.type, 22, 48, 276, p.accent2, ML_DATUM);
    Gfx::text(g, Font::Small, "UID", 22, 74, p.textDim, ML_DATUM);
    Gfx::textFit(g, Font::SmallBold, b, 60, 74, 240, p.text, ML_DATUM);
    snprintf(b, sizeof(b), "%u-byte UID%s", (unsigned)tag_.uidLen, tag_.userBytes ? "" : "");
    Gfx::text(g, Font::Small, b, 22, 94, p.textDim, ML_DATUM);
    if (tag_.userBytes) {
      snprintf(b, sizeof(b), "%u bytes user memory", (unsigned)tag_.userBytes);
      Gfx::text(g, Font::Small, b, 22, 112, p.textDim, ML_DATUM);
    }
    if (tag_.ndef[0]) Gfx::textFit(g, Font::Small, tag_.ndef, 22, 132, 276, p.ok, ML_DATUM);
    else if (tag_.type2) Gfx::text(g, Font::Small, tag_.ndefFormatted ? "NDEF formatted, no record" : "Not NDEF formatted", 22, 132, p.textDim, ML_DATUM);
    Widgets::drawHint(g, reader_ ? "Press: read and save memory" : "Back: leave");
  }

 private:
  bool reader_;
  bool ok_ = false, have_ = false;
  Nfc::TagInfo tag_{};
  uint32_t last_ = 0;
};

class DumpViewer : public Screen {
 public:
  DumpViewer(const Nfc::TagInfo& t, std::string text, int lines) : tag_(t), text_(std::move(text)), lines_(lines) {
    size_t s = 0;
    for (size_t i = 0; i <= text_.size(); i++) {
      if (i == text_.size() || text_[i] == '\n') {
        if (i > s) starts_.push_back(s);
        s = i + 1;
      }
    }
  }
  const char* title() const override { return "Tag Dump"; }
  void onInput(AppContext& ctx, Key key) override {
    const int maxTop = maxi(0, (int)starts_.size() - kRows);
    if (key == Key::Next) top_ = mini(top_ + 1, maxTop);
    else if (key == Key::Prev) top_ = maxi(top_ - 1, 0);
    else if (key == Key::Select) save(ctx);
    else if (key == Key::Back) ctx.nav->pop();
    ctx.nav->invalidate();
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    for (int i = 0; i < kRows; i++) {
      const size_t idx = (size_t)(top_ + i);
      if (idx >= starts_.size()) break;
      const size_t s = starts_[idx];
      size_t e = text_.find('\n', s);
      if (e == std::string::npos) e = text_.size();
      char line[64];
      const size_t n = mini((int)(e - s), 62);
      memcpy(line, text_.data() + s, n);
      line[n] = '\0';
      Gfx::text(g, Font::Small, line, 8, Widgets::kContentY + 10 + i * 14, p.text, ML_DATUM);
    }
    Widgets::drawScrollbar(g, 313, Widgets::kContentY + 4, kRows * 14 + 6, (int)starts_.size(), kRows, (float)top_);
    Widgets::drawHint(g, "Turn: scroll   Press: save to /NOU/nfc");
  }

 private:
  void save(AppContext& ctx) {
    char uid[40], name[24], path[64];
    Nfc::uidText(tag_, uid, sizeof(uid));
    size_t n = 0;
    for (const char* c = uid; *c && n + 1 < sizeof(name); c++) if (*c != ' ') name[n++] = *c;
    name[n] = '\0';
    snprintf(path, sizeof(path), "/NOU/nfc/%s.txt", name[0] ? name : "tag");
    const bool ok = Storage::writeFile(Storage::preferred(), path, text_.data(), text_.size());
    ctx.nav->toast(ok ? "Dump saved to /NOU/nfc" : "Could not save", ok ? ToastKind::Ok : ToastKind::Error);
  }
  static constexpr int kRows = 9;
  Nfc::TagInfo tag_;
  std::string text_;
  int lines_;
  std::vector<size_t> starts_;
  int top_ = 0;
};

void TagScreen::onInput(AppContext& ctx, Key key) {
  if (key == Key::Back) {
    ctx.nav->pop();
  } else if (key == Key::Select && reader_ && ok_ && have_) {
    const Nfc::TagInfo t = tag_;
    ctx.nav->push(makeBusy("Reading tag", "Keep the tag on the antenna", [t](AppContext& c) {
      std::string text = "Filetype: NOU NFC dump (read only)\n";
      char line[120], uid[40];
      Nfc::uidText(t, uid, sizeof(uid));
      snprintf(line, sizeof(line), "UID: %s\nType: %s\n", uid, t.type);
      text += line;
      int lines = 3;
      if (t.type2) {
        static uint8_t pages[135][4];
        const int n = Nfc::dumpType2(pages, 135);
        for (int pg = 0; pg < n; pg += 2) {
          if (pg + 1 < n) snprintf(line, sizeof(line), "%03d: %02X %02X %02X %02X  %02X %02X %02X %02X\n", pg, pages[pg][0], pages[pg][1], pages[pg][2], pages[pg][3], pages[pg + 1][0], pages[pg + 1][1], pages[pg + 1][2], pages[pg + 1][3]);
          else snprintf(line, sizeof(line), "%03d: %02X %02X %02X %02X\n", pg, pages[pg][0], pages[pg][1], pages[pg][2], pages[pg][3]);
          text += line;
          lines++;
        }
        if (n == 0) text += "(no pages could be read)\n";
      } else if (t.uidLen == 4) {
        static Nfc::ClassicDump d;
        Nfc::dumpClassic(t, d);
        snprintf(line, sizeof(line), "Sectors read with the default key: %d of 16\n", d.sectorsOk);
        text += line;
        for (int b = 0; b < 64; b++) {
          if (d.read[b]) {
            snprintf(line, sizeof(line), "%02d: %02X%02X%02X%02X %02X%02X%02X%02X %02X%02X%02X%02X %02X%02X%02X%02X\n", b, d.block[b][0], d.block[b][1], d.block[b][2], d.block[b][3], d.block[b][4], d.block[b][5], d.block[b][6], d.block[b][7], d.block[b][8], d.block[b][9], d.block[b][10], d.block[b][11], d.block[b][12], d.block[b][13], d.block[b][14], d.block[b][15]);
          } else if (b % 4 == 0) {
            snprintf(line, sizeof(line), "%02d-%02d: locked (not the default key)\n", b, b + 3);
          } else {
            line[0] = '\0';
          }
          text += line;
          if (line[0]) lines++;
        }
      } else {
        text += "(memory dump not supported for this tag type)\n";
      }
      c.nav->push(std::unique_ptr<Screen>(new DumpViewer(t, text, lines)));
    }));
  }
}

}  // namespace

std::unique_ptr<Screen> makeNfcDetect(AppContext&) { return std::unique_ptr<Screen>(new InfoScreen("NFC Hardware", detectProvider, 1500)); }
std::unique_ptr<Screen> makeTagInfo(AppContext&) { return std::unique_ptr<Screen>(new TagScreen(false)); }
std::unique_ptr<Screen> makeTagReader(AppContext&) { return std::unique_ptr<Screen>(new TagScreen(true)); }
