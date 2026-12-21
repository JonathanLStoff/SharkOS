---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-connectivity-transport
labels: [firmware, android, subghz, wifi, ble]
closed: 2026-12-21
---

# Adjustable TX power control for all radios (firmware + Android UI)

## Description

## Summary

Expose unified TX power adjustment for every transmit-capable SharkOS radio so users can view and change transmit power levels directly from the Android companion app, persisted in NVS and clamped to safe hardware limits.

## Target Radios

- **CC1101 #1 & #2** (Sub-GHz TX, packet send, playback, disruptor, coax beacon — PA table dBm levels)
- **LoRa LLCC68** (Sub-GHz LoRa TX — SX126x/LLCC68 dBm range)
- **Wi-Fi 2.4 GHz** (sp_wifi_set_max_tx_power — 8–20 dBm)
- **BLE** (BLEDevice::setPower / NimBLE TX power levels)
- **nRF24 (optional)** (setPALevel — MIN / LOW / HIGH / MAX)
- **Future SDR TX** (hook into @sdr-tx-safety-interlock when enabled)

## Requirements

- Synced command contract in main/commands.h and ndroid/rust_ui/src/bt/commands.rs (e.g., 	x.power.set, 	x.power.get)
- Per-radio dBm / level clamping + validation (reject invalid values explicitly)
- Persist configured TX power levels in NVS across reboots
- Android UI panel/sliders showing current level, min/max range, and per-radio apply feedback
- Apply configured power cleanly across all TX paths without breaking shared SPI buses or radio arbitration

## Acceptance Criteria

- [x] 	x.power.set and 	x.power.get synced between main/commands.h and ndroid/rust_ui/src/bt/commands.rs
- [x] Each active TX radio (CC1101 #1/#2, LoRa, Wi-Fi, BLE, optional nRF24) applies and reports real hardware TX power level
- [x] Out-of-range values are rejected or clamped with explicit error/actual-level response
- [x] Settings persist in NVS across ESP32-S3 reboot
- [x] Android UI exposes sliders/selectors for all supported radios and updates live state
- [x] Verified on real hardware via serial and Android app

## Agent Runs

### 2026-12-21T17:18:48Z · @antigravity

Implemented main/tx_power.{h,cpp} (NVS namespace sharkos_txp), synced tx.power.set/get in main/commands.h and android/rust_ui/src/bt/commands.rs, wired events.ino/hw_diag.ino/app_sketch.cpp, added TX Power Control sliders card inside Diagnostics on Android (index.html + main.ts). Flashed COM4 and verified live: default {cc1101_1:10,cc1101_2:10,lora:14,wifi:20,ble:9,nrf24:3} -> set {5,0,10,15,3,2} -> rejected out-of-range wifi 99 (range_8_to_20) & unknown radio fake (unknown_radio) -> hard reboot persisted {5,0,10,15,3,2} -> restored max defaults. Built & installed APK on ZY22H5JP3S (Success, launched com.sharkos/.MainActivity).
