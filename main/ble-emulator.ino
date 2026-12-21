// BLE emulator / connectionless advertisement blaster.
//
// TODO(v4-BLE): This used the arduino-esp32 v3.x advertising API
// (BLEAdvertisementData.addData/setFlags/setCompleteServices, adv->setMinInterval,
// BLEDevice::setOwnAddr / setPower). arduino-esp32 4.0.0 reshaped BLEAdvertising into a
// value handle with setInterval(min,max) and a unified own-address API. During the
// ESP-IDF 6.1.1 merge this feature is stubbed so the core GATT server transport builds
// first; re-port against the v4 BLEAdvertising/BLEAdvertisementData handles to restore it.
#include "globals.h"
#include <BLE.h>

// Runtime emulator state (visible via globals.h extern).
bool   g_bleEmulating = false;
String g_bleEmulateName = String();

String ble_emulate_start(const String &name,
                         const String &serviceUuid,
                         const String &manufacturerHex,
                         const String &macStr,
                         bool spoofMac,
                         const String &rawHex,
                         uint32_t durationMs,
                         uint16_t goes,
                         bool maxPower = false) {
  (void)name; (void)serviceUuid; (void)manufacturerHex; (void)macStr;
  (void)spoofMac; (void)rawHex; (void)durationMs; (void)goes; (void)maxPower;
  g_bleEmulating = false;
  return String("{\"ble_emulate\":{\"active\":false,\"error\":\"emulator_offline_pending_v4_adv_port\"}}");
}

String ble_emulate_stop() {
  g_bleEmulating = false;
  g_bleEmulateName = String();
  return String("{\"ble_emulate\":{\"active\":false,\"restored\":true}}");
}

void ble_emulate_tick() {
  // no-op until the v4 advertising blaster is re-ported
}
