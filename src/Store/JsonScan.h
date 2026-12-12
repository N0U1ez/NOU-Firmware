// Streaming scanner for GitHub "contents" listings: a JSON array of objects. Only name, type and
// size are extracted (constant memory), so even a directory with hundreds of entries is fine.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace Store {

struct RepoEntry {
  char name[48];
  bool dir;
  uint32_t size;
};

class JsonScan {
 public:
  using Emit = void (*)(void* ctx, const RepoEntry& e);
  JsonScan(Emit emit, void* ctx) : emit_(emit), ctx_(ctx) { resetEntry(); }

  void feed(const char* data, size_t len) {
    for (size_t i = 0; i < len; i++) step(data[i]);
  }
  bool sawArray() const { return sawArray_; }

 private:
  void resetEntry() {
    memset(&e_, 0, sizeof(e_));
    isDirType_ = false;
  }
  void endString() {
    str_[sl_] = '\0';
    if (depth_ == 2) {
      if (state_ == 0) {                      // a key
        copyKey();
      } else {                                // a string value
        if (!strcmp(key_, "name")) { strncpy(e_.name, str_, sizeof(e_.name) - 1); e_.name[sizeof(e_.name) - 1] = '\0'; }
        else if (!strcmp(key_, "type")) e_.dir = !strcmp(str_, "dir");
        key_[0] = '\0';
      }
    }
    inStr_ = false;
  }
  void copyKey() {
    strncpy(key_, str_, sizeof(key_) - 1);
    key_[sizeof(key_) - 1] = '\0';
  }
  void endNumber() {
    if (inNum_ && depth_ == 2 && !strcmp(key_, "size")) e_.size = num_;
    inNum_ = false;
    num_ = 0;
  }
  void step(char c) {
    if (inStr_) {
      if (uSkip_ > 0) {          // the four hex digits of a \uXXXX escape
        uSkip_--;
      } else if (esc_) {
        esc_ = false;
        if (c == 'u') uSkip_ = 4;
        if (sl_ < sizeof(str_) - 1) str_[sl_++] = c == 'u' ? '?' : c;
      } else if (c == '\\') {
        esc_ = true;
      } else if (c == '"') {
        endString();
      } else if (sl_ < sizeof(str_) - 1) {
        str_[sl_++] = c;
      }
      return;
    }
    if (inNum_ && !(c >= '0' && c <= '9')) endNumber();
    switch (c) {
      case '"': inStr_ = true; sl_ = 0; break;
      case '[': depth_++; if (depth_ == 1) sawArray_ = true; state_ = 0; break;
      case '{': depth_++; state_ = 0; if (depth_ == 2) resetEntry(); key_[0] = '\0'; break;
      case '}':
        if (depth_ == 2 && e_.name[0] && emit_) emit_(ctx_, e_);
        if (depth_ > 0) depth_--;
        break;
      case ']': if (depth_ > 0) depth_--; break;
      case ':': state_ = 1; break;
      case ',': state_ = 0; break;
      default:
        if (c >= '0' && c <= '9' && state_ == 1) {
          if (!inNum_) { inNum_ = true; num_ = 0; }
          num_ = num_ * 10 + (uint32_t)(c - '0');
        }
        break;
    }
  }

  Emit emit_;
  void* ctx_;
  RepoEntry e_;
  bool isDirType_ = false;
  int depth_ = 0;
  int state_ = 0;   // 0 = expecting a key, 1 = expecting a value
  bool inStr_ = false, esc_ = false, inNum_ = false, sawArray_ = false;
  int uSkip_ = 0;
  char str_[96];
  size_t sl_ = 0;
  char key_[24] = "";
  uint32_t num_ = 0;
};

}  // namespace Store
