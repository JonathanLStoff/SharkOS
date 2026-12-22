---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: high
epic: epic-connectivity-transport
labels: [healing, ble, android, firmware]
closed: 2026-12-21
---

# Live BLE heartbeat and stale-link auto-recovery

_Source: android/rust_ui/gen/android/app/src/main/java/com/sharkos/MainActivity.kt, main/events.ino_

## Summary

Add a lightweight periodic BLE heartbeat (every 5s while idle and connected) with automatic stale-link detection so silent half-open GATT connections are torn down, cache-refreshed, and healed automatically without user intervention.

## Motivation

On Android BLE stacks, an ESP32 brownout, RF interference burst, or out-of-range walk can leave `isGattConnected == true` while writes silently hang until the 6s timeout. Waiting for the user to notice and manually hit Connect is frustrating.

## Implementation Plan

1. Add a minimal heartbeat command or reuse a lightweight read-only status ping (`sys.ping` returning `{"pong":true,"up":<sec>}`, `< 40 B`).
2. In `MainActivity.kt`, run a `Handler` heartbeat every 5s when `isGattConnected && notificationsEnabled` and no command write is currently in flight.
3. Track `lastRxTimestampMs` updated on *any* incoming notification (so active scans/streams automatically count as alive without sending extra pings!).
4. After 2 consecutive missed heartbeats (~12s idle silence), call `gatt.disconnect()`, `refreshGattCache(gatt)`, `gatt.close()`, set `isGattConnected = false`, emit `emitBleState(false)`, and trigger `scheduleAutoReconnect()`.
5. Pause the heartbeat when the app is explicitly disconnected by the user or while backgrounded without foreground service active.

## Edge Cases & Risks

- Never interrupt an active long-running scan (`wifi.scan`, `sdr.scan`, `diag.run`) just because a ping didn't fire while the radio is busy — `lastRxTimestampMs` resets on any notification, and pause pings during `inFlightWrite`.
- Keep heartbeat traffic minimal so it doesn't noticeably drain battery or interfere with sub-GHz/BLE scanning.

## Acceptance Criteria

- [ ] Simulating a silent disconnect (e.g. pulling ESP32 USB power without clean BLE terminate) triggers automatic teardown and reconnect attempt within ~15s
- [ ] Active streaming scans never trigger a false stale-link reset
- [ ] Reconnection automatically refreshes GATT cache and re-sends `pair.set`
- [ ] Heartbeat adds negligible overhead (`< 40 B` per 5s idle)
