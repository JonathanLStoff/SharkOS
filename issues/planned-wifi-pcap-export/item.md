---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-planned-wifi-ble-tools
labels: [planned, wifi, android]
closed: 2026-12-21
---

# Implement Wi-Fi PCAP export and capture filtering

_Source: android/rust_ui/src/wifi_tools.rs, android/rust_ui/src/index.html_

## Summary

Replace `export_pcap` and `start_wifi_capture` / `stop_wifi_capture` `not_implemented` stubs in `wifi_tools.rs` so frames captured by `wifi.capture.start` can be filtered in the UI and saved as standard `.pcap` files readable by Wireshark.

## Acceptance Criteria

- [x] Captured 802.11 frame metadata/payloads export to valid `.pcap` files
- [x] Filter input in `#wifi-wireshark` filters displayed/saved frames
- [x] Saved `.pcap` opens cleanly in desktop Wireshark

## Comments

### 2026-12-21T21:34:56Z · @antigravity

Verified already implemented & wired end-to-end: wifi_tools.rs::export_pcap() outputs valid libpcap (0xA1B2C3D4, v2.4, LINKTYPE_IEEE802_11=105), lib.rs exposes export_wifi_pcap/export_wifi_pcap_bytes, main.ts wires #wcapFilter and save dialog.
