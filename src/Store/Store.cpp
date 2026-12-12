#include "Store/Store.h"

#include <Arduino.h>
#include <stdio.h>
#include <string.h>

#include "Core/Util.h"
#include "Storage/Storage.h"
#include "Store/Net.h"

namespace Store {
namespace {

constexpr size_t kMaxFileBytes = 4u * 1024u * 1024u;   // one download
constexpr size_t kMaxListBytes = 700u * 1024u;         // one directory listing

struct ListCtx {
  RepoEntry* out;
  int max;
  int count;
};

class ListSink : public Net::Sink {
 public:
  ListSink(ListCtx* c) : scan_(onEntry, c) {}
  bool write(const uint8_t* d, size_t n) override {
    scan_.feed((const char*)d, n);
    return true;
  }
  bool sawArray() const { return scan_.sawArray(); }

 private:
  static void onEntry(void* ctx, const RepoEntry& e) {
    ListCtx* c = (ListCtx*)ctx;
    if (c->count < c->max) c->out[c->count++] = e;
  }
  JsonScan scan_;
};

class FileSink : public Net::Sink {
 public:
  explicit FileSink(File f) : f_(f) {}
  bool write(const uint8_t* d, size_t n) override { return f_ && f_.write(d, n) == n; }
  void close() { if (f_) f_.close(); }

 private:
  File f_;
};

bool nameOk(const char* n) {
  if (!n[0] || strstr(n, "..") || strlen(n) > 60) return false;
  for (const char* c = n; *c; c++) {
    if ((uint8_t)*c < 32 || *c == '/' || *c == '\\') return false;
  }
  return true;
}

// percent-encodes everything except unreserved characters and '/'
void encodePath(const char* in, char* out, size_t cap) {
  static const char kHex[] = "0123456789ABCDEF";
  size_t n = 0;
  for (const char* c = in; *c && n + 4 < cap; c++) {
    const uint8_t u = (uint8_t)*c;
    const bool keep = (u >= '0' && u <= '9') || (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || u == '-' || u == '_' || u == '.' || u == '~' || u == '/';
    if (keep) {
      out[n++] = *c;
    } else {
      out[n++] = '%';
      out[n++] = kHex[u >> 4];
      out[n++] = kHex[u & 15];
    }
  }
  out[n] = '\0';
}

Err mapErr(Net::Result r) {
  switch (r) {
    case Net::Result::Ok: return Err::None;
    case Net::Result::NoWifi: return Err::NoWifi;
    case Net::Result::Http: return Err::Http;
    case Net::Result::TooLarge: return Err::TooLarge;
    case Net::Result::SinkFailed: return Err::Storage;
    default: return Err::Other;
  }
}

bool downloadTo(const char* url, Storage::Vol v, const char* path, Err& err, int* httpCode) {
  char dir[128];
  copyStr(dir, sizeof(dir), path);
  char* slash = strrchr(dir, '/');
  if (slash && slash != dir) {
    *slash = '\0';
    if (!Storage::ensureDir(v, dir)) { err = Err::Storage; return false; }
  }
  File f = Storage::fs(v).open(path, FILE_WRITE);
  if (!f) { err = Err::Storage; return false; }
  FileSink sink(f);
  const Net::Result r = Net::get(url, sink, kMaxFileBytes, httpCode);
  sink.close();
  if (r != Net::Result::Ok) {
    Storage::fs(v).remove(path);   // never leave a partial file behind
    err = mapErr(r);
    return false;
  }
  err = Err::None;
  return true;
}

}  // namespace

const char* errText(Err e, int code) {
  static char b[40];
  switch (e) {
    case Err::None: return "OK";
    case Err::NoWifi: return "Not connected to Wi-Fi";
    case Err::Http: snprintf(b, sizeof(b), "Server answered HTTP %d", code); return b;
    case Err::Parse: return "Unexpected answer from server";
    case Err::Storage: return "Could not write to storage";
    case Err::TooLarge: return "File is too large (4 MB max)";
    default: return "Download failed";
  }
}

const Source& irdbSource() {
  static const Source s = {"Flipper-IRDB", "Lucaslhm", "Flipper-IRDB", "", "/NOU/ir"};
  return s;
}

int loadUserSources(Source* out, int max) {
  static char text[1024];
  const Storage::Vol v = Storage::preferred();
  size_t n = Storage::readFile(v, "/NOU/store/sources.txt", text, sizeof(text) - 1);
  if (n == 0) {   // look on the other volume too
    const Storage::Vol o = v == Storage::Vol::Sd ? Storage::Vol::Flash : Storage::Vol::Sd;
    n = Storage::readFile(o, "/NOU/store/sources.txt", text, sizeof(text) - 1);
  }
  text[n] = '\0';
  int count = 0;
  char* line = text;
  while (*line && count < max) {
    char* eol = strchr(line, '\n');
    if (eol) *eol = '\0';
    char* s = line;
    while (*s == ' ' || *s == '\t' || *s == '\r') s++;
    char* e = s + strlen(s);
    while (e > s && (e[-1] == ' ' || e[-1] == '\r' || e[-1] == '\t')) *--e = '\0';
    if (*s && *s != '#') {
      Source src;
      memset(&src, 0, sizeof(src));
      char* a = strchr(s, '/');
      if (a) {
        *a++ = '\0';
        char* b = strchr(a, '/');
        if (b) *b++ = '\0';
        if (s[0] && a[0] && strlen(s) < sizeof(src.owner) && strlen(a) < sizeof(src.repo)) {
          copyStr(src.owner, sizeof(src.owner), s);
          copyStr(src.repo, sizeof(src.repo), a);
          if (b) copyStr(src.path, sizeof(src.path), b);
          snprintf(src.label, sizeof(src.label), "%.27s", src.repo);
          snprintf(src.destBase, sizeof(src.destBase), "/NOU/downloads/%.20s", src.repo);
          out[count++] = src;
        }
      }
    }
    if (!eol) break;
    line = eol + 1;
  }
  return count;
}

bool addUserSource(const char* spec) {
  if (!spec) return false;
  const char* slash = strchr(spec, '/');
  if (!slash || slash == spec || !slash[1] || strlen(spec) > 90) return false;
  for (const char* c = spec; *c; c++) {
    if ((uint8_t)*c <= 32 || *c == '\\' || *c == '"') return false;
  }
  static char text[1024];
  const Storage::Vol v = Storage::preferred();
  size_t n = Storage::readFile(v, "/NOU/store/sources.txt", text, sizeof(text) - 100);
  text[n] = '\0';
  if (n > 0 && text[n - 1] != '\n') text[n++] = '\n';
  n += (size_t)snprintf(text + n, sizeof(text) - n, "%s\n", spec);
  return Storage::writeFile(v, "/NOU/store/sources.txt", text, n);
}

int listFolder(const Source& s, const char* subPath, RepoEntry* out, int max, Err& err, int* httpCode) {
  char path[128], enc[160], url[300];
  if (subPath && subPath[0]) snprintf(path, sizeof(path), "%s", subPath);
  else snprintf(path, sizeof(path), "%s", s.path);
  encodePath(path, enc, sizeof(enc));
  snprintf(url, sizeof(url), "https://api.github.com/repos/%s/%s/contents/%s", s.owner, s.repo, enc);
  ListCtx ctx = {out, max, 0};
  ListSink sink(&ctx);
  const Net::Result r = Net::get(url, sink, kMaxListBytes, httpCode);
  if (r != Net::Result::Ok) {
    err = mapErr(r);
    return -1;
  }
  if (!sink.sawArray()) {
    err = Err::Parse;
    return -1;
  }
  err = Err::None;
  return ctx.count;
}

bool downloadFile(const Source& s, const char* subPath, const char* name, char* savedPath, size_t cap, Err& err, int* httpCode) {
  if (!nameOk(name)) { err = Err::Other; return false; }
  const Storage::Vol v = Storage::preferred();
  char rel[160], enc[200], url[360];
  if (subPath && subPath[0]) snprintf(rel, sizeof(rel), "%s/%s", subPath, name);
  else snprintf(rel, sizeof(rel), "%s", name);
  encodePath(rel, enc, sizeof(enc));
  snprintf(url, sizeof(url), "https://raw.githubusercontent.com/%s/%s/HEAD/%s", s.owner, s.repo, enc);
  // the folder structure of the repository is kept below the destination base
  char dest[200];
  const char* relInDest = rel;
  if (s.path[0] && strncmp(rel, s.path, strlen(s.path)) == 0) {
    relInDest = rel + strlen(s.path);
    if (*relInDest == '/') relInDest++;
  }
  snprintf(dest, sizeof(dest), "%s/%s", s.destBase, relInDest);
  if (!Storage::safePath(dest)) { err = Err::Other; return false; }
  if (!downloadTo(url, v, dest, err, httpCode)) return false;
  copyStr(savedPath, cap, dest);
  return true;
}

bool downloadUrl(const char* url, char* savedPath, size_t cap, Err& err, int* httpCode) {
  if (!url || strncmp(url, "https://", 8) != 0) { err = Err::Other; return false; }
  const char* last = strrchr(url, '/');
  char name[48];
  copyStr(name, sizeof(name), last && last[1] ? last + 1 : "download.bin");
  char* q = strpbrk(name, "?#");
  if (q) *q = '\0';
  if (!nameOk(name)) copyStr(name, sizeof(name), "download.bin");
  char dest[100];
  snprintf(dest, sizeof(dest), "/NOU/downloads/%s", name);
  const Storage::Vol v = Storage::preferred();
  if (!downloadTo(url, v, dest, err, httpCode)) return false;
  copyStr(savedPath, cap, dest);
  return true;
}

}  // namespace Store
