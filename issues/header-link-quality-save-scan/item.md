---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: low
epic: epic-connectivity-transport
labels: [qol, android, ui, ble]
closed: 2026-12-21
---

# Header link-quality pill and Save Last Scan button on charts

_Source: android/rust_ui/gen/android/app/src/main/java/com/sharkos/MainActivity.kt, android/rust_ui/src/index.html, android/rust_ui/src/main.ts_

## Summary

Upgrade the top-right `SharkOS · OK` status pill to show live connection quality (transport type, BLE RSSI dBm, negotiated MTU, or `Reconnecting #N`), and add a compact **Save Scan** button to every live chart (`Sub-GHz`, `Wi-Fi`, `Spectrum`, `Scope`, `Sensor`) to snapshot data as CSV/JSON.

## Motivation

Seeing `SharkOS · OK` doesn't tell you whether your BLE signal is `-48 dBm` or hanging on at `-92 dBm` about to drop, or whether MTU fell back to `23` instead of `512`. Likewise, users currently have to screenshot charts to keep an interesting RF sweep or sensor capture.

## Implementation Plan

1. In `MainActivity.kt`, call `gatt.readRemoteRssi()` periodically while connected (on `onReadRemoteRssi` emit `ble-link-stats` with `{ rssi, mtu, transport: 'ble' }`), plus expose `reconnectAttempts` when disconnected.
2. Render a concise compact pill readout (e.g. `BLE -56 · 512`, `Wi-Fi TCP`, or `Retry #2`) without expanding the header onto two lines; tapping opens the BLE modal or connection details sheet.
3. Add a reusable helper `exportChartSnapshot(chart, label)` that dumps labels + datasets to timestamped CSV/JSON and wire a small `Save` icon button onto `#subghzChart`, `#wifiChart`, `#nrfChart`, `#scopeChart`, and `#sensorChart` card headers.

## Edge Cases & Risks

- Keep the header pill narrow enough for `360 dp` phones so the title `SHARKOS` never truncates or wraps.
- Pause `readRemoteRssi()` during active GATT writes so it never collides with command transactions.

## Acceptance Criteria

- [ ] Header pill displays live transport + RSSI dBm + MTU while connected and reconnect attempt count while recovering
- [ ] Tapping **Save** on any live chart writes a valid timestamped CSV/JSON snapshot with exact plotted values
- [ ] Header layout stays crisp on one single line at `1080×2400`
