// Compile-only stand-in: the handlers are exercised on the real device.
#pragma once
#include <functional>
#include <string>
#include "Arduino.h"
#include "FS.h"
enum HTTPMethod { HTTP_ANY, HTTP_GET, HTTP_POST };
enum HTTPUploadStatus { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
#define CONTENT_LENGTH_UNKNOWN ((size_t)-1)
struct HTTPUpload { HTTPUploadStatus status; String filename; String name; String type; size_t totalSize; size_t currentSize; uint8_t buf[1436]; };
class WebServer {
 public:
  typedef std::function<void(void)> THandlerFunction;
  explicit WebServer(int) {}
  void on(const char*, HTTPMethod, THandlerFunction, THandlerFunction = nullptr) {}
  void onNotFound(THandlerFunction) {}
  void collectHeaders(const char* headerKeys[], size_t) {}
  void begin() {}
  void stop() {}
  void handleClient() {}
  String arg(const char*) { return String(); }
  bool hasArg(const char*) { return false; }
  String header(const char*) { return String(); }
  void send(int, const char*, const String&) {}
  void send_P(int, const char*, const char*) {}
  void sendHeader(const char*, const char*) {}
  void setContentLength(size_t) {}
  void sendContent(const String&) {}
  template <typename T> size_t streamFile(T&, const char*) { return 0; }
  HTTPUpload& upload() { return up_; }
 private:
  HTTPUpload up_;
};
