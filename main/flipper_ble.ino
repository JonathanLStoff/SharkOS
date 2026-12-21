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
