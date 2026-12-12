// Tiny serial logger. Disable with -DNOU_LOG=0. Keep messages sparse: with the
// native USB CDC console a full TX buffer and no terminal attached can stall writes.
#pragma once
#include <Arduino.h>

#ifndef NOU_LOG
#define NOU_LOG 1
#endif

#if NOU_LOG
#define LOGI(tag, fmt, ...) Serial.printf("[%lu] I %s: " fmt "\n", (unsigned long)millis(), tag, ##__VA_ARGS__)
#define LOGW(tag, fmt, ...) Serial.printf("[%lu] W %s: " fmt "\n", (unsigned long)millis(), tag, ##__VA_ARGS__)
#define LOGE(tag, fmt, ...) Serial.printf("[%lu] E %s: " fmt "\n", (unsigned long)millis(), tag, ##__VA_ARGS__)
#else
#define LOGI(tag, fmt, ...) ((void)0)
#define LOGW(tag, fmt, ...) ((void)0)
#define LOGE(tag, fmt, ...) ((void)0)
#endif
