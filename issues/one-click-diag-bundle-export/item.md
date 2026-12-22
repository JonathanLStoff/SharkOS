---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: low
epic: epic-hardware-logging-current
labels: [qol, android, diagnostics, logging]
closed: 2026-12-21
---

# One-click diagnostic bundle export

_Source: android/rust_ui/src/main.ts, android/rust_ui/src/lib.rs_

## Summary

Add a single **Export Diag Bundle** button on the **Device** tab that packages the last ESP32 boot diagnostic JSON, TX power snapshot, recent BLE/Wi-Fi reconnect events, command history, and app error ring log into one shareable `.json` file (via Android share sheet or download directory).

## Motivation

When troubleshooting a radio failure or flaky BLE link, gathering boot diag output, app version, last commands, and error logs manually takes multiple steps and screenshots. One shareable bundle makes debugging dramatically faster.

## Implementation Plan

1. Collect a structured JSON bundle in `main.ts`:
   - `meta`: app build/bundle id, timestamp, Android version, active transport, MTU, last MAC (masked option).
   - `esp_boot_diag`: cached `g_bootDiagJson` from ESP32.
   - `tx_power`: current cached NVS power table.
   - `cmd_history`: last 20 commands + latencies/errors.
   - `error_log`: contents of the persistent error ring buffer (if present).
   - `ble_stats`: reconnect count, `droppedChunkSeqs`, last disconnect status code.
2. Save atomically to app exports directory using Tauri FS / Rust helper and trigger a toast with the saved filename + optional **Copy JSON** fallback.
3. Explicitly exclude secrets (no Wi-Fi passwords, no MQTT/PG credentials, no pairing PIN).

## Edge Cases & Risks

- Bundle must still export cleanly when disconnected from ESP32 (mark `esp_boot_diag: null`).
- Cap total bundle size (`< 512 KB`) so sharing over chat/email is instant.

## Acceptance Criteria

- [ ] Tapping **Export Diag Bundle** produces a valid JSON file containing all 6 sections (even offline)
- [ ] Zero credentials, Wi-Fi passwords, or PINs appear anywhere in the exported JSON
- [ ] Toast displays the exact saved filename/path and handles write failures gracefully
