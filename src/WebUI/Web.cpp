#include "WebUI/Web.h"

#include <Arduino.h>
#include <WebServer.h>
#include <esp_system.h>
#include <stdio.h>
#include <string.h>

#include "Core/Log.h"
#include "Core/PowerMgr.h"
#include "Core/Util.h"
#include "Core/Version.h"
#include "Core/Power.h"
#include "Settings/Apply.h"
#include "Settings/Settings.h"
#include "Storage/Storage.h"
#include "UI/Theme.h"
#include "WebUI/WebPage.h"
#include "Wireless/Wifi.h"

namespace Web {
namespace {

AppContext* gCtx = nullptr;
WebServer* gServer = nullptr;
bool gRunning = false;
bool gOnHotspot = false;
char gPin[8] = "";
char gToken[20] = "";
char gUrl[40] = "";
uint32_t gLastActivity = 0;
int gFails = 0;
uint32_t gLockUntil = 0;
File gUpload;
bool gUploadAllowed = false;

void randomHex(char* out, int n) {
  static const char kHex[] = "0123456789abcdef";
  for (int i = 0; i < n; i++) out[i] = kHex[esp_random() & 15];
  out[n] = '\0';
}

void makePin() {
  snprintf(gPin, sizeof(gPin), "%06u", (unsigned)(esp_random() % 1000000));
  gToken[0] = '\0';
  gFails = 0;
}

bool authorized() {
  gLastActivity = millis();
  if (!gToken[0]) return false;
  const String c = gServer->header("Cookie");
  const int i = c.indexOf("nou=");
  if (i < 0) return false;
  const String t = c.substring((unsigned)i + 4);
  return t.length() >= strlen(gToken) && strncmp(t.c_str(), gToken, strlen(gToken)) == 0;
}

bool guard() {
  if (authorized()) return true;
  gServer->send(401, "text/plain", "login required");
  return false;
}

// "sd" / "fl" -> volume; false when unknown or not mounted
bool volArg(Storage::Vol& v) {
  const String a = gServer->arg("vol");
  v = a == "fl" ? Storage::Vol::Flash : Storage::Vol::Sd;
  return (a == "sd" || a == "fl") && Storage::mounted(v);
}

bool pathArg(const char* name, char* out, size_t cap) {
  const String p = gServer->arg(name);
  if (p.length() == 0 || p.length() >= cap) return false;
  copyStr(out, cap, p.c_str());
  return Storage::safePath(out);
}

void jsonEscape(const char* in, char* out, size_t cap) {
  size_t n = 0;
  for (const char* c = in; *c && n + 3 < cap; c++) {
    if (*c == '"' || *c == '\\') out[n++] = '\\';
    if ((uint8_t)*c >= 32) out[n++] = *c;
  }
  out[n] = '\0';
}

void handleLogin() {
  gLastActivity = millis();
  if (millis() < gLockUntil) { gServer->send(429, "text/plain", "locked"); return; }
  if (strcmp(gServer->arg("pin").c_str(), gPin) == 0 && gPin[0]) {
    randomHex(gToken, 16);
    gFails = 0;
    char cookie[64];
    snprintf(cookie, sizeof(cookie), "nou=%s; Path=/; HttpOnly; SameSite=Strict", gToken);
    gServer->sendHeader("Set-Cookie", cookie);
    gServer->send(200, "text/plain", "ok");
    return;
  }
  if (++gFails >= 5) { gLockUntil = millis() + 60000; gFails = 0; }
  gServer->send(403, "text/plain", "wrong pin");
}

void handleStatus() {
  if (!guard()) return;
  char b[160];
  snprintf(b, sizeof(b), "{\"fw\":\"%s %s\",\"bat\":%d,\"heap\":%u}", NOU_FW_NAME, NOU_VERSION_STR, gCtx ? gCtx->power.percent() : -1, (unsigned)(ESP.getFreeHeap() / 1024));
  gServer->send(200, "application/json", b);
}

void handleList() {
  if (!guard()) return;
  Storage::Vol v;
  char path[128];
  if (!volArg(v) || !pathArg("path", path, sizeof(path))) { gServer->send(404, "text/plain", "n/a"); return; }
  File d = Storage::fs(v).open(path, "r");
  if (!d || !d.isDirectory()) { gServer->send(404, "text/plain", "not a folder"); return; }
  gServer->setContentLength(CONTENT_LENGTH_UNKNOWN);
  gServer->send(200, "application/json", "");
  gServer->sendContent("[");
  bool first = true;
  File e = d.openNextFile();
  int guardCount = 0;
  while (e && guardCount++ < 400) {
    const char* nm = e.name();
    const char* sl = strrchr(nm, '/');
    char esc[96], row[160];
    jsonEscape(sl ? sl + 1 : nm, esc, sizeof(esc));
    snprintf(row, sizeof(row), "%s{\"n\":\"%s\",\"d\":%d,\"s\":%u}", first ? "" : ",", esc, e.isDirectory() ? 1 : 0, (unsigned)e.size());
    first = false;
    e.close();
    gServer->sendContent(row);
    e = d.openNextFile();
  }
  d.close();
  gServer->sendContent("]");
  gServer->sendContent("");   // an empty chunk ends a chunked response
}

void handleGet() {
  if (!guard()) return;
  Storage::Vol v;
  char path[128];
  if (!volArg(v) || !pathArg("path", path, sizeof(path))) { gServer->send(404, "text/plain", "n/a"); return; }
  File f = Storage::fs(v).open(path, "r");
  if (!f || f.isDirectory()) { gServer->send(404, "text/plain", "not found"); return; }
  const char* sl = strrchr(path, '/');
  char disp[160];
  snprintf(disp, sizeof(disp), "attachment; filename=\"%s\"", sl ? sl + 1 : path);
  gServer->sendHeader("Content-Disposition", disp);
  gServer->streamFile(f, "application/octet-stream");
  f.close();
}

void handleUploadDone() {
  if (!guard()) return;
  gServer->send(200, "text/plain", "ok");
}

void handleUploadData() {
  HTTPUpload& u = gServer->upload();
  gLastActivity = millis();
  if (u.status == UPLOAD_FILE_START) {
    gUploadAllowed = false;
    if (gUpload) gUpload.close();
    Storage::Vol v;
    char dir[128];
    if (!authorized() || !volArg(v) || !pathArg("path", dir, sizeof(dir))) return;
    char name[64], full[200];
    size_t n = 0;
    const String fn = u.filename;
    const char* base = strrchr(fn.c_str(), '/');
    for (const char* c = base ? base + 1 : fn.c_str(); *c && n + 1 < sizeof(name); c++) {
      if ((uint8_t)*c >= 32 && *c != '\\' && *c != '/') name[n++] = *c;
    }
    name[n] = '\0';
    if (!name[0] || strstr(name, "..")) return;
    Storage::joinPath(full, sizeof(full), dir, name);
    if (!Storage::safePath(full)) return;
    Storage::ensureDir(v, dir);
    gUpload = Storage::fs(v).open(full, FILE_WRITE);
    gUploadAllowed = (bool)gUpload;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (gUploadAllowed && gUpload) gUpload.write(u.buf, u.currentSize);
  } else if (u.status == UPLOAD_FILE_END || u.status == UPLOAD_FILE_ABORTED) {
    if (gUpload) gUpload.close();
    gUploadAllowed = false;
  }
}

void handleMkdir() {
  if (!guard()) return;
  Storage::Vol v;
  char path[128];
  if (!volArg(v) || !pathArg("path", path, sizeof(path))) { gServer->send(400, "text/plain", "bad request"); return; }
  gServer->send(Storage::ensureDir(v, path) ? 200 : 500, "text/plain", "");
}

void handleRm() {
  if (!guard()) return;
  Storage::Vol v;
  char path[128];
  if (!volArg(v) || !pathArg("path", path, sizeof(path)) || !strcmp(path, "/")) { gServer->send(400, "text/plain", "bad request"); return; }
  gServer->send(Storage::removeTree(v, path) ? 200 : 500, "text/plain", "");
}

void handleMv() {
  if (!guard()) return;
  Storage::Vol v;
  char from[128], to[128];
  if (!volArg(v) || !pathArg("path", from, sizeof(from)) || !pathArg("to", to, sizeof(to))) { gServer->send(400, "text/plain", "bad request"); return; }
  gServer->send(Storage::fs(v).rename(from, to) ? 200 : 500, "text/plain", "");
}

void handleThemes() {
  if (!guard()) return;
  gServer->setContentLength(CONTENT_LENGTH_UNKNOWN);
  gServer->send(200, "application/json", "");
  gServer->sendContent("[");
  char row[64];
  for (uint8_t i = 0; i < Theme::kThemeCount; i++) {
    snprintf(row, sizeof(row), "%s\"%s\"", i ? "," : "", Theme::themeName(i));
    gServer->sendContent(row);
  }
  for (uint8_t i = 0; i < Theme::customCount(); i++) {
    char esc[48];
    jsonEscape(Theme::customName(i), esc, sizeof(esc));
    snprintf(row, sizeof(row), ",\"%s\"", esc);
    gServer->sendContent(row);
  }
  gServer->sendContent("]");
  gServer->sendContent("");   // an empty chunk ends a chunked response
}

void handleTheme() {
  if (!guard() || !gCtx) return;
  const int i = (int)gServer->arg("i").toInt();
  SettingsData& s = gCtx->settings.edit();
  if (i >= 0 && i < Theme::kThemeCount) {
    s.theme = (uint8_t)i;
    s.customTheme[0] = '\0';
  } else if (i >= Theme::kThemeCount && i - Theme::kThemeCount < Theme::customCount()) {
    copyStr(s.customTheme, sizeof(s.customTheme), Theme::customName((uint8_t)(i - Theme::kThemeCount)));
  } else {
    gServer->send(400, "text/plain", "bad theme");
    return;
  }
  SettingsApply::theme(*gCtx);
  gServer->send(200, "text/plain", "ok");
}

void handleLed() {
  if (!guard() || !gCtx) return;
  const int m = (int)gServer->arg("mode").toInt();
  if (m < 0 || m >= SettingsTables::kLedModeCount) { gServer->send(400, "text/plain", "bad mode"); return; }
  gCtx->settings.edit().ledMode = (uint8_t)m;
  SettingsApply::led(*gCtx);
  gServer->send(200, "text/plain", "ok");
}

void handlePower() {
  if (!guard()) return;
  const String a = gServer->arg("action");
  if (a != "restart" && a != "shutdown") { gServer->send(400, "text/plain", "bad action"); return; }
  gServer->send(200, "text/plain", "ok");
  delay(200);
  if (a == "restart") PowerMgr::restart();
  else PowerMgr::shutdown();
}

void handleRoot() {
  gLastActivity = millis();
  gServer->send_P(200, "text/html", kWebPage);
}

void handleNotFound() { gServer->send(404, "text/plain", "not found"); }

}  // namespace

void setContext(AppContext* ctx) { gCtx = ctx; }

bool running() { return gRunning; }
bool onHotspot() { return gOnHotspot; }
const char* pin() { return gPin; }
const char* url() { return gUrl; }
void newPin() { makePin(); }

bool recentlyActive(uint32_t now, uint32_t within) { return gRunning && (now - gLastActivity) < within; }

bool start() {
  if (gRunning) return true;
  if (!Wifi::connected()) {
    if (!Wifi::startHotspot()) return false;
    gOnHotspot = true;
    snprintf(gUrl, sizeof(gUrl), "http://%s/", Wifi::hotspotIp());
  } else {
    gOnHotspot = false;
    snprintf(gUrl, sizeof(gUrl), "http://%s/", Wifi::localIp());
  }
  makePin();
  gServer = new WebServer(80);
  static const char* kHeaders[] = {"Cookie"};   // the core wants a non-const array
  gServer->collectHeaders(kHeaders, 1);
  gServer->on("/", HTTP_GET, handleRoot);
  gServer->on("/login", HTTP_POST, handleLogin);
  gServer->on("/api/status", HTTP_GET, handleStatus);
  gServer->on("/api/list", HTTP_GET, handleList);
  gServer->on("/api/get", HTTP_GET, handleGet);
  gServer->on("/api/upload", HTTP_POST, handleUploadDone, handleUploadData);
  gServer->on("/api/mkdir", HTTP_POST, handleMkdir);
  gServer->on("/api/rm", HTTP_POST, handleRm);
  gServer->on("/api/mv", HTTP_POST, handleMv);
  gServer->on("/api/themes", HTTP_GET, handleThemes);
  gServer->on("/api/theme", HTTP_POST, handleTheme);
  gServer->on("/api/led", HTTP_POST, handleLed);
  gServer->on("/api/power", HTTP_POST, handlePower);
  gServer->onNotFound(handleNotFound);
  gServer->begin();
  gRunning = true;
  gLastActivity = millis();
  LOGI("web", "serving on %s", gUrl);
  return true;
}

void stop() {
  if (!gRunning) return;
  if (gUpload) gUpload.close();
  gServer->stop();
  delete gServer;
  gServer = nullptr;
  gRunning = false;
  gToken[0] = '\0';
  if (gOnHotspot) Wifi::stopHotspot();
  gOnHotspot = false;
}

void tick(uint32_t) {
  if (gRunning && gServer) gServer->handleClient();
}

}  // namespace Web
