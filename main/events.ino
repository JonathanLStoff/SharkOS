#include "Arduino.h"
#include "transceivers.h"
#include "globals.h"
#include "events.h"
#include "commands.h"
#include "gov_sig.h"
#include "sdr_tx_interlock.h"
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
