#ifndef SHARKOS_H
#define SHARKOS_H

// Central shared header for SharkOS (temporary - refactor to .cpp/.h later)
// - Provides common externs, forward declarations and a NO_OLED headless stub
// - Included from all .ino files to avoid duplicate-symbol / ordering issues

#include <Arduino.h>
#include <Preferences.h>
#include <BLE.h>  // arduino-esp32 4.0.0 unified BLE API (replaces BLEDevice/BLEServer/BLEUtils/BLE2902)
// U8g2 library removed — DummyU8g2 provides headless no-op stubs.
// Stub out macros and font symbols that the codebase still references.
#ifndef U8X8_PROGMEM
#define U8X8_PROGMEM
#endif
#define u8g2_font_6x10_tf   nullptr
#define u8g2_font_6x10_tr   nullptr
#define u8g2_font_6x12_tf   nullptr
#define u8g2_font_6x12_tr   nullptr
#define u8g2_font_6x13_tr   nullptr
#define u8g2_font_7x14_tf   nullptr
#define u8g2_font_7x14B_tf  nullptr
#define u8g2_font_8x13B_tf  nullptr
#define u8g2_font_4x6_tr    nullptr
#define u8g2_font_haxrcorp4089_tr nullptr
#define u8g2_font_profont12_tr    nullptr
#define u8g2_font_profont15_tr    nullptr
#include <WiFi.h>
#include <esp_wifi.h>
// #include "USBHIDKeyboard.h"  // USB HID (BadUSB) disabled — selective compilation drops the USB lib; all Keyboard.* usage is already commented out
#include <esp_system.h>
#include <esp_chip_info.h>

// NOTE: do NOT force NO_OLED here — let individual build configs
// or the user's choice determine whether the OLED/UI is compiled.


class TwoWire; // forward

// Lightweight headless OLED stub used when NO_OLED is defined so UI calls
// compile safely even if the display isn't present.
class DummyU8g2 {
public:
  void setWire(TwoWire*) {}
  void begin() {}
  void clearBuffer() {}
  void setCursor(int, int) {}
  void print(const String&) {}
  void print(const char*) {}
  void print(char) {}
  void print(int) {}
  void print(unsigned int, int) {}
  void print(unsigned long, int) {}
  void print(uint8_t, int) {}
  void printf(const char*, ...) {}
  void setFont(const uint8_t*) {}
  void setFontMode(int) {}
  void setBitmapMode(int) {}
  void setDrawColor(int) {}
  void drawStr(int, int, const char*) {}
  void drawXBMP(int, int, int, int, const uint8_t*) {}
  void drawRBox(int, int, int, int, int) {}
  void drawBox(int, int, int, int) {}
  void drawPixel(int, int) {}
  void drawFrame(int, int, int, int, int) {}
  void drawFrame(int, int, int, int) {}
  void drawRFrame(int, int, int, int, int) {}
  void drawLine(int, int, int, int) {}
  void drawHLine(int, int, int) {}
  void sendBuffer() {}
};

extern DummyU8g2 u8g2;

struct blescanner_Device {
  String name;
  String address;
  int rssi;
  String manufacturer;
  String deviceType;
  String rawHex;
  uint8_t addrType = 0;
};
struct wifi_Network {
  String ssid;
  int rssi;
  String bssid;
};
struct rf_signal {
  String type;
  String data;
  int frequency;
  int rssi;
};
// SD Card via HSPI

// Button GPIO pin assignments (defaults — adjust for your board if needed)
#define BTN_UP     8
#define BTN_DOWN   8
#define BTN_LEFT   8
#define BTN_RIGHT  8
#define BTN_SELECT 8
#define BTN_BACK   8

// Hardware pin mapping (Corrected for ESP32-S3 N16R8)
#define ANALOG_PIN 3
#define WAVE_OUT_PIN 47 // Moved from 48 (hardwired to onboard RGB LED) [1, 2]


// ==== IR Pins ====
// Moved from GPIO 1/2 to 38/39 — GPIOs 1 & 2 are now CC1101 GDO0 pins
#define irsenderpin  38
#define irrecivepin  39



// Shared Hardware SPI Bus (FSPI/SPI2) for all radio modules [3, 4]
// #define SPI_SCK    12 // Hardware FSPICLK [3]
// #define SPI_MISO   13 // Hardware FSPIQ [3]
// #define SPI_MOSI   11 // Hardware FSPID [3]

// CC1101_1 Module (Shared SPI)
#define CC1101_1_SCK   12 // phys 5
#define CC1101_1_MISO  13 // phys 7
#define CC1101_1_MOSI  11 // phys 6
#define CC1101_1_CS    14 // phys 4
#define CC1101_1_GDO0  1 // phys 3 from 15 to 1
#define CC1101_1_GDO2  16 // phys 8

// CC1101_2 Module (Shared SPI)
#define CC1101_2_SCK   5 // phys 5
#define CC1101_2_MISO  4 // phys 7
#define CC1101_2_MOSI  6 // phys 6
#define CC1101_2_CS    17 // phys 4
#define CC1101_2_GDO0  2 // phys 3 from 18 to 2
#define CC1101_2_GDO2  9 // phys 8

// ==== SPI BUS 1 (Hardware FSPI / SPI2) ====
// Handles CC1101_1 and PN532 (NFC)
// #define SPI2_SCK    12 // Hardware FSPICLK [10]
// #define SPI2_MISO   13 // Hardware FSPIQ [10]
// #define SPI2_MOSI   11 // Hardware FSPID [10]

// PN532 (NFC) via SPI2
#define PN532_IRQ   7
#define PN532_RESET 21
#define NRF_SCK    12
#define NRF_MISO   13
#define NRF_MOSI   11
#define CE1_PIN    9
#define CSN1_PIN   10 // shared with PN532SS on FSPICS0
#define PN532SS_PIN   10 // Hardware FSPICS0 [3]
// Optional 2nd nRF24 module on FSPI (shares SCK=12, MISO=13, MOSI=11)
// GPIOs 40/41 are free non-strapping, non-PSRAM, non-USB pins on ESP32-S3 N16R8
#ifndef CE2_PIN
#define CE2_PIN    40
#endif
#ifndef CSN2_PIN
#define CSN2_PIN   41
#endif

// ==== SPI BUS 2 (Hardware SPI3) ====
// Handles CC1101_2 and LoRa
// USB pins 19 and 20 are NOT USED here to ensure code uploads work [3, 11]
// #define SPI3_SCK    5 
// #define SPI3_MISO   4 
// #define SPI3_MOSI   6 

// LoRa Module via SPI3
#define LORA_SCK   5
#define LORA_MISO  4
#define LORA_MOSI  6
#define LORA_NSS   45 // All LoRa pins moved away from 33-42 (PSRAM range) [4, 5]
#define LORA_RESET 46
#define LORA_DIO0  48 // not used for LLCC68/SX126x (DIO1 is primary IRQ)
#define LORA_DIO1  48 // primary IRQ pin for LLCC68/SX126x
#define LORA_DIO2  3 // (Shared with CS or moved to another free pin)
#define LORA_BUSY 8
#define L_TXEN 18
#define L_RXEN 15

#define DISRUPT_DURATION 500

// Radio batching configuration: buffer size (bytes) and idle timeout (ms)
#ifndef RADIO_SIGNAL_BUFFER_SIZE
#define RADIO_SIGNAL_BUFFER_SIZE 256
#endif
#ifndef RADIO_SIGNAL_IDLE_TIMEOUT_MS
#define RADIO_SIGNAL_IDLE_TIMEOUT_MS 500
#endif

// --- protobuf data types shared across modules ---

enum RadioModule { CC1101_1 = 0, CC1101_2 = 1, LORA = 2, NFC = 3, WIFI = 4, BLUETOOTH = 5, IR = 6 };

struct RadioSignal {
  uint64_t timestamp_ms;
  RadioModule module;
  float frequency_mhz;
  int32_t rssi;
  std::vector<uint8_t> payload;
  String extra;
  // helper defined in hardware-utils.ino
  String toJson() const;
};

// forward declarations for utilities implemented elsewhere
extern String base64_encode(const uint8_t *data, size_t len);

// --- Shared globals (defined in one .ino only, declared extern here) ---
#include <SPI.h>
#include <Wire.h>
//#include <SD.h>
#include <RadioLib.h>
#include <RF24.h>
#include <IRremote.h>
#include <Adafruit_PN532.h>
//#include <BleMouse.h>

extern Preferences prefs;           // NVS storage
extern BLECharacteristic pStatusChar;   // v4 value handles (null-testable with if(!handle))
extern BLECharacteristic pMenuChar;
extern BLECharacteristic pCmdChar;
extern volatile bool g_statusNotifyOn;  // v4: set by pStatusChar.onSubscribe (replaces pStatus2902 CCCD)

// v4 BLE: characteristic value is raw bytes; SharkOS commands/JSON are text.
static inline String bleReadValue(BLECharacteristic &c) {
  size_t n = 0;
  const uint8_t *d = c.getValue(&n);
  return (d && n) ? String((const char *)d, n) : String();
}
extern bool paired;
extern bool pairingMode;
extern volatile bool anyConnected;
extern int batteryPercent;

// Flipper Zero BLE Central bridge (main/flipper_ble.ino)
extern bool g_flipperConnected;
extern String g_flipperMac;
void flipperBleSend(const char *s);
void flipperBleTick();
bool flipperBleConnectNow(int scanSec);
void flipperBleDisconnect();

// Shared globals from hardware-utils.ino (make them visible to other modules)
//extern USBHIDKeyboard Keyboard;
//extern BleMouse mouse_ble;
extern BLEServer pServer;
extern bool scanningRadio;
extern String disruptorActive;

// Convert power-level string ("LOW"/"MID"/"MAX") to a numeric dBm value
inline float powerStringToDbm(const String &p) {
  if (p == "MAX") return 12.0f;
  if (p == "MID") return 5.0f;
  return 0.0f; // LOW or unknown
}
// Persisted disruptor configuration (saved when start command is received)
extern bool  disruptor_needs_init;
extern float disruptor_radio1_start_mhz;
extern float disruptor_radio1_stop_mhz;
extern String disruptor_radio1_power; // "LOW"|"MID"|"MAX"
extern float disruptor_radio2_start_mhz;
extern float disruptor_radio2_stop_mhz;
extern String disruptor_radio2_power; // "LOW"|"MID"|"MAX"

// Smart disruptor settings
extern int smart_disruptor_duration;
extern String smart_disruptor_unit; // "sec" or "min"
extern int smart_disruptor_rssi_floor;
extern String smart_disruptor_radio1_power;
extern String smart_disruptor_radio2_power;
extern float smart_disruptor_start_mhz; // scan range start (default 400)
extern float smart_disruptor_stop_mhz;  // scan range stop  (default 450)
extern float smart_disruptor_best_freq; // best freq found on first run (0 = none)
extern bool smart_disruptor_needs_init; // true when start command just received
extern int wifi_scan_channel; // 0 = all
extern bool wifi_scan_5ghz;   // false = 2.4 GHz only
extern float scanFrequency;
// modulation enumeration used by CC1101 transceivers and UI commands
// LoRa modulation is handled by the separate LoRaTransceiver class.
enum ModulationType {
    MOD_OOK,
    MOD_2FSK,
    MOD_ASK,
    MOD_GFSK,
    MOD_MSK,
    MOD_UNKNOWN
};

extern std::vector<String> scanModulation;

// helpers for converting between string and enum (implemented in hardware-utils)
ModulationType modulationFromString(const String &s);
String modulationToString(ModulationType m);
extern bool readingNfc;
extern Adafruit_PN532 nfc;
extern bool sendingIr;

extern std::vector<blescanner_Device> blescanner_devices;
extern int blescanner_selectedIndex;
extern BLEScan blescanner_pBLEScan;

// BLE emulator state (defined in ble-emulator.ino)
extern bool g_bleEmulating;
extern String g_bleEmulateName;
void ble_emulate_tick();

// ── Control-transport exclusivity (BLE vs WiFi) ──
// The first transport to pair locks out the other until reboot.
enum SharkTransport {
  XPORT_NONE = 0,
  XPORT_BLE,
  XPORT_WIFI,
};
extern volatile int g_activeTransport;      // defined in wifi_control.ino
extern volatile bool g_wifiClientConnected; // true while a WiFi control client is connected

// WiFi control transport (hidden SoftAP + TCP command server)
void wifiCtrlSetup();
void wifiCtrlLoop();
bool wifiCtrlSend(const char *s);
void sharkLockTransport(int which);

extern int wifi_selectedIndex;
extern int wifi_networkCount;
extern bool wifi_showInfo;

//extern SPIClass RADIO_SPI;
// extern SPIClass CC1101_SPI; // Removed
// LORA_SPI removed — LoRa now shares RADIO_SPI (both FSPI)

extern RF24 radio1;
extern RF24 radio2;
extern void deactivateNRF2();

// extern Module cc1101_module;
// extern CC1101 cc1101;
// extern Module cc1101_module2;
// extern CC1101 cc1101_2;

#include <ELECHOUSE_CC1101_SRC_DRV.h>
extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern Module lora_module;
extern LLCC68 lora;

extern IRrecv irrecv;
extern IRsend irsend;
extern decode_results results;

extern bool sdOK;
extern int autoImageIndex;
extern int manualImageIndex;
extern bool autoMode;
extern unsigned long lastImageChangeTime;
extern unsigned long lastButtonPressTime;

// --- Common function prototypes (prevent "not declared" errors) ---
void deviceSetup();
void handleOngoingTasks();
void notifyStatus(const char *s);
void displayImage(const unsigned char* image);
void checksysdevices();

// Headless / UI stubs (implemented in hardware-utils.ino)
void showRunningScreen(const String &taskName, uint8_t duration = 5);
void drawMenu();
void blescanner_drawMenu();
void blescanner_drawDeviceDetails(const struct blescanner_Device &d);
bool blescanner_isPressed(int pin);
void setColor(uint8_t r, uint8_t g, uint8_t b);
void hidShowDebug(const String &s);
void drawnosdcard();

// Forward-declare types used by UI prototypes
struct SnifferGraph;

// Simple global placeholders used by menu code (headless defaults)
extern int selectedItem;
extern int scrollOffset;
extern int visibleItems;
extern int menuLength;
extern unsigned long lastInputTime;

// UI helper prototypes (headless no-op implementations in hardware-utils.ino)
void drawBoxMessage(const char *line1, const char *line2, const char *line3);
void formaterDrawProgress(int progress);
void drawGraph(const SnifferGraph &sniffer, uint16_t pktCount);
void drawHIDKeyboard();

// Screen defaults (used by various UI modules)
#ifndef SCREEN_WIDTH
#define SCREEN_WIDTH 128
#endif
#ifndef SCREEN_HEIGHT
#define SCREEN_HEIGHT 64
#endif
#ifndef GRAPH_HEIGHT
#define GRAPH_HEIGHT 48
#endif

// If the board doesn't provide RGB_BUILTIN via core headers, default to
// the common pin used on YD-ESP32-S3 / similar dev modules.
#ifndef RGB_BUILTIN
#define RGB_BUILTIN 48
#endif

// Misc UI helpers
void drawFrameRounded(int x, int y, int w, int h, int r);

// Common app/ui functions (prototypes moved here to fix cross-file calls)
void runLoop(void (*func)());
void readSDfiles();
void flasherloop();
void flashBinary(String path);
void loading();
void displaymainanim(const uint8_t* image, int batteryPercent, bool sdOK);
void handlemainmenu();
void about();

// Calculator
void claculaterloop();
void moveCursor(int dr, int dc);
void handleSelect();
float evalExpression(String expr);

// Snake / games
void snakeSetup();
void snakeLoop();
void spacegame();

// Pomodoro / misc
void pomdorotimerloop();
void updateTimer();
bool buttonPressed(int pin);
void handlePasswordMaker();

// HID
void hidkeyboard();
void hidInit();
void hidscriptmenu();

// Misc helpers
void runCommand(const char *cmd);

// BLE / scanners
void blescanner_scan();
void blemouse();

// WiFi helpers
void scanningwifi();
String wifi_encryptionType(wifi_auth_mode_t encryption);

// nRF / NRF scanner helpers
void scanAll();

// Oscilloscope
void analogread();
void wavecreator();

// Restart helpers
void restartDevice();

// WiFi + MQTT managed connection (mqtt_wifi.ino)
// Non-blocking — safe to call from main loop every iteration.
void wifiMqttSetup();
void wifiMqttLoop();
void wifiMqttConfig(const String &ssid, const String &wpwd,
                    const String &mhost, int mport,
                    const String &muser, const String &mpwd);
void wifiMqttSuspend(); // call before any WiFi radio action
void wifiMqttResume();  // call when WiFi radio action finishes
bool wifiMqttIsConnected();

// Extern image/frame arrays used across files
extern const uint8_t* nosdFrames[];
// BLE / scanners
void blescanner_scan();
void blemouse();

// I2C
void i2cScan();
void i2cscanner();
void i2cShowDeviceInfo(uint8_t address);
const char* identifyDevice(uint8_t address);

// Infrared
void recvIR();
void irSend(const String &payload);
void listIRFiles();

// SD / FS
void sdinfo_readStats();

// Events helpers
void events_init();
bool events_enqueue_command(const String &cmd);
void events_process_one();
bool events_validate_topic(const String &payload);
void handleBLECommand(const String &jsonCmd);
void bluetooth_send_response(const String &payload, const String &inReplyTo = "");

// LED / command indicators
// - `firstCommandReceived` becomes true after the first *valid* BLE command
// - `indicate_command_success()` / `indicate_command_failure()` trigger
//   a 500ms transient LED flash (yellow for success, red for failure)
extern bool firstCommandReceived;
void indicate_command_success();
void indicate_command_failure();

// --- Boot-time radio health tracking ---
// Set during setup() by bootRadioTest(); checked in loop() for periodic logging.
extern bool radioOk_cc1101_1;
extern bool radioOk_cc1101_2;
extern bool radioOk_lora;
extern bool radioOk_nfc;
extern bool radioOk_nrf24;
extern bool radioOk_nrf24_2;
extern bool radioOk_ir;
void bootRadioTest();
String getRadioStatusJson();  // run during setup() to test all radios

// --- Real-world hardware self-test / boot diagnostics (hw_diag.ino) ---
struct HwDiagResult {
  bool   cc1101_1to2   = false;
  bool   cc1101_2to1   = false;
  int    cc1101_rssi_12 = -128;
  int    cc1101_rssi_21 = -128;
  String cc1101_mod    = "";
  bool   ble_scan_ok   = false;
  int    ble_count     = 0;
  bool   ble_emu_ok    = false;
  bool   wifi_scan_ok  = false;
  int    wifi_count    = 0;
  bool   lora_ok       = false;
  int    lora_rssi     = -128;
  bool   nfc_ok        = false;
  uint32_t nfc_fw      = 0;
  bool   nfc_tag       = false;
  bool   ir_ok         = false;
  bool   ir_loopback   = false;
  bool   nrf24_present = false;
  int    nrf24_busy_ch = 0;
  bool   adc_ok        = false;
  int    adc_avg       = 0;
};
extern HwDiagResult g_hwDiag;
extern String       g_bootDiagJson;
extern bool         g_bootDiagRunning;
extern bool         g_bootDiagDone;
extern bool         g_bootDiagPendingAck;
String hwDiagRunAll(bool isBoot = false);
String hwDiagBuildJson();
void   hwDiagHandleSerialCommand(const String &rawLine);
int16_t loraSmartBegin(float freqMhz = 915.0f);
bool    ensureStorageMounted();

// CC1101 / LoRa functions
void cc1101Read();
void cc1101Jam();
void loraRead();
void loraJam();
// Disruptor functions (implemented in disrupt.ino, stubbed in disrupt-stubs.ino)
void cc1101Disrupt(float startFreq_r1, float stopFreq_r1, float powerDbm_r1,
                   float startFreq_r2, float stopFreq_r2, float powerDbm_r2);
void cc1101SmartDisrupt(float powerDbm, float minRSSI, float durationSec);
void loraDisrupt();

// nRF24 functions
void nrfscanner();

// Restart logic
void drawCancelledMessage();

void runWifiBleScanTasks();
void hw_send_status_protobuf(bool is_scanning,
                             int battery_percent,
                             bool cc1101_1_connected,
                             bool cc1101_2_connected,
                             bool lora_connected,
                             bool nfc_connected,
                             bool wifi_connected,
                             bool bluetooth_connected,
                             bool ir_connected,
                             bool serial_connected);

// CC1101 register dump struct used by subghz_control diagnostic
struct CC1101RegDump {
  byte iocfg0, iocfg2, pktctrl1, pktctrl0, pktlen;
  byte sync1, sync0;
  byte addr, channr;
  byte fsctrl1, fsctrl0;
  byte freq2, freq1, freq0;
  byte mdmcfg4, mdmcfg3, mdmcfg2, mdmcfg1, mdmcfg0;
  byte deviatn;
  byte mcsm1, mcsm0;
  byte frend1, frend0;
  byte fscal3, fscal2, fscal1, fscal0;
  byte agcctrl2, agcctrl1, agcctrl0;
  byte marcstate;
  byte txbytes, rxbytes;
  int  gdo0val;
};

#endif // SHARKOS_H
