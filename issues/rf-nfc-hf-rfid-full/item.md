---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, nfc]
---

# Support NFC / HF RFID (ISO 14443 / FeliCa) (UL + DL)

## Description

## Target Standard

- **Category:** Proximity / Payment
- **Signal / Standard:** NFC / HF RFID (ISO 14443 / FeliCa)
- **Frequency Range:** 13.56 MHz
- **Special Hardware Required:** Ferrite-backed planar copper loop coil, NFC controller IC, hardware Secure Element (eSE)

## Current SharkOS Gap (UL / DL)

Partial only: PN532 supports ISO14443A read/poll (verified on COM4). Missing full FeliCa/ISO14443B, hardware Secure Element (eSE), and verified end-to-end write/emulate/P2P.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for NFC / HF RFID (ISO 14443 / FeliCa)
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
