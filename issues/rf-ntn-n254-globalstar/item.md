---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-full-rf-signal-matrix
labels: [rf-matrix, ntn]
---

# Support Hybrid L/S-Band (n254 / Globalstar SOS) (UL + DL)

## Description

## Target Standard

- **Category:** Satellite / NTN
- **Signal / Standard:** Hybrid L/S-Band (n254 / Globalstar SOS)
- **Frequency Range:** 1610–1626.5 MHz (UL); 2483.5–2500 MHz (DL)
- **Special Hardware Required:** Custom L/S-band RFFE, high-isolation Band 53/n254 BAW filter, specialized modem firmware

## Current SharkOS Gap (UL / DL)

No UL or DL. 1610–1626.5 MHz UL below LO range; no Globalstar/n254 modem.

## Acceptance Criteria

- [ ] Confirm/integrate required hardware or external module for Hybrid L/S-Band (n254 / Globalstar SOS)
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
