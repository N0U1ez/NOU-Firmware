// Everything a screen may need, passed explicitly (no hidden globals in the UI).
#pragma once

class Display;
class Input;
class Settings;
class Power;
class ScreenManager;
struct StatusInfo;

struct AppContext {
  AppContext(Display& d, Input& i, Settings& s, Power& p, StatusInfo& st)
      : display(d), input(i), settings(s), power(p), status(st), nav(nullptr) {}

  Display& display;
  Input& input;
  Settings& settings;
  Power& power;
  StatusInfo& status;
  ScreenManager* nav;  // set by ScreenManager's constructor
};
