---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: normal
epic: epic-connectivity-transport
labels: [healing, ble, android]
closed: 2026-12-21
---

# Android BLE foreground service and partial WakeLock

_Source: android/rust_ui/gen/android/app/src/main/java/com/sharkos/MainActivity.kt, android/rust_ui/gen/android/app/src/main/AndroidManifest.xml_

## Summary

Optionally move/anchor persistent BLE GATT connection management in an Android foreground service with a low-priority persistent notification and scoped partial `WakeLock` so long scans, sniffer sessions, and reconnect loops survive screen-off and app switching.

## Motivation

Android Doze mode and aggressive OEM background killers throttle `Handler.postDelayed` reconnect timers and suspend BLE notifications seconds after the screen locks — breaking continuous sniffer recordings, jammer guard monitoring, and background healing.

## Implementation Plan

1. Add `FOREGROUND_SERVICE_CONNECTED_DEVICE` and `WAKE_LOCK` permissions + `<service>` entry in `AndroidManifest.xml` (respecting Android 14+ foreground service type requirements).
2. Create `SharkBleService.kt` with a minimal ongoing notification showing connection state (`Connected · SharkOS`, `Reconnecting…`, or `Offline`) plus a **Disconnect** notification action.
3. Bind `MainActivity` to `SharkBleService` and keep GATT ownership + `reconnectHandler` inside the service lifecycle (toggleable via a **Keep Alive in Background** switch in **Device** settings).
4. Acquire a timed partial `WakeLock` only while a scan/capture is active or during active reconnect recovery; release it when idle or disconnected to preserve battery.

## Edge Cases & Risks

- Request `POST_NOTIFICATIONS` gracefully on Android 13+ before starting the service notification.
- Make sure tapping **Disconnect** stops the service and releases the `WakeLock` cleanly so the app never leaks battery.
- Keep compatibility with the existing `onDestroy()` cleanup path.

## Acceptance Criteria

- [ ] With **Keep Alive** enabled, locking the phone screen for 2 minutes does not drop an active BLE connection or stop incoming sniffer packets
- [ ] Ongoing notification accurately reflects `Connected`, `Reconnecting`, and `Disconnected` states
- [ ] Tapping **Disconnect** on the notification stops the service and releases the `WakeLock`
- [ ] Zero SecurityExceptions on Android 14+ (proper `connectedDevice` FGS type declared)
