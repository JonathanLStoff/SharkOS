---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-subghz-current
labels: [qol, android, ui]
closed: 2026-12-21
---

# One-tap Scan and Run presets and pinned frequencies on Home

_Source: android/rust_ui/src/index.html, android/rust_ui/src/main.ts_

## Summary

Add a compact horizontal **Quick Presets** strip on the Home screen that launches the most common workflows in a single tap (`433 Sniff`, `2.4 Spectrum`, `BLE Remote`, `Phone Cell`, `Last Custom Freq`) and remembers the last 5 custom frequencies entered across scanners.

## Motivation

Right now reaching a common workflow takes 3–4 taps (open Tools → scroll top pills → pick band/preset → tap Scan). A user juggling hardware on a workbench wants one-tap access plus instant recall of custom frequencies.

## Implementation Plan

1. Persist the last 5 custom scan frequencies (low/high MHz + modulation + module) in `localStorage` under `sharkos.recentFreqs`.
2. Add a horizontal scrollable **Quick Actions** chip bar directly under the Chompy banner on **Home** (`433 Sniff`, `915 LoRa`, `2.4G Spec`, `Wi-Fi APs`, `Cell Info`, plus recent custom chips).
3. Tapping a chip switches to the right tab/sub-tab, populates the inputs, and optionally auto-starts the scan (skipping auto-start for TX actions for safety).
4. Long-press (or small `×` button in edit mode) pins/unpins custom presets.

## Edge Cases & Risks

- Local-only presets (`Phone Cell`, `Accel`) must work immediately even while disconnected from the ESP32.
- Keep Home uncluttered and matching the existing Phosphor dark theme (compact single-row horizontal scroll).

## Acceptance Criteria

- [ ] Entering a custom frequency in Sub-GHz/Sniffer/LTE adds it to `Recent` chips on Home and persists across app restarts
- [ ] Tapping `433 Sniff` jumps to Sniffer with `430–436 MHz` pre-filled
- [ ] Tapping `Phone Cell` works offline without triggering the connect gate
- [ ] Zero overflow or clipping at `1080×2400` portrait layout
