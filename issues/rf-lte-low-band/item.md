---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, lte]
---

# Support LTE Low-Band (B5, B12, B13, B17, B20, B28, B71) (UL + DL)

## Description

## Target Standard

- **Category:** 4G LTE Cellular
- **Signal / Standard:** LTE Low-Band (B5, B12, B13, B17, B20, B28, B71)
- **Frequency Range:** 617–960 MHz
- **Special Hardware Required:** Sub-1 GHz chassis/slot antenna, aperture antenna tuner, SAW duplexers, envelope tracker

## Current SharkOS Gap (UL / DL)

No UL or DL. Below ESP32-S3 SDR LO min (~1842 MHz). Needs external RF front-end / LTE modem.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for LTE Low-Band (B5, B12, B13, B17, B20, B28, B71)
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
