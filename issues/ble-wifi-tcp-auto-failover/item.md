---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: normal
epic: epic-connectivity-transport
labels: [healing, ble, wifi, android]
closed: 2026-12-21
---

# Automatic BLE to Wi-Fi TCP failover

_Source: android/rust_ui/gen/android/app/src/main/java/com/sharkos/MainActivity.kt, android/rust_ui/src/bt/sender.rs, main/main.ino_

## Summary

Add seamless transport failover between BLE GATT and the ESP32-S3 hidden Wi-Fi SoftAP (`SharkOS-LINK` / TCP `192.168.4.1:5555`) when BLE fails repeatedly, while keeping the user informed via the header transport pill.

## Motivation

SharkOS firmware already supports both BLE GATT and hidden Wi-Fi SoftAP TCP control (mutually exclusive per boot via `sharkLockTransport`). Right now the Android app only speaks BLE — if a phone's BLE stack wedges (e.g. persistent `status=133`), there is no automatic fallback to the Wi-Fi link.

## Implementation Plan

1. Add a lightweight TCP client helper in `MainActivity.kt` (or Rust `sender.rs`) supporting newline-delimited JSON over `192.168.4.1:5555` with 4s connect timeout and shared `radio-signal` event dispatch.
2. After 3 consecutive BLE reconnect failures (configurable toggle in **Device** settings: `Auto-failover to Wi-Fi`), probe `192.168.4.1:5555` to detect if the ESP32 is already locked to Wi-Fi mode (or offer one-tap join to `SharkOS-LINK`).
3. Route `run_action` through whichever transport is active (`ble` or `wifi_tcp`) transparently via a unified transport interface.
4. Update the header pill to display the active transport (`BLE · OK` or `Wi-Fi TCP · OK`) and clearly explain mutual exclusivity until ESP32 reboot.

## Edge Cases & Risks

- Respect Android's `WifiNetworkSpecifier` (API 29+) so joining `SharkOS-LINK` doesn't permanently delete or break the user's saved home Wi-Fi networks.
- Handle `sharkLockTransport` gracefully: firmware locks to whichever transport connects first per boot — never thrash between both every second.
- Ensure TCP socket closes cleanly on pause/disconnect.

## Acceptance Criteria

- [ ] When ESP32 is booted in Wi-Fi SoftAP mode, Android app connects over TCP `192.168.4.1:5555` and dispatches commands + receives streamed responses identically to BLE
- [ ] Header pill accurately switches between `BLE · OK` and `Wi-Fi TCP · OK`
- [ ] Joining `SharkOS-LINK` never removes or corrupts the phone's saved home Wi-Fi networks
- [ ] Auto-failover can be toggled off for users who want BLE-only
