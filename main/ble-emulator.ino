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
