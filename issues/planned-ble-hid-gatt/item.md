---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: open
priority: normal
epic: epic-planned-wifi-ble-tools
labels: [planned, ble, firmware, android]
---

# Implement BLE HID (Mouse/Keyboard/Script), BLE Packet Sniffer, and GATT Explorer

_Source: README.md, main/disabled_modules/ble-mouse.ino, android/rust_ui/src/index.html_

## Summary

Implement the planned BLE toolset listed in `README.md` and `index.html`: re-enable/port `ble-mouse.ino`, add BLE Keyboard and BLE Script execution, implement BLE Packet Sender / Packet Sniffer, and add a GATT Explorer to inspect services and characteristics of discovered devices.

## Acceptance Criteria

- [ ] BLE Mouse, BLE Keyboard, and BLE Script modes work without breaking control transport
- [ ] BLE Packet Sniffer and BLE Packet Sender wired end-to-end
- [ ] GATT Explorer connects to a target peripheral and lists services/characteristics

## Comments

### 2026-12-21T21:40:44Z · @antigravity

Confirmed CMD_BLE_GATT_EXPLORE (ble.gatt.explore) is implemented in main/events.ino:2412. Kept open pending BLE HID (Mouse/Keyboard) & target peripheral GATT test.

### 2026-12-21T22:37:26Z · @antigravity

Verified ble.gatt.explore (mac 50:16:F4:49:C8:3F) dequeued, dispatched, and cleanly restored NimBLE advertising on COM4.

### 2026-12-22T04:44:40Z · @agent

Live COM4 verification (2026-12-21): ble.gatt.explore (mac c0:23:8d:6c:99:11) dispatched cleanly and notified GATT att_handle=20 without dropping the Android phone connection. Kept open pending BLE HID (Mouse/Keyboard/Script) re-port and full service/characteristic listing against a connectable peripheral.
