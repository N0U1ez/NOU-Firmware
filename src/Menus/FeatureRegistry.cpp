#include "Menus/FeatureRegistry.h"

#include "Config.h"
#include "Applications/AboutApp.h"
#include "Applications/SystemInfoApp.h"
#include "Applications/Tools.h"
#include "Games/Games.h"
#include "Infrared/IrScreens.h"
#include "NFC/NfcScreens.h"
#include "Settings/SettingsScreens.h"
#include "Storage/FileManager.h"
#include "Store/StoreScreens.h"
#include "SubGHz/SubGhzScreens.h"
#include "UI/Screens.h"
#include "WebUI/WebScreens.h"
#include "Wireless/WirelessScreens.h"

namespace Features {

std::unique_ptr<Screen> create(AppContext& ctx, const MenuNode& leaf) {
  switch (leaf.feature) {
    case FeatureId::WifiAnalyzer: return makeWifiAnalyzer(ctx);
    case FeatureId::WifiNetworks: return makeWifiNetworks(ctx);
    case FeatureId::SignalMonitor: return makeSignalMonitor(ctx);
    case FeatureId::BleScanner: return makeBleScanner(ctx);
    case FeatureId::BluetoothDevices: return makeBleDevices(ctx);
    case FeatureId::NetworkInfo: return makeNetworkInfo(ctx);
    case FeatureId::NetworkTools: return makeNetworkTools(ctx);

    case FeatureId::Cc1101Info: return makeCc1101Info(ctx);
    case FeatureId::FrequencyViewer: return makeFrequencyViewer(ctx);
    case FeatureId::SignalStrength: return makeSignalStrength(ctx);
    case FeatureId::Spectrum: return makeSpectrum(ctx);
    case FeatureId::ReceiveMode: return makeReceiveMode(ctx);

    case FeatureId::NfcDetect: return makeNfcDetect(ctx);
    case FeatureId::TagInfo: return makeTagInfo(ctx);
    case FeatureId::TagReader: return makeTagReader(ctx);

    case FeatureId::IrReceiver: return makeIrReceiver(ctx);
    case FeatureId::IrCodeViewer: return makeIrCodeViewer(ctx);
    case FeatureId::IrRemotes: return makeIrRemotes(ctx);
    case FeatureId::IrProtocols: return makeIrProtocols(ctx);

#if NOU_FEATURE_APPS
    case FeatureId::Calculator: return makeCalculator(ctx);
    case FeatureId::Stopwatch: return makeStopwatch(ctx);
    case FeatureId::Timer: return makeTimer(ctx);
    case FeatureId::Clock: return makeClock(ctx);
    case FeatureId::Notes: return makeNotes(ctx);
    case FeatureId::QrTool: return makeQrTool(ctx);
    case FeatureId::PasswordTool: return makePasswordTool(ctx);
    case FeatureId::DiceCoin: return makeDiceCoin(ctx);
    case FeatureId::Flashlight: return makeFlashlight(ctx);
    case FeatureId::SystemInfo: return makeSystemInfo(ctx);
#endif

#if NOU_FEATURE_GAMES
    case FeatureId::Snake: return makeSnake(ctx);
    case FeatureId::Pong: return makePong(ctx);
    case FeatureId::Blocks: return makeBlocks(ctx);
    case FeatureId::Breakout: return makeBreakout(ctx);
    case FeatureId::Flap: return makeFlap(ctx);
    case FeatureId::Game2048: return makeGame2048(ctx);
    case FeatureId::Minesweeper: return makeMinesweeper(ctx);
    case FeatureId::Life: return makeLife(ctx);
    case FeatureId::TicTacToe: return makeTicTacToe(ctx);
    case FeatureId::ConnectFour: return makeConnectFour(ctx);
    case FeatureId::Memory: return makeMemory(ctx);
    case FeatureId::Reaction: return makeReaction(ctx);
    case FeatureId::LightsOut: return makeLightsOut(ctx);
#endif

    case FeatureId::AppStore: return makeAppStore(ctx);

    case FeatureId::FileBrowser: return makeFileBrowser(ctx);
    case FeatureId::StorageInfo: return makeStorageInfo(ctx);
    case FeatureId::WebTransfer: return makeWebTransfer(ctx);

    case FeatureId::SetDisplay: return makeDisplaySettings(ctx);
    case FeatureId::SetBrightness: return makeBrightnessSettings(ctx);
    case FeatureId::SetThemes: return makeThemeSettings(ctx);
    case FeatureId::SetLeds: return makeLedSettings(ctx);
    case FeatureId::SetSound: return makeSoundSettings(ctx);
    case FeatureId::SetWifi: return makeWifiSettings(ctx);
    case FeatureId::SetBluetooth: return makeBluetoothSettings(ctx);
    case FeatureId::SetDateTime: return makeDateTimeSettings(ctx);
    case FeatureId::SetWebUi: return makeWebSettings(ctx);
    case FeatureId::SetPower: return makePowerSettings(ctx);
    case FeatureId::SetDeviceInfo: return makeDeviceInfo(ctx);

    case FeatureId::PowerMenu: return makePowerMenu(ctx);

    case FeatureId::AboutVersion: return makeAboutVersion(ctx);
    case FeatureId::AboutHardware: return makeAboutHardware(ctx);
    case FeatureId::AboutDeveloper: return makeAboutDeveloper(ctx);
    case FeatureId::AboutCredits: return makeAboutCredits(ctx);
    default: break;
  }
  return makeNotice("Unavailable", "This entry has no screen.");
}

}  // namespace Features
