// Boot splash: NOU logo build-up, product name, progress bar driven by real boot steps.
#pragma once
#include <stdint.h>

class Display;

class Splash {
 public:
  // totalSteps = number of boot steps that will be reported through advance().
  Splash(Display& display, uint8_t totalSteps);

  void start(uint8_t targetBrightness);
  void setDone(uint8_t stepsAlreadyDone) { done_ = stepsAlreadyDone; }
  void setNote(const char* note);   // replaces the version line, e.g. "SAFE MODE"
  // Reports a finished boot step and paints a frame.
  void advance(const char* finishedLabel);
  // Plays the remaining animation (never longer than needed) and fades to the UI.
  void finish();

 private:
  void frame();

  Display& display_;
  uint8_t total_;
  uint8_t done_ = 0;
  uint8_t brightness_ = 70;
  uint32_t t0_ = 0;
  float progress_ = 0.0f;
  char note_[20] = "";
};
