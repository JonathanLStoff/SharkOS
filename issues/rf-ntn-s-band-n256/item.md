---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, ntn]
---

# Support 3GPP NTN S-Band (n256) (UL + DL)

## Description

## Target Standard

- **Category:** Satellite / NTN
- **Signal / Standard:** 3GPP NTN S-Band (n256)
- **Frequency Range:** 2170–2200 MHz (DL); 1980–2010 MHz (UL)
- **Special Hardware Required:** S-band FDD duplexer, sky-facing upper-frame antenna routing, NTN-capable 5G/NB modem

## Current SharkOS Gap (UL / DL)

No NTN UL or DL protocol support (frequencies overlap ESP32-S3 SDR tuning window, but no NTN modem/Doppler tracking).

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for 3GPP NTN S-Band (n256)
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
