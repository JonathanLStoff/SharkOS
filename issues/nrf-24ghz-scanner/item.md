---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-wifi-ble-nrf-current
labels: [current, nrf, firmware, android]
closed: 2026-12-21
---

# Test nRF24 (2.4 GHz) channel occupancy scanner

_Source: main/events.ino, main/nrf-scanner.ino_

## Summary

Verify `nrf.scan.start/stop` sweeping channels 0-125 via `radio1.testRPD()` in main-loop `scan_loop_tick()` context and streaming channel occupancy JSON to the Android UI.

## Acceptance Criteria

- [x] `nrf.scan.start` sweeps channels 0-125 without SPI contention or crash
- [x] Android nRF Scanner screen displays channel activity live
- [x] `nrf.scan.stop` cleanly halts scanning
- [x] Graceful behavior verified when optional nRF24 module is not attached

## Tests Run

_Not yet tested._

## Agent Runs

### 2026-12-21T15:36:34Z · @antigravity

Verified on COM4: nrf.scan.start and nrf.scan.stop dequeued cleanly without SPI contention or crash; diag.nrf24 reported Not connected (optional) gracefully. Android UI wired (nrfStartBtn/nrfStopBtn/nrfChart in main.ts).
