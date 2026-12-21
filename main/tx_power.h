#pragma once

#include <Arduino.h>

// Load persisted TX power levels from NVS and apply Wi-Fi/BLE defaults.
void tx_power_init();

// Validate, persist to NVS, and apply TX power for a single radio:
//   "cc1101_1": -30..10 dBm
//   "cc1101_2": -30..10 dBm
//   "lora":     -9..22 dBm
//   "wifi":     8..20 dBm
//   "ble":      -12..9 dBm
//   "nrf24":    0..3 (MIN/LOW/HIGH/MAX)
bool tx_power_set(const String &radio, int value, String &errOut, String &respJson);

// Return JSON snapshot of all current TX power settings.
String tx_power_get_json();

// Get stored integer TX power for a radio key.
int tx_power_get(const String &radio);
