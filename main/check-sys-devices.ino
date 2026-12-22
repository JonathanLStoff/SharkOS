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




   





    

   



