---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: low
epic: epic-planned-gpio-hardware-tools
labels: [planned, connectivity, firmware, android]
closed: 2026-12-21
---

# Implement or unify firmware cellular scan support (cell.scan)

_Source: main/events.ino, android/rust_ui/src/bt/commands.rs_

## Summary

`cell.scan.start` in `main/events.ino` currently returns `cell.scan:start-not-implemented`, while Android has a local `cell_scan_start` JNI command. Decide whether ESP32 cellular modem hardware will be supported or unify the UI/command contract around Android-side cell scanning.

## Acceptance Criteria

- [x] Architectural decision documented (ESP32 cellular modem vs Android-only cell info)
- [x] `cell.scan.start/stop` implemented or cleanly retired from firmware command table

## Comments

### 2026-12-21T21:32:49Z · @antigravity

Superseded and implemented by NoModem SDR contract (cell.scan.{start,stop,config,status}, cell.uplink.scan, sdr_arbiter.{h,cpp}, sdr_cell_buffer.{h,cpp}, #sub-lte UI). Proven on COM4 (Band 30 PCI 330 @ 2354.9 MHz) and ZY22H5JP3S (3/3 live cycles).
