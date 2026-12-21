---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, acoustic]
---

# Support Ultrasonic Proximity / Presence / Pairing (UL + DL)

## Description

## Target Standard

- **Category:** Radar / Acoustic
- **Signal / Standard:** Ultrasonic Proximity / Presence / Pairing
- **Frequency Range:** 18–45 kHz (acoustic, non-RF)
- **Special Hardware Required:** Earpiece speaker / dedicated piezo transducer + ultrasonic-capable MEMS microphone

## Current SharkOS Gap (UL / DL)

No UL or DL. Requires ultrasonic transducer + MEMS mic / DSP.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Ultrasonic Proximity / Presence / Pairing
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
