#include "tx_power.h"

#include <Preferences.h>
#include <esp_wifi.h>
#include <WiFi.h>
#include <SPI.h>
#include "ELECHOUSE_CC1101_SRC_DRV.h"

extern ELECHOUSE_CC1101 cc1101_driver_1;
extern ELECHOUSE_CC1101 cc1101_driver_2;
extern bool radioOk_cc1101_1;
extern bool radioOk_cc1101_2;

struct TxPowerState {
  int cc1101_1; // -30..10 dBm
  int cc1101_2; // -30..10 dBm
  int lora;     // -9..22 dBm
  int wifi;     // 8..20 dBm
  int ble;      // -12..9 dBm
  int nrf24;    // 0..3 (MIN/LOW/HIGH/MAX)
};

static TxPowerState g_txp = {10, 10, 14, 20, 9, 3};

static void applyWifiPower(int dbm) {
  if (WiFi.getMode() == WIFI_MODE_NULL) return;
  // esp_wifi_set_max_tx_power takes 0.25 dBm units (range 8..84 -> 2..21 dBm)
  int8_t quarterDbm = (int8_t)(dbm * 4);
  if (quarterDbm < 8) quarterDbm = 8;
  if (quarterDbm > 80) quarterDbm = 80;
  esp_wifi_set_max_tx_power(quarterDbm);
}

static void applyCc1101Power(ELECHOUSE_CC1101 &drv, bool ok, int dbm) {
  if (!ok) return;
  drv.setPA(dbm);
}

void tx_power_init() {
  Preferences p;
  if (p.begin("sharkos_txp", true)) {
    g_txp.cc1101_1 = constrain(p.getInt("cc1", 10), -30, 10);
    g_txp.cc1101_2 = constrain(p.getInt("cc2", 10), -30, 10);
    g_txp.lora     = constrain(p.getInt("lora", 14), -9, 22);
    g_txp.wifi     = constrain(p.getInt("wifi", 20), 8, 20);
    g_txp.ble      = constrain(p.getInt("ble", 9), -12, 9);
    g_txp.nrf24    = constrain(p.getInt("nrf", 3), 0, 3);
    p.end();
  }
  applyCc1101Power(cc1101_driver_1, radioOk_cc1101_1, g_txp.cc1101_1);
  applyCc1101Power(cc1101_driver_2, radioOk_cc1101_2, g_txp.cc1101_2);
  applyWifiPower(g_txp.wifi);
}

static void persistTxp() {
  Preferences p;
  if (!p.begin("sharkos_txp", false)) return;
  p.putInt("cc1", g_txp.cc1101_1);
  p.putInt("cc2", g_txp.cc1101_2);
  p.putInt("lora", g_txp.lora);
  p.putInt("wifi", g_txp.wifi);
  p.putInt("ble", g_txp.ble);
  p.putInt("nrf", g_txp.nrf24);
  p.end();
}

int tx_power_get(const String &radio) {
  if (radio == "cc1101_1") return g_txp.cc1101_1;
  if (radio == "cc1101_2") return g_txp.cc1101_2;
  if (radio == "lora")     return g_txp.lora;
  if (radio == "wifi")     return g_txp.wifi;
  if (radio == "ble")      return g_txp.ble;
  if (radio == "nrf24")    return g_txp.nrf24;
  return 0;
}

String tx_power_get_json() {
  String s;
  s.reserve(140);
  s += "{\"tx_power\":{\"cc1101_1\":";
  s += g_txp.cc1101_1;
  s += ",\"cc1101_2\":";
  s += g_txp.cc1101_2;
  s += ",\"lora\":";
  s += g_txp.lora;
  s += ",\"wifi\":";
  s += g_txp.wifi;
  s += ",\"ble\":";
  s += g_txp.ble;
  s += ",\"nrf24\":";
  s += g_txp.nrf24;
  s += "}}";
  return s;
}

bool tx_power_set(const String &radio, int value, String &errOut, String &respJson) {
  if (radio == "cc1101_1") {
    if (value < -30 || value > 10) { errOut = "range_-30_to_10"; return false; }
    g_txp.cc1101_1 = value;
    applyCc1101Power(cc1101_driver_1, radioOk_cc1101_1, value);
  } else if (radio == "cc1101_2") {
    if (value < -30 || value > 10) { errOut = "range_-30_to_10"; return false; }
    g_txp.cc1101_2 = value;
    applyCc1101Power(cc1101_driver_2, radioOk_cc1101_2, value);
  } else if (radio == "lora") {
    if (value < -9 || value > 22) { errOut = "range_-9_to_22"; return false; }
    g_txp.lora = value;
  } else if (radio == "wifi") {
    if (value < 8 || value > 20) { errOut = "range_8_to_20"; return false; }
    g_txp.wifi = value;
    applyWifiPower(value);
  } else if (radio == "ble") {
    if (value < -12 || value > 9) { errOut = "range_-12_to_9"; return false; }
    g_txp.ble = value;
  } else if (radio == "nrf24") {
    if (value < 0 || value > 3) { errOut = "range_0_to_3"; return false; }
    g_txp.nrf24 = value;
  } else {
    errOut = "unknown_radio";
    return false;
  }

  persistTxp();
  respJson = tx_power_get_json();
  return true;
}
