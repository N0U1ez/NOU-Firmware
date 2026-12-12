// Host-backed file system for the simulator: two directories play the SD card and the flash FS.
#pragma once
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <filesystem>
#include <memory>
#include <string>
#include "Arduino.h"
namespace hostsim {
inline std::string rootSd = "/tmp/nou_sim/sd";
inline std::string rootFlash = "/tmp/nou_sim/flash";
inline bool sdPresent = true;
}  // namespace hostsim
namespace fs {
class File {
 public:
  File() {}
  explicit operator bool() const { return valid_; }
  const char* name() const { return leaf_.c_str(); }
  bool isDirectory() const { return dir_; }
  size_t size() const { struct stat st; return ::stat(full_.c_str(), &st) == 0 ? (size_t)st.st_size : 0; }
  size_t read(uint8_t* b, size_t n) { return f_ ? fread(b, 1, n, f_.get()) : 0; }
  int read() { uint8_t c; return read(&c, 1) == 1 ? c : -1; }
  size_t write(const uint8_t* b, size_t n) { return f_ ? fwrite(b, 1, n, f_.get()) : 0; }
  size_t write(uint8_t c) { return write(&c, 1); }
  size_t print(const char* s) { return write((const uint8_t*)s, strlen(s)); }
  size_t printf(const char* fmt, ...) __attribute__((format(printf, 2, 3))) {
    char buf[600]; va_list ap; va_start(ap, fmt);
    const int n = vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    return n > 0 ? write((const uint8_t*)buf, (size_t)n) : 0;
  }
  bool seek(uint32_t pos) { return f_ && fseek(f_.get(), (long)pos, SEEK_SET) == 0; }
  void close() { f_.reset(); it_.reset(); valid_ = false; }
  time_t getLastWrite() { struct stat st; return ::stat(full_.c_str(), &st) == 0 ? st.st_mtime : 0; }
  File openNextFile() {
    if (!it_ || *it_ == std::filesystem::directory_iterator()) return File();
    const std::filesystem::path p = (*it_)->path();
    ++(*it_);
    File f; f.full_ = p.string(); f.leaf_ = p.filename().string(); f.dir_ = std::filesystem::is_directory(p); f.valid_ = true;
    if (!f.dir_) f.f_ = std::shared_ptr<FILE>(fopen(f.full_.c_str(), "rb"), [](FILE* x) { if (x) fclose(x); });
    return f;
  }
 private:
  friend class FS;
  bool valid_ = false, dir_ = false;
  std::string full_, leaf_;
  std::shared_ptr<FILE> f_;
  std::shared_ptr<std::filesystem::directory_iterator> it_;
};
class FS {
 public:
  explicit FS(std::string* root) : root_(root) {}
  File open(const char* path, const char* mode = "r", bool = false) {
    File f; f.full_ = *root_ + path;
    const char* sl = strrchr(path, '/'); f.leaf_ = sl && sl[1] ? sl + 1 : "/";
    if (!strcmp(mode, "r")) {
      std::error_code ec;
      if (std::filesystem::is_directory(f.full_, ec)) {
        f.dir_ = true; f.it_ = std::make_shared<std::filesystem::directory_iterator>(f.full_, ec); f.valid_ = !ec;
      } else {
        FILE* x = fopen(f.full_.c_str(), "rb"); f.valid_ = x != nullptr;
        if (x) f.f_ = std::shared_ptr<FILE>(x, [](FILE* y) { fclose(y); });
      }
    } else {
      FILE* x = fopen(f.full_.c_str(), !strcmp(mode, "a") ? "ab" : "wb"); f.valid_ = x != nullptr;
      if (x) f.f_ = std::shared_ptr<FILE>(x, [](FILE* y) { fclose(y); });
    }
    return f;
  }
  bool exists(const char* path) { return std::filesystem::exists(*root_ + path); }
  bool remove(const char* path) { std::error_code ec; return std::filesystem::remove(*root_ + path, ec); }
  bool rename(const char* a, const char* b) { std::error_code ec; std::filesystem::rename(*root_ + a, *root_ + b, ec); return !ec; }
  bool mkdir(const char* p) { std::error_code ec; return std::filesystem::create_directory(*root_ + p, ec); }
  bool rmdir(const char* p) { std::error_code ec; return std::filesystem::remove(*root_ + p, ec); }
 protected:
  std::string* root_;
};
}  // namespace fs
using fs::File;
