#include "Store/StoreScreens.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <strings.h>
#include <vector>

#include "Core/ScreenManager.h"
#include "Core/Util.h"
#include "Storage/Storage.h"
#include "Store/Net.h"
#include "Store/Store.h"
#include "UI/Keyboard.h"
#include "UI/ListScreen.h"
#include "UI/Screens.h"
#include "UI/Widgets.h"
#include "Wireless/Wifi.h"
#include "Wireless/WirelessScreens.h"

using Store::Source;
using Widgets::ToastKind;

namespace {

char gMsg[200];

class RepoBrowser;

void openFolder(AppContext& ctx, const Source& src, const char* sub);

class RepoBrowser : public ListScreen {
 public:
  RepoBrowser(const Source& s, const char* sub, std::vector<Store::RepoEntry> entries)
      : ListScreen("Repository"), src_(s), entries_(std::move(entries)) {
    copyStr(sub_, sizeof(sub_), sub);
    const char* last = strrchr(sub, '/');
    copyStr(title_, sizeof(title_), sub[0] ? (last ? last + 1 : sub) : s.label);
  }
  const char* title() const override { return title_; }

 protected:
  void rebuild(AppContext&) override {
    clear();
    for (size_t i = 0; i < entries_.size(); i++) {
      char v[16] = "";
      if (!entries_[i].dir) fmtBytes(v, sizeof(v), entries_[i].size);
      add(entries_[i].name, v, (int32_t)i, entries_[i].dir ? kLiChevron : 0);
    }
    if (entries_.empty()) add("(empty)", "", -1, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    const int idx = (int)at(i).tag;
    if (idx < 0) return;
    const Store::RepoEntry e = entries_[(size_t)idx];
    char path[200];
    if (sub_[0]) snprintf(path, sizeof(path), "%s/%s", sub_, e.name);
    else if (src_.path[0]) snprintf(path, sizeof(path), "%s/%s", src_.path, e.name);
    else snprintf(path, sizeof(path), "%s", e.name);
    if (e.dir) {
      openFolder(ctx, src_, path);
      return;
    }
    const Source src = src_;
    char dirOnly[128];
    copyStr(dirOnly, sizeof(dirOnly), sub_[0] ? sub_ : src_.path);
    ctx.nav->push(makeBusy("Download", "Downloading...", [src, e, dirOnly](AppContext& c) {
      char saved[160];
      Store::Err err;
      int http = 0;
      if (Store::downloadFile(src, dirOnly, e.name, saved, sizeof(saved), err, &http)) {
        snprintf(gMsg, sizeof(gMsg), "Saved: %s", saved);
        c.nav->toast(gMsg, ToastKind::Ok, 3200);
      } else {
        c.nav->toast(Store::errText(err, http), ToastKind::Error, 3200);
      }
    }));
  }
  const char* hint() const override { return "Press a file to download it"; }

 private:
  Source src_;
  char sub_[128];
  char title_[28];
  std::vector<Store::RepoEntry> entries_;
};

void openFolder(AppContext& ctx, const Source& src, const char* sub) {
  char subCopy[128];
  copyStr(subCopy, sizeof(subCopy), sub);
  ctx.nav->push(makeBusy("App Store", "Loading folder...", [src, subCopy](AppContext& c) {
    static Store::RepoEntry list[150];
    Store::Err err;
    int http = 0;
    const int n = Store::listFolder(src, subCopy, list, 150, err, &http);
    if (n < 0) {
      c.nav->toast(Store::errText(err, http), ToastKind::Error, 3000);
      return;
    }
    std::vector<Store::RepoEntry> v(list, list + n);
    std::sort(v.begin(), v.end(), [](const Store::RepoEntry& a, const Store::RepoEntry& b) {
      if (a.dir != b.dir) return a.dir;
      return strcasecmp(a.name, b.name) < 0;
    });
    c.nav->push(std::unique_ptr<Screen>(new RepoBrowser(src, subCopy, std::move(v))));
  }));
}

class StoreRoot : public ListScreen {
 public:
  StoreRoot() : ListScreen("App Store") {}

 protected:
  void rebuild(AppContext&) override {
    const bool online = Wifi::connected();
    const uint8_t dis = online ? 0 : kLiDisabled;
    clear();
    if (!online) add("Connect to Wi-Fi first", "", 100, kLiChevron);
    add("Catalog", "", -1, kLiHeader);
    add(Store::irdbSource().label, "IR remotes", 0, (uint8_t)(kLiChevron | dis));
    nUser_ = Store::loadUserSources(user_, 6);
    for (int i = 0; i < nUser_; i++) add(user_[i].label, "GitHub", 10 + i, (uint8_t)(kLiChevron | dis));
    add("More", "", -1, kLiHeader);
    add("Download from a URL", "", 1, (uint8_t)(kLiChevron | dis));
    add("Add a GitHub source", "", 2, kLiChevron);
    char b[40];
    snprintf(b, sizeof(b), "%s, %s", Storage::volName(Storage::preferred()), Net::tlsVerified() ? "TLS verified" : "TLS NOT verified");
    add("Saves to", b, -1, kLiDisabled);
  }
  void onItem(AppContext& ctx, int i) override {
    const int tag = (int)at(i).tag;
    if (tag == 100) { ctx.nav->push(makeWifiConnectFlow(ctx)); return; }
    if (tag == 0) { openFolder(ctx, Store::irdbSource(), ""); return; }
    if (tag >= 10) { openFolder(ctx, user_[tag - 10], ""); return; }
    if (tag == 1) {
      ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen("https:// address", "https://", 110, false, [](AppContext& c, bool ok, const char* t) {
        if (!ok || strlen(t) < 12) return;
        static char url[120];
        copyStr(url, sizeof(url), t);
        c.nav->push(makeBusy("Download", "Downloading...", [](AppContext& cc) {
          char saved[120];
          Store::Err err;
          int http = 0;
          if (Store::downloadUrl(url, saved, sizeof(saved), err, &http)) {
            snprintf(gMsg, sizeof(gMsg), "Saved: %s", saved);
            cc.nav->toast(gMsg, ToastKind::Ok, 3200);
          } else {
            cc.nav->toast(Store::errText(err, http), ToastKind::Error, 3200);
          }
        }));
      })));
      return;
    }
    if (tag == 2) {
      ctx.nav->push(std::unique_ptr<Screen>(new TextInputScreen("owner/repo[/folder]", "", 80, false, [](AppContext& c, bool ok, const char* t) {
        if (!ok || !t[0]) return;
        const bool added = Store::addUserSource(t);
        c.nav->toast(added ? "Source added" : "Use the form owner/repo", added ? ToastKind::Ok : ToastKind::Error);
      })));
    }
  }
  const char* hint() const override { return "Public GitHub repositories only"; }

 private:
  Source user_[6];
  int nUser_ = 0;
};

}  // namespace

std::unique_ptr<Screen> makeAppStore(AppContext&) { return std::unique_ptr<Screen>(new StoreRoot()); }
