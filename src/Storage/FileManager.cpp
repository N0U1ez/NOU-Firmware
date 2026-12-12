#include "Storage/FileManager.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <algorithm>
#include <vector>

#include "Config.h"
#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Display/Display.h"
#include "Infrared/IrScreens.h"
#include "Storage/Storage.h"
#include "UI/Gfx.h"
#include "UI/Keyboard.h"
#include "UI/ListScreen.h"
#include "UI/Screens.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

using Gfx::Font;
using Storage::Vol;
using Widgets::ToastKind;

namespace {

struct Clip {
  bool has = false;
  bool move = false;
  Vol vol = Vol::Sd;
  char path[120] = "";
} gClip;

bool hasExt(const char* name, const char* ext) {
  const size_t n = strlen(name), e = strlen(ext);
  return n > e && strcasecmp(name + n - e, ext) == 0;
}

const char* leafOf(const char* path) {
  const char* s = strrchr(path, '/');
  return s ? s + 1 : path;
}

void parentOf(const char* path, char* out, size_t cap) {
  copyStr(out, cap, path);
  char* s = strrchr(out, '/');
  if (s && s != out) *s = '\0';
  else copyStr(out, cap, "/");
}

// ----------------------------------------- viewers ------------------------------------------

class TextViewer : public Screen {
 public:
  TextViewer(Vol v, const char* path, bool hex) : hex_(hex) {
    copyStr(name_, sizeof(name_), leafOf(path));
    buf_.resize(4096);
    const size_t n = Storage::readFile(v, path, buf_.data(), buf_.size());
    buf_.resize(n);
    if (!hex_) layout();
  }
  const char* title() const override { return name_; }
  void onInput(AppContext& ctx, Key key) override {
    const int total = hex_ ? (int)((buf_.size() + 7) / 8) : (int)lines_.size();
    const int maxTop = maxi(0, total - kRows);
    if (key == Key::Next) top_ = mini(top_ + 1, maxTop);
    else if (key == Key::Prev) top_ = maxi(top_ - 1, 0);
    else if (key == Key::Back || key == Key::Select) ctx.nav->pop();
    ctx.nav->invalidate();
  }
  void onDraw(AppContext& ctx) override {
    TFT_eSPI& g = ctx.display.g();
    const Theme::Palette& p = Theme::pal();
    if (buf_.empty()) {
      Gfx::text(g, Font::Small, "(empty or unreadable)", 160, 80, p.textDim, MC_DATUM);
      return;
    }
    for (int i = 0; i < kRows; i++) {
      const int y = Widgets::kContentY + 10 + i * 14;
      char line[64];
      if (hex_) {
        const size_t off = (size_t)(top_ + i) * 8;
        if (off >= buf_.size()) break;
        int n = snprintf(line, sizeof(line), "%04X ", (unsigned)off);
        char asc[9] = {0};
        for (size_t k = 0; k < 8; k++) {
          if (off + k < buf_.size()) {
            n += snprintf(line + n, sizeof(line) - (size_t)n, "%02X ", (uint8_t)buf_[off + k]);
            const uint8_t c = (uint8_t)buf_[off + k];
            asc[k] = c >= 32 && c < 127 ? (char)c : '.';
          } else {
            n += snprintf(line + n, sizeof(line) - (size_t)n, "   ");
          }
        }
        snprintf(line + n, sizeof(line) - (size_t)n, " %s", asc);
      } else {
        if (top_ + i >= (int)lines_.size()) break;
        const Span& s = lines_[(size_t)(top_ + i)];
        const size_t len = mini((int)s.len, 62);
        memcpy(line, buf_.data() + s.start, len);
        line[len] = '\0';
      }
      Gfx::text(g, Font::Small, line, 8, y, hex_ ? p.text : p.text, ML_DATUM);
    }
    const int total = hex_ ? (int)((buf_.size() + 7) / 8) : (int)lines_.size();
    Widgets::drawScrollbar(g, 313, Widgets::kContentY + 4, kRows * 14 + 6, total, kRows, (float)top_);
    if (buf_.size() >= 4096) Widgets::drawHint(g, "Showing the first 4 KB");
  }

 private:
  struct Span { uint16_t start; uint16_t len; };
  static constexpr int kRows = 9;
  void layout() {
    for (char& c : buf_) {
      if (c == '\t') c = ' ';
      else if (c != '\n' && ((uint8_t)c < 32 || (uint8_t)c > 126)) c = '.';
    }
    size_t start = 0;
    for (size_t i = 0; i <= buf_.size() && lines_.size() < 400; i++) {
      const bool end = i == buf_.size() || buf_[i] == '\n';
      if (!end && i - start < 46) continue;
      lines_.push_back({(uint16_t)start, (uint16_t)(i - start)});
      start = end ? i + 1 : i;
    }
  }
  char name_[28];
  bool hex_;
  std::vector<char> buf_;
  std::vector<Span> lines_;
  int top_ = 0;
};

// ----------------------------------------- file actions ------------------------------------------

class FileActions : public ListScreen {
 public:
  FileActions(Vol v, const char* path, uint32_t size) : ListScreen("File"), vol_(v), size_(size) {
    copyStr(path_, sizeof(path_), path);
  }

 protected:
  void rebuild(AppContext&) override {
    char sz[16];
    fmtBytes(sz, sizeof(sz), size_);
    const char* leaf = leafOf(path_);
    clear();
    add(leaf, sz, -1, (uint8_t)(kLiDisabled | kLiDim));
    add("View as text", "", 0, kLiChevron);
    add("View as hex", "", 1, kLiChevron);
    if (hasExt(leaf, ".ir")) add("Open as IR remote", "", 2, kLiChevron);
    if (hasExt(leaf, ".nth")) add("Install as theme", "", 3);
    add("Copy", "", 4);
    add("Move", "", 5);
    add("Rename", "", 6, kLiChevron);
    add("Delete", "", 7, kLiDim);
  }
  void onItem(AppContext& ctx, int i) override {
    const Vol v = vol_;
    char path[120];
    copyStr(path, sizeof(path), path_);
    switch (at(i).tag) {
      case 0: ctx.nav->push(std::unique_ptr<Screen>(new TextViewer(v, path, false))); break;
      case 1: ctx.nav->push(std::unique_ptr<Screen>(new TextViewer(v, path, true))); break;
      case 2: ctx.nav->push(makeIrRemoteFile((uint8_t)v, path)); break;
      case 3:
        ctx.nav->toast(Theme::installNthFile((uint8_t)v, path) ? "Theme installed: see Settings > Themes" : "Not a valid theme file",
                       Theme::customCount() ? ToastKind::Ok : ToastKind::Error, 2400);
        break;
      case 4:
      case 5:
        gClip.has = true;
        gClip.move = at(i).tag == 5;
        gClip.vol = v;
        copyStr(gClip.path, sizeof(gClip.path), path);
        ctx.nav->toast(gClip.move ? "Ready to move: open a folder and paste" : "Ready to copy: open a folder and paste", ToastKind::Info, 2400);
        ctx.nav->pop();
        break;
      case 6:
        ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen("Rename", leafOf(path), 38, false, [v, path](AppContext& c, bool ok, const char* t) {
          if (!ok || !t[0] || strchr(t, '/')) return;
          char dir[120], to[130];
          parentOf(path, dir, sizeof(dir));
          Storage::joinPath(to, sizeof(to), dir, t);
          const bool done = Storage::safePath(to) && Storage::fs(v).rename(path, to);
          c.nav->toast(done ? "Renamed" : "Rename failed", done ? ToastKind::Ok : ToastKind::Error);
          if (done) c.nav->pop();
        })));
        break;
      case 7:
        ctx.nav->push(std::unique_ptr<Screen>(new ConfirmDialog("Delete file", leafOf(path_), "Delete", [v, path](AppContext& c, bool ok) {
          if (!ok) return;
          const bool done = Storage::removeTree(v, path);
          c.nav->toast(done ? "Deleted" : "Delete failed", done ? ToastKind::Ok : ToastKind::Error);
          if (done) c.nav->pop();
        })));
        break;
    }
  }

 private:
  Vol vol_;
  uint32_t size_;
  char path_[120];
};

// ----------------------------------------- folder browser ------------------------------------------

class Browser;

class FolderMenu : public ListScreen {
 public:
  FolderMenu(Vol v, const char* dir) : ListScreen("This Folder"), vol_(v) { copyStr(dir_, sizeof(dir_), dir); }

 protected:
  void rebuild(AppContext&) override {
    clear();
    add("New folder", "", 0, kLiChevron);
    if (gClip.has) {
      char b[48];
      snprintf(b, sizeof(b), "Paste %.38s", leafOf(gClip.path));
      add(b, gClip.move ? "move" : "copy", 1);
    } else {
      add("Paste", "nothing copied", 1, kLiDisabled);
    }
    if (strcmp(dir_, "/") != 0) add("Delete this folder", "", 2, kLiDim);
  }
  void onItem(AppContext& ctx, int i) override {
    const Vol v = vol_;
    char dir[120];
    copyStr(dir, sizeof(dir), dir_);
    if (at(i).tag == 0) {
      ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen("Folder name", "", 30, false, [v, dir](AppContext& c, bool ok, const char* t) {
        if (!ok || !t[0] || strchr(t, '/')) return;
        char p[130];
        Storage::joinPath(p, sizeof(p), dir, t);
        const bool done = Storage::ensureDir(v, p);
        c.nav->toast(done ? "Folder created" : "Could not create folder", done ? ToastKind::Ok : ToastKind::Error);
        if (done) c.nav->pop();
      })));
    } else if (at(i).tag == 1) {
      ctx.nav->push(makeBusy("Paste", gClip.move ? "Moving..." : "Copying...", [v, dir](AppContext& c) {
        char to[130];
        Storage::joinPath(to, sizeof(to), dir, leafOf(gClip.path));
        bool ok;
        if (gClip.move && gClip.vol == v) ok = Storage::fs(v).rename(gClip.path, to);
        else {
          ok = Storage::copyFile(gClip.vol, gClip.path, v, to);
          if (ok && gClip.move) Storage::removeTree(gClip.vol, gClip.path);
        }
        if (ok) gClip.has = false;
        c.nav->toast(ok ? "Done" : "Failed (name taken or disk full?)", ok ? ToastKind::Ok : ToastKind::Error);
        c.nav->pop();
      }));
    } else if (at(i).tag == 2) {
      ctx.nav->push(std::unique_ptr<Screen>(new ConfirmDialog("Delete folder", "The folder and everything in it.", "Delete", [v, dir](AppContext& c, bool ok) {
        if (!ok) return;
        const bool done = Storage::removeTree(v, dir);
        c.nav->toast(done ? "Folder deleted" : "Delete failed", done ? ToastKind::Ok : ToastKind::Error);
        if (done) {
          c.nav->pop();   // this menu
          c.nav->pop();   // the (now missing) folder
        }
      })));
    }
  }

 private:
  Vol vol_;
  char dir_[120];
};

class Browser : public ListScreen {
 public:
  Browser(Vol v, const char* dir) : ListScreen("Files"), vol_(v) {
    copyStr(dir_, sizeof(dir_), dir);
    copyStr(title_, sizeof(title_), strcmp(dir, "/") == 0 ? Storage::volName(v) : leafOf(dir));
  }
  const char* title() const override { return title_; }

 protected:
  struct Entry {
    char name[40];
    bool dir;
    uint32_t size;
  };
  void rebuild(AppContext&) override {
    entries_.clear();
    clear();
    add("This folder...", "", -1, kLiChevron);
    if (!Storage::mounted(vol_)) {
      add("Storage not available", "", -2, kLiDisabled);
      return;
    }
    File d = Storage::fs(vol_).open(dir_, "r");
    if (d && d.isDirectory()) {
      File e = d.openNextFile();
      while (e && entries_.size() < 200) {
        Entry en;
        copyStr(en.name, sizeof(en.name), leafOf(e.name()));
        en.dir = e.isDirectory();
        en.size = en.dir ? 0 : (uint32_t)e.size();
        e.close();
        if (en.name[0]) entries_.push_back(en);
        e = d.openNextFile();
      }
      d.close();
    }
    std::sort(entries_.begin(), entries_.end(), [](const Entry& a, const Entry& b) {
      if (a.dir != b.dir) return a.dir;
      return strcasecmp(a.name, b.name) < 0;
    });
    for (size_t i = 0; i < entries_.size(); i++) {
      char v[16] = "";
      if (!entries_[i].dir) fmtBytes(v, sizeof(v), entries_[i].size);
      add(entries_[i].name, v, (int32_t)i, entries_[i].dir ? kLiChevron : 0);
    }
    if (entries_.empty()) add("(empty folder)", "", -2, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    const int tag = (int)at(i).tag;
    if (tag == -1) {
      ctx.nav->push(std::unique_ptr<Screen>(new FolderMenu(vol_, dir_)));
      return;
    }
    if (tag < 0) return;
    const Entry& e = entries_[(size_t)tag];
    char path[130];
    Storage::joinPath(path, sizeof(path), dir_, e.name);
    if (e.dir) ctx.nav->push(std::unique_ptr<Screen>(new Browser(vol_, path)));
    else ctx.nav->push(std::unique_ptr<Screen>(new FileActions(vol_, path, e.size)));
  }
  const char* hint() const override { return gClip.has ? "Clipboard ready: This folder > Paste" : nullptr; }

 private:
  Vol vol_;
  char dir_[120];
  char title_[28];
  std::vector<Entry> entries_;
};

// ----------------------------------------- volume chooser ------------------------------------------

class VolumeChooser : public ListScreen {
 public:
  VolumeChooser() : ListScreen("Browse Storage") {}

 protected:
  void rebuild(AppContext&) override {
    clear();
    for (int i = 0; i < Storage::kVolCount; i++) {
      const Vol v = (Vol)i;
      char total[16] = "not found";
      if (Storage::mounted(v)) fmtBytes(total, sizeof(total), Storage::totalBytes(v));
      add(Storage::volName(v), total, i, (uint8_t)(kLiChevron | (Storage::mounted(v) ? 0 : kLiDim)));
    }
  }
  void onItem(AppContext& ctx, int i) override {
    const Vol v = (Vol)at(i).tag;
    if (!Storage::mounted(v) && !(v == Vol::Sd && Storage::mountSd())) {
      ctx.nav->toast("No SD card found", ToastKind::Warn);
      return;
    }
    ctx.nav->push(std::unique_ptr<Screen>(new Browser(v, "/")));
  }
};

// ------------------------------------------ storage info ------------------------------------------

class StorageInfo : public ListScreen {
 public:
  StorageInfo() : ListScreen("Storage Information") {}

 protected:
  void rebuild(AppContext&) override {
    clear();
    for (int i = 0; i < Storage::kVolCount; i++) {
      const Vol v = (Vol)i;
      add(Storage::volName(v), "", -1, kLiHeader);
      if (!Storage::mounted(v)) {
        add("Status", "not available", -1, kLiDisabled);
        if (v == Vol::Sd) add("Mount the SD card", "", 10);
        continue;
      }
      char used[16], total[16], b[40];
      fmtBytes(used, sizeof(used), Storage::usedBytes(v));
      fmtBytes(total, sizeof(total), Storage::totalBytes(v));
      snprintf(b, sizeof(b), "%s / %s", used, total);
      add("Used", b, -1, kLiDisabled);
      if (v == Vol::Sd) add("Unmount (safe to remove)", "", 11);
      else add("Erase flash storage", "", 12, kLiDim);
    }
  }
  void onItem(AppContext& ctx, int i) override {
    switch (at(i).tag) {
      case 10: {
        const bool ok = Storage::mountSd();
        ctx.nav->toast(ok ? "SD card mounted" : "No SD card found", ok ? ToastKind::Ok : ToastKind::Warn);
        break;
      }
      case 11:
        Storage::unmountSd();
        ctx.nav->toast("SD card unmounted", ToastKind::Ok);
        break;
      case 12:
        ctx.nav->push(std::unique_ptr<Screen>(new ConfirmDialog("Erase flash", "All files in internal storage are lost.", "Erase", [](AppContext& c, bool ok) {
          if (!ok) return;
          c.nav->push(makeBusy("Erase", "Formatting flash...", [](AppContext& cc) {
            const bool done = Storage::formatFlash();
            cc.nav->toast(done ? "Flash storage erased" : "Format failed", done ? ToastKind::Ok : ToastKind::Error);
          }));
        })));
        return;
    }
    rebuildKeepSelection(ctx);
  }
};

}  // namespace

std::unique_ptr<Screen> makeFileBrowser(AppContext&) { return std::unique_ptr<Screen>(new VolumeChooser()); }
std::unique_ptr<Screen> makeStorageInfo(AppContext&) { return std::unique_ptr<Screen>(new StorageInfo()); }
