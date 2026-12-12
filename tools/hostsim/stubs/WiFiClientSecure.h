#pragma once
#include "WiFi.h"
class WiFiClientSecure : public WiFiClient {
 public:
  void setCACertBundle(const uint8_t*) {}
  void setInsecure() {}
  void setTimeout(uint32_t) {}
};
