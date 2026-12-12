// Simulated GitHub: contents API -> small listing, raw.githubusercontent.com -> a short .ir file (100-byte chunks).
#pragma once
#include <string.h>
#include <string>
#include "Stream.h"
#include "WiFiClientSecure.h"
enum followRedirects_t { HTTPC_DISABLE_FOLLOW_REDIRECTS, HTTPC_STRICT_FOLLOW_REDIRECTS, HTTPC_FORCE_FOLLOW_REDIRECTS };
class HTTPClient {
 public:
  void setReuse(bool) {}
  void setUserAgent(const char*) {}
  void setTimeout(uint16_t) {}
  void setFollowRedirects(followRedirects_t) {}
  bool begin(WiFiClient&, const char* url) { url_ = url; return true; }
  void addHeader(const char*, const char*) {}
  int GET() { return url_.find("nope") != std::string::npos ? 404 : 200; }
  int getSize() { return -1; }
  int writeToStream(Stream* s) {
    const std::string body = url_.find("api.github.com") != std::string::npos ? listing() : file();
    for (size_t i = 0; i < body.size(); i += 100) {
      const size_t n = body.size() - i < 100 ? body.size() - i : 100;
      if (s->write((const uint8_t*)body.data() + i, n) != n) return -1;
    }
    return (int)body.size();
  }
  void end() {}
 private:
  static std::string listing() {
    return "[{\"name\":\"Samsung\",\"path\":\"TVs/Samsung\",\"sha\":\"a1\",\"size\":0,\"url\":\"https://api.github.com/x\",\"html_url\":\"h\",\"git_url\":\"g\",\"download_url\":null,\"type\":\"dir\",\"_links\":{\"self\":\"s\",\"git\":\"g\",\"html\":\"h\"}},"
           "{\"name\":\"LG\",\"path\":\"TVs/LG\",\"sha\":\"a2\",\"size\":0,\"url\":\"u\",\"html_url\":\"h\",\"git_url\":\"g\",\"download_url\":null,\"type\":\"dir\",\"_links\":{\"self\":\"s\",\"git\":\"g\",\"html\":\"h\"}},"
           "{\"name\":\"Generic_Power.ir\",\"path\":\"TVs/Generic_Power.ir\",\"sha\":\"b1\",\"size\":1432,\"url\":\"u\",\"html_url\":\"h\",\"git_url\":\"g\",\"download_url\":\"https://raw.githubusercontent.com/x\",\"type\":\"file\",\"_links\":{\"self\":\"s\",\"git\":\"g\",\"html\":\"h\"}},"
           "{\"name\":\"Hisense_32.ir\",\"path\":\"TVs/Hisense_32.ir\",\"sha\":\"b2\",\"size\":5120,\"url\":\"u\",\"html_url\":\"h\",\"git_url\":\"g\",\"download_url\":\"d\",\"type\":\"file\",\"_links\":{\"self\":\"s\",\"git\":\"g\",\"html\":\"h\"}}]";
  }
  static std::string file() {
    return "Filetype: IR signals file\nVersion: 1\n#\nname: Power\ntype: parsed\nprotocol: NEC\naddress: 04 00 00 00\ncommand: 08 00 00 00\n#\n"
           "name: Vol_up\ntype: parsed\nprotocol: Samsung32\naddress: 07 00 00 00\ncommand: 07 00 00 00\n#\n";
  }
  std::string url_;
};
