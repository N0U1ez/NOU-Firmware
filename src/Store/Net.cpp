#include "Store/Net.h"

#include <Arduino.h>
#include <HTTPClient.h>
#include <Stream.h>
#include <WiFiClientSecure.h>
#include <stdio.h>
#include <string.h>

#include "Core/Log.h"
#include "Core/Watchdog.h"
#include "Wireless/Wifi.h"

#if NOU_TLS_BUNDLE
// Mozilla root certificates embedded by the ESP32 Arduino core (when its build includes them).
extern const uint8_t kCertBundle[] asm("_binary_x509_crt_bundle_start") __attribute__((weak));
#endif

namespace Net {
namespace {

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Waddress"
bool bundleAvailable() {
#if NOU_TLS_BUNDLE
  return &kCertBundle[0] != nullptr;   // weak symbol: null when the core was built without the bundle
#else
  return false;
#endif
}
#pragma GCC diagnostic pop

class SinkStream : public Stream {
 public:
  SinkStream(Sink& s, size_t limit) : sink_(s), limit_(limit) {}
  size_t write(uint8_t b) override { return write(&b, 1); }
  size_t write(const uint8_t* data, size_t len) override {
    Watchdog::feed();   // a slow download may take longer than the watchdog period
    if (total_ + len > limit_) { tooLarge = true; return 0; }
    if (!sink_.write(data, len)) { sinkFailed = true; return 0; }
    total_ += len;
    return len;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
  bool tooLarge = false;
  bool sinkFailed = false;
  size_t total() const { return total_; }

 private:
  Sink& sink_;
  size_t limit_;
  size_t total_ = 0;
};

}  // namespace

bool tlsVerified() { return bundleAvailable(); }

const char* resultText(Result r, int code) {
  static char b[40];
  switch (r) {
    case Result::Ok: return "OK";
    case Result::NoWifi: return "Not connected to Wi-Fi";
    case Result::BadUrl: return "Only https:// addresses work";
    case Result::Http: snprintf(b, sizeof(b), "Server answered HTTP %d", code); return b;
    case Result::Connect: return "Could not connect";
    case Result::TooLarge: return "File is too large";
    case Result::SinkFailed: return "Could not write the file";
  }
  return "Error";
}

Result get(const char* url, Sink& sink, size_t maxBytes, int* httpCode) {
  if (httpCode) *httpCode = 0;
  if (!Wifi::connected()) return Result::NoWifi;
  if (!url || strncmp(url, "https://", 8) != 0) return Result::BadUrl;
  WiFiClientSecure client;
#if NOU_TLS_BUNDLE
  if (bundleAvailable()) client.setCACertBundle(kCertBundle);
  else client.setInsecure();
#else
  client.setInsecure();   // no certificate bundle in this build: the server is NOT verified
#endif
  client.setTimeout(12);
  HTTPClient http;
  http.setReuse(false);
  http.setUserAgent("NOU-Firmware/0.2");
  http.setTimeout(12000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(client, url)) return Result::Connect;
  http.addHeader("Accept", "*/*");
  const int code = http.GET();
  if (httpCode) *httpCode = code;
  if (code <= 0) { http.end(); return Result::Connect; }
  if (code != 200) { http.end(); return Result::Http; }
  const int len = http.getSize();
  if (len > 0 && (size_t)len > maxBytes) { http.end(); return Result::TooLarge; }
  SinkStream out(sink, maxBytes);
  const int got = http.writeToStream(&out);
  http.end();
  if (out.tooLarge) return Result::TooLarge;
  if (out.sinkFailed) return Result::SinkFailed;
  if (got < 0) return Result::Connect;
  return Result::Ok;
}

}  // namespace Net
