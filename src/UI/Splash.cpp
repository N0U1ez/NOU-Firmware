#include "UI/Splash.h"

#include <Arduino.h>
#include <math.h>

#include <string.h>

#include "Core/Log.h"
#include "Core/Util.h"
#include "Core/Version.h"
#include "Display/Display.h"
#include "UI/Gfx.h"
#include "UI/Logo.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"

namespace {
constexpr uint32_t kMinDurationMs = 950;   // total length of the splash animation
constexpr uint32_t kFadeInMs = 260;        // backlight ramp
constexpr uint32_t kLogoMs = 700;          // logo build-up
}  // namespace

Splash::Splash(Display& display, uint8_t totalSteps)
    : display_(display), total_(totalSteps ? totalSteps : 1) {}

void Splash::start(uint8_t targetBrightness) {
  brightness_ = targetBrightness;
  t0_ = millis();
  frame();
}

void Splash::setNote(const char* note) {
  strncpy(note_, note, sizeof(note_) - 1);
  note_[sizeof(note_) - 1] = '\0';
}

void Splash::advance(const char* finishedLabel) {
  if (done_ < total_) done_++;
  LOGI("boot", "step %u/%u done: %s", (unsigned)done_, (unsigned)total_, finishedLabel);
  frame();
}

void Splash::frame() {
  using Gfx::Font;
  TFT_eSPI& g = display_.g();
  const Theme::Palette& p = Theme::pal();
  const uint32_t t = millis() - t0_;
  const int cx = Widgets::kScreenW / 2;

  g.fillRect(0, 0, display_.width(), display_.height(), p.bg);

  const int reveal = clampi((int)((t * 1000UL) / kLogoMs), 0, 1000);
  Logo::draw(g, cx, 58, 44, reveal, p.bg);

  const float tText = clampf(((float)t - 380.0f) / 260.0f, 0.0f, 1.0f);
  const float tSub = clampf(((float)t - 560.0f) / 260.0f, 0.0f, 1.0f);
  Gfx::text(g, Font::MediumBold, "NOU FIRMWARE", cx, 106, Theme::lerp565(p.bg, p.text, (uint8_t)(tText * 255)),
            MC_DATUM);
  Gfx::text(g, Font::Small, "Developed by " NOU_AUTHOR, cx, 126,
            Theme::lerp565(p.bg, p.textDim, (uint8_t)(tSub * 255)), MC_DATUM);

  // Progress bar: follows the real boot steps, eased so it never jumps.
  const float stepFrac = (float)done_ / (float)total_;
  const float timeFrac = clampf((float)t / (float)kMinDurationMs, 0.0f, 1.0f);
  const float target = stepFrac < timeFrac ? stepFrac : timeFrac;  // never ahead of real boot work
  progress_ += (target - progress_) * 0.35f;
  if (target - progress_ < 0.004f) progress_ = target;
  const int bw = 150, bh = 4, bx = cx - bw / 2, by = 146;
  g.fillRect(bx, by, bw, bh, p.line);
  const int fw = (int)lroundf(progress_ * (float)bw);
  for (int i = 0; i < fw; i++) {
    g.drawFastVLine(bx + i, by, bh, Theme::lerp565(p.accent, p.accent2, (uint8_t)((i * 255) / bw)));
  }
  if (note_[0]) Gfx::text(g, Font::SmallBold, note_, cx, 160, p.warn, MC_DATUM);
  else Gfx::text(g, Font::Small, "v" NOU_VERSION_STR, cx, 160, Theme::lerp565(p.bg, p.textDim, (uint8_t)(tSub * 255)), MC_DATUM);

  display_.flush();

  const float fade = clampf((float)t / (float)kFadeInMs, 0.0f, 1.0f);
  display_.setBrightness((uint8_t)lroundf((float)brightness_ * fade));
}

void Splash::finish() {
  done_ = total_;
  while ((millis() - t0_) < kMinDurationMs || progress_ < 0.999f) {
    frame();
    delay(8);
  }
  display_.setBrightness(brightness_);
}
