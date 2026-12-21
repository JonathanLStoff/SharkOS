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

// Minimal stubs for optional/disabled modules so the core firmware can
// link even when the full implementations live under `disabled_modules/`.
// These are lightweight fallbacks that simply report their feature is
// unavailable.

void i2cScan() {
  Wire.begin(41, 42); // Safe external header pins (avoids default GPIO 8/9 LoRa BUSY & CC1101 #2 GDO2 conflict)
  JsonDocument doc;
  JsonObject obj = doc["i2c_scan"].to<JsonObject>();
  JsonArray devs = obj["devices"].to<JsonArray>();
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      char hex[8];
      snprintf(hex, sizeof(hex), "0x%02X", addr);
      devs.add(hex);
    }
  }
  obj["count"] = devs.size();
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




   





    

   



