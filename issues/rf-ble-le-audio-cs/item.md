---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, ble]
---

# Support Bluetooth Low Energy (BLE / LE Audio / Channel Sounding) (UL + DL)

## Description

## Target Standard

- **Category:** Short-Range / PAN
- **Signal / Standard:** Bluetooth Low Energy (BLE / LE Audio / Channel Sounding)
- **Frequency Range:** 2402–2480 MHz (40 × 2 MHz ch.)
- **Special Hardware Required:** Ultra-low-power BLE PHY, phase-based ranging (PBR) / RTT timing engine (BT 6.0+)

## Current SharkOS Gap (UL / DL)

Partial only: SharkOS has BLE 5.0 scan + GATT. Missing LE Audio, BT 6.0 Channel Sounding (PBR/RTT), and restored v4 BLE emulator/TX.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Bluetooth Low Energy (BLE / LE Audio / Channel Sounding)
- [ ] Downlink (RX/DL) verified on real hardware
- [ ] Uplink (TX/UL) verified on real hardware (or marked N/A if receive-only standard)
- [ ] Control commands synced between firmware and Android UI

## Signal Direction & Duplexing Matrix (Table 1: 5 types × TX/RX)

- [ ] DL + TX (Downlink transmit)
- [ ] DL + RX (Downlink receive)
- [ ] UL + TX (Uplink transmit)
- [ ] UL + RX (Uplink receive)
- [ ] Sidelink + TX (Device-to-device transmit)
- [ ] Sidelink + RX (Device-to-device receive)
- [ ] FDD + TX (Freq. division duplex transmit)
- [ ] FDD + RX (Freq. division duplex receive)
- [ ] TDD + TX (Time division duplex transmit)
- [ ] TDD + RX (Time division duplex receive)
