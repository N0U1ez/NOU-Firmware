#include "Menus/MenuTree.h"

#include "Config.h"
#include "Core/Util.h"

namespace {

#define LEAF(title, icon, id) {title, Icon::icon, nullptr, 0, FeatureId::id}

#if NOU_FEATURE_WIFI || NOU_FEATURE_BLE
const MenuNode kWireless[] = {
#if NOU_FEATURE_WIFI
    LEAF("Wi-Fi Analyzer", Wireless, WifiAnalyzer),
    LEAF("Wi-Fi Networks", Wireless, WifiNetworks),
    LEAF("Signal Monitor", Wireless, SignalMonitor),
#endif
#if NOU_FEATURE_BLE
    LEAF("BLE Scanner", Wireless, BleScanner),
    LEAF("Bluetooth Devices", Wireless, BluetoothDevices),
#endif
#if NOU_FEATURE_WIFI
    LEAF("Network Information", Wireless, NetworkInfo),
    LEAF("Network Tools", Wireless, NetworkTools),
#endif
};
#endif

#if NOU_FEATURE_SUBGHZ
const MenuNode kSubGhz[] = {
    LEAF("CC1101 Information", SubGhz, Cc1101Info),
    LEAF("Frequency Viewer", SubGhz, FrequencyViewer),
    LEAF("Signal Strength Monitor", SubGhz, SignalStrength),
    LEAF("Spectrum Visualization", SubGhz, Spectrum),
    LEAF("Receive Mode", SubGhz, ReceiveMode),
};
#endif

#if NOU_FEATURE_NFC
const MenuNode kNfc[] = {
    LEAF("Hardware Detection", Nfc, NfcDetect),
    LEAF("Tag Information", Nfc, TagInfo),
    LEAF("Tag Reader", Nfc, TagReader),
};
#endif

#if NOU_FEATURE_IR
const MenuNode kIr[] = {
    LEAF("IR Receiver", Infrared, IrReceiver),
    LEAF("IR Code Viewer", Infrared, IrCodeViewer),
    LEAF("Remote Controls", Infrared, IrRemotes),
    LEAF("Supported Protocols", Infrared, IrProtocols),
};
#endif

#if NOU_FEATURE_APPS
const MenuNode kApps[] = {
    LEAF("Calculator", Apps, Calculator),
    LEAF("Stopwatch", Apps, Stopwatch),
    LEAF("Timer", Apps, Timer),
    LEAF("Clock", Apps, Clock),
    LEAF("Notes", Apps, Notes),
    LEAF("QR Code", Apps, QrTool),
    LEAF("Password Generator", Apps, PasswordTool),
    LEAF("Dice & Coin", Apps, DiceCoin),
    LEAF("Flashlight", Apps, Flashlight),
    LEAF("System Information", Apps, SystemInfo),
};
#endif

#if NOU_FEATURE_GAMES
const MenuNode kGames[] = {
    LEAF("Snake", Games, Snake),
    LEAF("Pong", Games, Pong),
    LEAF("Blocks", Games, Blocks),
    LEAF("Breakout", Games, Breakout),
    LEAF("Flap", Games, Flap),
    LEAF("2048", Games, Game2048),
    LEAF("Minesweeper", Games, Minesweeper),
    LEAF("Life", Games, Life),
    LEAF("Tic-Tac-Toe", Games, TicTacToe),
    LEAF("Connect Four", Games, ConnectFour),
    LEAF("Memory", Games, Memory),
    LEAF("Reaction Test", Games, Reaction),
    LEAF("Lights Out", Games, LightsOut),
};
#endif

const MenuNode kFiles[] = {
    LEAF("Browse Storage", Files, FileBrowser),
    LEAF("Storage Information", Files, StorageInfo),
#if NOU_FEATURE_WEBUI
    LEAF("Web Transfer", Files, WebTransfer),
#endif
};

const MenuNode kSettings[] = {
    LEAF("Display", Settings, SetDisplay),
    LEAF("Brightness", Settings, SetBrightness),
    LEAF("Themes", Settings, SetThemes),
#if NOU_FEATURE_LED
    LEAF("LEDs", Settings, SetLeds),
#endif
#if NOU_FEATURE_SOUND
    LEAF("Sound", Settings, SetSound),
#endif
#if NOU_FEATURE_WIFI
    LEAF("Wi-Fi", Settings, SetWifi),
#endif
#if NOU_FEATURE_BLE
    LEAF("Bluetooth", Settings, SetBluetooth),
#endif
    LEAF("Date & Time", Settings, SetDateTime),
#if NOU_FEATURE_WEBUI
    LEAF("Web UI", Settings, SetWebUi),
#endif
    LEAF("Power & Startup", Settings, SetPower),
    LEAF("Device Information", Settings, SetDeviceInfo),
};

const MenuNode kAbout[] = {
    LEAF("Firmware Version", About, AboutVersion),
    LEAF("Hardware Information", About, AboutHardware),
    LEAF("Developer: NOU", About, AboutDeveloper),
    LEAF("Credits", About, AboutCredits),
};

#define CATEGORY(title, icon, arr) {title, Icon::icon, arr, (uint8_t)NOU_COUNT_OF(arr), FeatureId::None}
#define SINGLE(title, icon, id) {title, Icon::icon, nullptr, 0, FeatureId::id}

const MenuNode kTop[] = {
#if NOU_FEATURE_WIFI || NOU_FEATURE_BLE
    CATEGORY("Wireless", Wireless, kWireless),
#endif
#if NOU_FEATURE_SUBGHZ
    CATEGORY("Sub-GHz", SubGhz, kSubGhz),
#endif
#if NOU_FEATURE_NFC
    CATEGORY("NFC / RFID", Nfc, kNfc),
#endif
#if NOU_FEATURE_IR
    CATEGORY("IR", Infrared, kIr),
#endif
#if NOU_FEATURE_APPS
    CATEGORY("Applications", Apps, kApps),
#endif
#if NOU_FEATURE_GAMES
    CATEGORY("Games", Games, kGames),
#endif
#if NOU_FEATURE_STORE
    SINGLE("App Store", Store, AppStore),
#endif
    CATEGORY("File Manager", Files, kFiles),
    CATEGORY("Settings", Settings, kSettings),
    SINGLE("Power", Power, PowerMenu),
    CATEGORY("About NOU", About, kAbout),
};

}  // namespace

const MenuNode kRootMenu = {"NOU FIRMWARE", Icon::About, kTop, (uint8_t)NOU_COUNT_OF(kTop), FeatureId::None};
