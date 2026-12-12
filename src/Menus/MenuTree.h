// The complete menu structure of NOU Firmware as constant data (lives in flash). Entries only
// exist when the feature is compiled in; there are no placeholders.
#pragma once
#include <stdint.h>

#include "UI/Icons.h"

enum class FeatureId : uint8_t {
  None = 0,
  // Wireless
  WifiAnalyzer, WifiNetworks, SignalMonitor, BleScanner, BluetoothDevices, NetworkInfo, NetworkTools,
  // Sub-GHz (receive only)
  Cc1101Info, FrequencyViewer, SignalStrength, Spectrum, ReceiveMode,
  // NFC / RFID
  NfcDetect, TagInfo, TagReader,
  // IR
  IrReceiver, IrCodeViewer, IrRemotes, IrProtocols,
  // Applications
  Calculator, Stopwatch, Timer, Clock, Notes, QrTool, PasswordTool, DiceCoin, Flashlight, SystemInfo,
  // Games
  Snake, Pong, Blocks, Breakout, Flap, Game2048, Minesweeper, Life, TicTacToe, ConnectFour, Memory,
  Reaction, LightsOut,
  // App Store
  AppStore,
  // File Manager
  FileBrowser, StorageInfo, WebTransfer,
  // Settings
  SetDisplay, SetBrightness, SetThemes, SetLeds, SetSound, SetWifi, SetBluetooth, SetDateTime, SetWebUi,
  SetPower, SetDeviceInfo,
  // Power
  PowerMenu,
  // About NOU
  AboutVersion, AboutHardware, AboutDeveloper, AboutCredits,
};

struct MenuNode {
  const char* title;
  Icon icon;
  const MenuNode* children;  // nullptr for a leaf
  uint8_t childCount;
  FeatureId feature;         // what a leaf opens
};

extern const MenuNode kRootMenu;
