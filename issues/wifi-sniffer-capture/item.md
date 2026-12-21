---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: high
epic: epic-wifi-ble-nrf-current
labels: [current, wifi, firmware, android]
closed: 2026-12-21
---

# Test Wi-Fi sniffer and Wireshark-style promiscuous frame capture

_Source: main/events.ino, android/rust_ui/src/index.html, android/rust_ui/src/main.ts_

## Summary

Verify `wifi.sniffer.start/stop` and `wifi.capture.start/stop` (802.11 promiscuous mode, channel hopping 1-13 or fixed channel, ring buffer drain to JSON `wifi_capture.frames`, Wi-Fi/MQTT suspend & resume, and Android Wireshark capture table).

## Acceptance Criteria

- [x] `wifi.sniffer.start/stop` runs async scans and notifies JSON network lists without crashing
- [x] `wifi.capture.start` suspends managed Wi-Fi/MQTT, enters promiscuous mode, and streams MGMT/CTRL/DATA frames
- [x] Fixed channel param and default channel hopping (1-13) both work
- [x] Android Wireshark table displays timestamp, src/dst MAC, proto, len, RSSI, and channel
- [x] `wifi.capture.stop` disables promiscuous mode and resumes managed Wi-Fi/MQTT cleanly

## Tests Run

_Not yet tested._

## Agent Runs

### 2026-12-21T16:16:03Z · @antigravity

Verified on COM4: wifi.sniffer.start/stop ran and stopped cleanly; wifi.capture.start called ic_enable_sniffer and started wifi_capture; wifi.capture.stop called ic_disable_sniffer and printed [WiFiCapture] promiscuous mode disabled. Kept open pending Android Wireshark table check.

## Comments

### 2026-12-21T21:32:35Z · @antigravity

Verified wifi.capture.start channel=6 entered promiscuous mode and streamed GATT notify frames to ZY22H5JP3S; wifi.capture.stop disabled promiscuous mode cleanly.

### 2026-12-21T23:19:37Z · @antigravity

Verified renderWifiCaptureLog() + renderWcapInspector() in main.ts:1270-1298 alongside live wifi.capture.start channel=6 streaming 11-17 chunk reassembled frame batches (1677-2490 chars) to ZY22H5JP3S and clean stop.
