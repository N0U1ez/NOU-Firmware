#include "Settings/Apply.h"

#include "Config.h"
#include "Core/ScreenManager.h"
#include "Display/Display.h"
#include "Led/Led.h"
#include "Settings/Settings.h"
#include "Sound/Sound.h"
#include "Storage/Storage.h"
#include "Time/TimeService.h"
#include "UI/Theme.h"

namespace SettingsApply {

void led(AppContext& ctx) { Leds::apply(ctx.settings.get(), Theme::pal().accent); }

void theme(AppContext& ctx) {
  const SettingsData& s = ctx.settings.get();
  Theme::applyByName(s.theme, s.customTheme, s.accent);
  led(ctx);
  if (ctx.nav) ctx.nav->invalidate();
}

void display(AppContext& ctx) {
  const SettingsData& s = ctx.settings.get();
  ctx.display.setFlipped(s.flip != 0);
  ctx.display.setBrightness(s.brightness);
  if (ctx.nav) ctx.nav->invalidate();
}

void sound(AppContext& ctx) { Sound::apply(ctx.settings.get()); }

void network(AppContext& ctx) {
  const SettingsData& s = ctx.settings.get();
  TimeSvc::configure(s.tz, s.ntp != 0);
}

void storage(AppContext& ctx) { Storage::setPreference(ctx.settings.get().storagePref); }

void all(AppContext& ctx) {
  theme(ctx);
  display(ctx);
  sound(ctx);
  network(ctx);
  storage(ctx);
}

}  // namespace SettingsApply
