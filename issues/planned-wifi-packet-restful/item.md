---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: low
epic: epic-planned-wifi-ble-tools
labels: [planned, wifi, android, firmware]
closed: 2026-12-21
---

# Implement Wi-Fi Packet Sender, Spoofer, and RESTful Request UI tools

_Source: android/rust_ui/src/index.html_

## Summary

Implement or wire the remaining Wi-Fi submenu buttons currently present in `index.html`: `wifi-packet-sender`, `wifi-spoofer`, and `wifi-restful`.

## Acceptance Criteria

- [x] RESTful Request tool allows sending HTTP/HTTPS requests and viewing responses from the app
- [x] Wi-Fi Packet Sender and Spoofer scopes defined and wired safely to firmware/backend

## Comments

### 2026-12-21T21:38:18Z · @antigravity

Verified RESTful tool wired via lib.rs::send_http_request + #restSendBtn, and verified wifi.spoofer.start/stop live on COM4 (Started background scan: wifi_spoofer -> [WiFiSpoofer] SoftAP stopped).
