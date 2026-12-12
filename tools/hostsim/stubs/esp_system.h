#pragma once
#include <stdint.h>
#include <stdlib.h>
typedef int esp_err_t;
#define ESP_OK 0
typedef enum { ESP_RST_UNKNOWN, ESP_RST_POWERON, ESP_RST_EXT, ESP_RST_SW, ESP_RST_PANIC, ESP_RST_INT_WDT,
               ESP_RST_TASK_WDT, ESP_RST_WDT, ESP_RST_DEEPSLEEP, ESP_RST_BROWNOUT } esp_reset_reason_t;
typedef enum { ESP_MAC_WIFI_STA = 0, ESP_MAC_WIFI_SOFTAP = 1, ESP_MAC_BT = 2 } esp_mac_type_t;
namespace hostsim { inline esp_reset_reason_t resetReason = ESP_RST_POWERON; }
inline esp_reset_reason_t esp_reset_reason() { return hostsim::resetReason; }
inline esp_err_t esp_read_mac(uint8_t* mac, esp_mac_type_t) {
  const uint8_t m[6] = {0x34, 0x85, 0x18, 0xAB, 0xCD, 0xEF};
  for (int i = 0; i < 6; i++) mac[i] = m[i];
  return 0;
}
inline uint32_t esp_random() { return (uint32_t)rand() * 2654435761u; }
