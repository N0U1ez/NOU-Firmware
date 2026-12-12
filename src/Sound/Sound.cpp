#include "Sound/Sound.h"

#include <Arduino.h>
#include <driver/i2s.h>
#include <math.h>

#include "Core/Board.h"
#include "Core/Util.h"
#include "Settings/Settings.h"

namespace Sound {
namespace {

constexpr uint32_t kRate = 16000;
bool gInstalled = false;
bool gClick = false;
int gAmp = 2500;   // peak of the square wave, 16-bit signed

void install() {
  if (gInstalled) return;
  i2s_config_t cfg = {};
  cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
  cfg.sample_rate = kRate;
  cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
  cfg.channel_format = I2S_CHANNEL_FMT_ONLY_LEFT;
  cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
  cfg.intr_alloc_flags = 0;
  cfg.dma_buf_count = 4;
  cfg.dma_buf_len = 128;
  cfg.use_apll = false;
  cfg.tx_desc_auto_clear = true;
  if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) return;
  i2s_pin_config_t pins = {};
  pins.mck_io_num = I2S_PIN_NO_CHANGE;
  pins.bck_io_num = Board::kSpkBclk;
  pins.ws_io_num = Board::kSpkLrck;
  pins.data_out_num = Board::kSpkDin;
  pins.data_in_num = I2S_PIN_NO_CHANGE;
  i2s_set_pin(I2S_NUM_0, &pins);
  gInstalled = true;
}

}  // namespace

bool enabled() { return gInstalled; }

void apply(const SettingsData& s) {
  gClick = s.soundClick != 0;
  gAmp = 900 + (int)s.soundVolume * 1700;   // 2600 / 4300 / 6000
  if (s.soundOn) install();
  else end();
}

void end() {
  if (!gInstalled) return;
  i2s_driver_uninstall(I2S_NUM_0);
  gInstalled = false;
}

void beep(uint16_t freqHz, uint16_t ms) {
  if (!gInstalled || freqHz < 50) return;
  if (ms > 400) ms = 400;
  int16_t buf[128];
  const uint32_t total = kRate * ms / 1000;
  const uint32_t period = kRate / freqHz ? kRate / freqHz : 1;
  uint32_t done = 0;
  while (done < total) {
    const uint32_t n = total - done < 128 ? total - done : 128;
    for (uint32_t i = 0; i < n; i++) {
      const uint32_t ph = (done + i) % period;
      int16_t v = ph < period / 2 ? (int16_t)gAmp : (int16_t)-gAmp;
      if (done + i < 40) v = (int16_t)(v * (int)(done + i) / 40);          // short fade in / out
      if (total - (done + i) < 40) v = (int16_t)(v * (int)(total - (done + i)) / 40);
      buf[i] = v;
    }
    size_t written = 0;
    i2s_write(I2S_NUM_0, buf, n * sizeof(int16_t), &written, 100 / portTICK_PERIOD_MS);
    done += n;
  }
  const int16_t silence[64] = {0};
  size_t w = 0;
  i2s_write(I2S_NUM_0, silence, sizeof(silence), &w, 20 / portTICK_PERIOD_MS);
}

void click() {
  if (gClick) beep(2400, 8);
}

void alarm() {
  for (int i = 0; i < 3; i++) {
    beep(1800, 90);
    delay(70);
  }
}

}  // namespace Sound
