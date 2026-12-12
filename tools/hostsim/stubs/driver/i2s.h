#pragma once
#include <stddef.h>
#include <stdint.h>
#include "../esp_system.h"
typedef int i2s_port_t;
#define I2S_NUM_0 0
#define I2S_PIN_NO_CHANGE (-1)
typedef int i2s_mode_t;
#define I2S_MODE_MASTER 1
#define I2S_MODE_TX 2
#define I2S_BITS_PER_SAMPLE_16BIT 16
#define I2S_CHANNEL_FMT_ONLY_LEFT 1
#define I2S_COMM_FORMAT_STAND_I2S 1
struct i2s_config_t { i2s_mode_t mode; uint32_t sample_rate; int bits_per_sample; int channel_format; int communication_format;
  int intr_alloc_flags; int dma_buf_count; int dma_buf_len; bool use_apll; bool tx_desc_auto_clear; };
struct i2s_pin_config_t { int mck_io_num, bck_io_num, ws_io_num, data_out_num, data_in_num; };
inline esp_err_t i2s_driver_install(i2s_port_t, const i2s_config_t*, int, void*) { return 0; }
inline esp_err_t i2s_set_pin(i2s_port_t, const i2s_pin_config_t*) { return 0; }
inline esp_err_t i2s_driver_uninstall(i2s_port_t) { return 0; }
inline esp_err_t i2s_write(i2s_port_t, const void*, size_t n, size_t* w, int) { if (w) *w = n; return 0; }
