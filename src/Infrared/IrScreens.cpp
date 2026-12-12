#include "Infrared/IrScreens.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <algorithm>
#include <vector>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Infrared/FlipperIr.h"
#include "Infrared/Ir.h"
#include "Storage/Storage.h"
#include "UI/Gfx.h"
#include "UI/ListScreen.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;
using Storage::Vol;
using Widgets::ToastKind;

namespace {

void describe(const Ir::Frame& f, char* label, size_t cap) {
  if (f.proto >= 0 && f.bits) snprintf(label, cap, "%s 0x%llX", f.protoName, (unsigned long long)f.value);
  else snprintf(label, cap, "Unknown (%u pulses)", (unsigned)f.rawCount);
}

bool saveFrame(AppContext& ctx, const Ir::Frame& f) {
  const Vol v = Storage::preferred();
  const char* path = "/NOU/ir/Captured.ir";
  static char block[1600];
  char name[24];
  snprintf(name, sizeof(name), "Code_%lu", (unsigned long)(millis() / 1000));
  const size_t n = Ir::toFlipper(f, name, block, sizeof(block));
  if (n == 0) return false;
  bool ok;
  if (Storage::exists(v, path)) {
    File fl = Storage::fs(v).open(path, "a");
    ok = fl && fl.write((const uint8_t*)block, n) == n;
    if (fl) fl.close();
  } else {
    static const char kHead[] = "Filetype: IR signals file\nVersion: 1\n#\n";
    std::string all = std::string(kHead) + std::string(block, n);
    ok = Storage::writeFile(v, path, all.data(), all.size());
  }
  ctx.nav->toast(ok ? "Saved to /NOU/ir/Captured.ir" : "Could not save", ok ? ToastKind::Ok : ToastKind::Error);
  return ok;
}

// ----------------------------------------------- receiver ---------------------------------------------

class ReceiverScreen : public Screen {
 public:
  const char* title() const override { return "IR Receiver"; }
  bool keepAwake() const override { return true; }
  void onEnter(AppContext&) override { Ir::beginReceiver(); }
  void onResume(AppContext&) override { Ir::beginReceiver(); }
  void onInput(AppContext& ctx, Key key) override {
    if (key == Key::Back) {
      Ir::endReceiver();
      ctx.nav->pop();
    } else if (key == Key::Select) {
      if (Ir::historyCount() > 0) saveFrame(ctx, Ir::history(0));
      else ctx.nav->toast("Nothing received yet", ToastKind::Warn);
    } else if (key == Key::Prev) {
      Ir::clearHistory();
    }
    ctx.nav->invalidate();
  }
  bool onTick(AppContext&, uint32_t now) override {
    bool changed = false;
    while (Ir::poll()) changed = true;
    if (now - lastBeat_ > 400) { lastBeat_ = now; beat_ = !beat_; changed = true; }
    return changed;
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    g.fillCircle(18, 34, 4, beat_ ? p.ok : p.line);
    Gfx::text(g, Font::Small, "Listening on the IR receiver", 30, 34, p.textDim, ML_DATUM);
    if (Ir::historyCount() == 0) {
      Gfx::text(g, Font::Medium, "Point a remote at the device", 160, 90, p.text, MC_DATUM);
      Gfx::text(g, Font::Small, "and press a button", 160, 112, p.textDim, MC_DATUM);
    }
    for (int i = 0; i < Ir::historyCount() && i < 5; i++) {
      const Ir::Frame& f = Ir::history(i);
      char b[40];
      describe(f, b, sizeof(b));
      const int y = 56 + i * 20;
      Gfx::textFit(g, i == 0 ? Font::SmallBold : Font::Small, b, 12, y, 190, i == 0 ? p.accent2 : p.text, ML_DATUM);
      snprintf(b, sizeof(b), "%u bit", (unsigned)f.bits);
      Gfx::text(g, Font::Small, b, 308, y, p.textDim, MR_DATUM);
    }
    Widgets::drawHint(g, "Press: save newest   Turn left: clear");
  }

 private:
  bool beat_ = false;
  uint32_t lastBeat_ = 0;
};

// ----------------------------------------------- code viewer ------------------------------------------------

class CodeDetail : public ListScreen {
 public:
  explicit CodeDetail(const Ir::Frame& f) : ListScreen("IR Signal"), f_(f) {}

 protected:
  void rebuild(AppContext&) override {
    char b[32];
    clear();
    add("Protocol", f_.protoName, -1, kLiDisabled);
    snprintf(b, sizeof(b), "0x%llX", (unsigned long long)f_.value);
    add("Value", b, -1, kLiDisabled);
    snprintf(b, sizeof(b), "%u", (unsigned)f_.bits);
    add("Bits", b, -1, kLiDisabled);
    snprintf(b, sizeof(b), "0x%lX / 0x%lX", (unsigned long)f_.address, (unsigned long)f_.command);
    add("Address / command", b, -1, kLiDisabled);
    snprintf(b, sizeof(b), "%u", (unsigned)f_.rawCount);
    add("Raw pulses", b, -1, kLiDisabled);
    add("Send this code", "", 0);
    add("Save to Captured.ir", "", 1);
  }
  void onItem(AppContext& ctx, int i) override {
    if (at(i).tag == 0) {
      const bool ok = Ir::sendFrame(f_);
      ctx.nav->toast(ok ? "IR code sent" : "Cannot send this signal", ok ? ToastKind::Ok : ToastKind::Error);
    } else if (at(i).tag == 1) {
      saveFrame(ctx, f_);
    }
  }
  const char* hint() const override { return "Sending is one-shot, only on your press"; }

 private:
  Ir::Frame f_;
};

class CodeViewer : public ListScreen {
 public:
  CodeViewer() : ListScreen("IR Code Viewer") {}
  void onEnter(AppContext& ctx) override {
    Ir::beginReceiver();
    ListScreen::onEnter(ctx);
  }
  bool onTick(AppContext& ctx, uint32_t now) override {
    bool changed = ListScreen::onTick(ctx, now);
    while (Ir::poll()) {
      rebuildKeepSelection(ctx);
      changed = true;
    }
    return changed;
  }
  bool keepAwake() const override { return true; }

 protected:
  void onBack(AppContext& ctx) override {
    Ir::endReceiver();
    ListScreen::onBack(ctx);
  }
  void rebuild(AppContext&) override {
    clear();
    for (int i = 0; i < Ir::historyCount(); i++) {
      char b[40], v[16];
      describe(Ir::history(i), b, sizeof(b));
      snprintf(v, sizeof(v), "%u bit", (unsigned)Ir::history(i).bits);
      add(b, v, i, kLiChevron);
    }
    if (count() == 0) add("Waiting for a remote...", "", -1, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    if (at(i).tag < 0) return;
    ctx.nav->push(std::unique_ptr<Screen>(new CodeDetail(Ir::history((int)at(i).tag))));
  }
  const char* hint() const override { return "Point a remote at the device"; }
};

// ------------------------------------------- remote files -------------------------------------------------

class RemoteScreen : public ListScreen {
 public:
  RemoteScreen(Vol v, const char* path) : ListScreen("Remote"), vol_(v) {
    copyStr(path_, sizeof(path_), path);
    const char* s = strrchr(path, '/');
    copyStr(title_, sizeof(title_), s ? s + 1 : path);
    char* dot = strrchr(title_, '.');
    if (dot) *dot = '\0';
  }
  const char* title() const override { return title_; }

 protected:
  void rebuild(AppContext&) override {
    clear();
    sigs_.assign(80, FlipperIr::Signal());
    const int n = FlipperIr::list((uint8_t)vol_, path_, sigs_.data(), 80);
    if (n < 0) {
      add("Cannot read this file", "", -1, kLiDisabled);
      return;
    }
    sigs_.resize((size_t)n);
    for (int i = 0; i < n; i++) {
      const FlipperIr::Signal& s = sigs_[(size_t)i];
      add(s.name, s.sendable ? (s.raw ? "raw" : s.protocol) : "unsupported", i, s.sendable ? 0 : kLiDim);
    }
    if (n == 0) add("No signals in this file", "", -1, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    const int idx = (int)at(i).tag;
    if (idx < 0) return;
    if (!sigs_[(size_t)idx].sendable) {
      ctx.nav->toast("This protocol is not supported for sending", ToastKind::Warn, 2400);
      return;
    }
    const bool ok = FlipperIr::send((uint8_t)vol_, path_, idx);
    ctx.nav->toast(ok ? "IR code sent" : "Send failed", ok ? ToastKind::Ok : ToastKind::Error);
  }
  const char* hint() const override { return "Press a button name to send it once"; }

 private:
  Vol vol_;
  char path_[120];
  char title_[28];
  std::vector<FlipperIr::Signal> sigs_;
};

// ------------------------------------------- remote browser -------------------------------------------------

class IrBrowser : public ListScreen {
 public:
  IrBrowser(Vol v, const char* dir) : ListScreen("Remote Controls"), vol_(v) {
    copyStr(dir_, sizeof(dir_), dir);
    const char* s = strrchr(dir, '/');
    copyStr(title_, sizeof(title_), strcmp(dir, "/NOU/ir") == 0 ? "Remote Controls" : (s ? s + 1 : dir));
  }
  const char* title() const override { return title_; }

 protected:
  struct Entry { char name[40]; bool dir; };
  void rebuild(AppContext&) override {
    entries_.clear();
    clear();
    File d = Storage::fs(vol_).open(dir_, "r");
    if (d && d.isDirectory()) {
      File e = d.openNextFile();
      while (e && entries_.size() < 150) {
        Entry en;
        const char* nm = e.name();
        const char* sl = strrchr(nm, '/');
        copyStr(en.name, sizeof(en.name), sl ? sl + 1 : nm);
        en.dir = e.isDirectory();
        e.close();
        const size_t l = strlen(en.name);
        if (en.dir || (l > 3 && strcasecmp(en.name + l - 3, ".ir") == 0)) entries_.push_back(en);
        e = d.openNextFile();
      }
      d.close();
    }
    std::sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) {
      if (a.dir != b.dir) return a.dir;
      return strcasecmp(a.name, b.name) < 0;
    });
    for (size_t i = 0; i < entries_.size(); i++) add(entries_[i].name, entries_[i].dir ? "folder" : "", (int32_t)i, kLiChevron);
    if (entries_.empty()) add("No remotes here yet", "", -1, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    const int idx = (int)at(i).tag;
    if (idx < 0) return;
    char path[130];
    Storage::joinPath(path, sizeof(path), dir_, entries_[(size_t)idx].name);
    if (entries_[(size_t)idx].dir) ctx.nav->push(std::unique_ptr<Screen>(new IrBrowser(vol_, path)));
    else ctx.nav->push(std::unique_ptr<Screen>(new RemoteScreen(vol_, path)));
  }
  const char* hint() const override { return "Get remotes from App Store > Flipper-IRDB"; }

 private:
  Vol vol_;
  char dir_[120];
  char title_[28];
  std::vector<Entry> entries_;
};

class RemoteVolumes : public ListScreen {
 public:
  RemoteVolumes() : ListScreen("Remote Controls") {}

 protected:
  void rebuild(AppContext&) override {
    clear();
    for (int i = 0; i < Storage::kVolCount; i++) {
      const Vol v = (Vol)i;
      add(Storage::volName(v), Storage::mounted(v) ? "" : "not available", i, (uint8_t)(kLiChevron | (Storage::mounted(v) ? 0 : kLiDim)));
    }
  }
  void onItem(AppContext& ctx, int i) override {
    const Vol v = (Vol)at(i).tag;
    if (!Storage::mounted(v)) {
      ctx.nav->toast("Not available", ToastKind::Warn);
      return;
    }
    Storage::ensureDir(v, "/NOU/ir");
    ctx.nav->push(std::unique_ptr<Screen>(new IrBrowser(v, "/NOU/ir")));
  }
};

void protocolProvider(AppContext&, InfoRows& r) {
  r.add("Receive", "20+ protocols");
  r.add("Unknown codes", "kept as raw timings");
  r.add("Send NEC", "NEC and NECext");
  r.add("Send Samsung", "Samsung32");
  r.add("Send Sony", "SIRC 12 / 15 / 20");
  r.add("Send raw", "any raw signal");
  r.add("File format", "Flipper .ir (text)");
  r.add("Pins", "RX GPIO1, LED GPIO2");
}

}  // namespace

std::unique_ptr<Screen> makeIrReceiver(AppContext&) { return std::unique_ptr<Screen>(new ReceiverScreen()); }
std::unique_ptr<Screen> makeIrCodeViewer(AppContext&) { return std::unique_ptr<Screen>(new CodeViewer()); }
std::unique_ptr<Screen> makeIrRemotes(AppContext&) { return std::unique_ptr<Screen>(new RemoteVolumes()); }
std::unique_ptr<Screen> makeIrProtocols(AppContext&) { return std::unique_ptr<Screen>(new InfoScreen("IR Protocols", protocolProvider, 0)); }
std::unique_ptr<Screen> makeIrRemoteFile(uint8_t vol, const char* path) { return std::unique_ptr<Screen>(new RemoteScreen((Vol)vol, path)); }
