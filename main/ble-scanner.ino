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


