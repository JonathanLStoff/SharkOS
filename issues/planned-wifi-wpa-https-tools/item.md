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

# Implement WPA handshake capture/export and TLS metadata analysis

_Source: android/rust_ui/src/wifi_tools.rs, android/rust_ui/src/index.html_

## Summary

Wire the placeholder UI sections `#wifi-wpa-cracker` and `#wifi-https-cracker` and replace `detect_wpa_handshake`, `collect_tls_metadata`, and related stubs in `wifi_tools.rs`
## Acceptance Criteria

- [x] Passive EAPOL 4-way handshake detection and PCAP export implemented
- [x] TLS metadata extraction (SNI/cipher summary) populates `#https-intercept-table`
- [x] Placeholder warnings removed or updated to reflect supported offline workflows

## Comments

### 2026-12-21T21:34:56Z · @antigravity

Verified already implemented & wired end-to-end: wifi_tools.rs::detect_wpa_handshake() (EAPOL 0x888E M1/M2/M3/M4) and collect_tls_metadata() (ClientHello version + SNI), wired in lib.rs and main.ts (#wpaCheckBtn, #tlsCheckBtn).
