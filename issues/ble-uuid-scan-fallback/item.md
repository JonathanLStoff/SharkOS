---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: high
epic: epic-connectivity-transport
labels: [healing, ble, android]
closed: 2026-12-21
---

# Filtered UUID BLE scan fallback on reboot

_Source: android/rust_ui/gen/android/app/src/main/java/com/sharkos/MainActivity.kt_

## Summary

When direct `connectGatt(lastGattMac)` fails or times out twice during auto-reconnect, fall back to a short 3-second filtered `BluetoothLeScanner` scan for SharkOS's service UUID (`4fafc201-1fbd-459e-8fcc-c5c9c331914b`) to immediately detect when the board finishes booting (or even if its random/static MAC changed).

## Motivation

Blindly retrying `connectGatt(lastGattMac)` hits Android's internal 30s connection timeout during `RADIO_DARK` or when the ESP32 is booting, slowing recovery and sometimes triggering `status=133` congestion. A filtered hardware-offloaded UUID scan wakes up instantly the millisecond SharkOS starts advertising again.

## Implementation Plan

1. In `MainActivity.kt`'s `attemptAutoReconnect()`, count consecutive direct `connectGatt` timeouts/failures.
2. After 2 failures, run a `SCAN_MODE_LOW_LATENCY` `BluetoothLeScanner.startScan()` filtered strictly to `ParcelUuid(svcUuid)` (`4fafc201-1fbd-459e-8fcc-c5c9c331914b`) with a 3s timeout.
3. On first matching `ScanResult`, stop scanning immediately, update `lastGattMac` if the address changed, and initiate a fresh `connectGatt(TRANSPORT_LE, PHY_LE_1M)`.
4. If the 3s scan finds nothing, wait with existing capped backoff (5s-8s) and repeat so battery stays healthy.
5. Check `BLUETOOTH_SCAN` permission gracefully before scanning (fall back to direct MAC retry if denied).

## Edge Cases & Risks

- Respect Android's undocumented throttle limit of ~5 `startScan` calls per 30s (never restart scan tighter than every 7s!).
- Always stop the active `BluetoothLeScanner` in `STATE_CONNECTED`, `onPause` (when not foregrounded), and `onDestroy`.

## Acceptance Criteria

- [ ] Rebooting ESP32-S3 triggers immediate discovery and reconnect via UUID scan within ~1s of advertising resuming
- [ ] Changing ESP32 MAC/board still auto-connects cleanly by service UUID without forcing manual re-pick
- [ ] Never exceeds Android's 5-scans-per-30s limit (verified via `logcat`)
- [ ] Missing `BLUETOOTH_SCAN` permission falls back gracefully without crashing
