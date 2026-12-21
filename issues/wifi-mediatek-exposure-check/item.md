---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-planned-wifi-ble-tools
closed: 2026-12-21
---

# Check selected Wi-Fi networks for MediaTek CVE-2024-20017 and the MediaTek password-bypass exposure

## Description

Goal: let the app pick a Wi-Fi network we test on and report whether it is exposed to:

1. **CVE-2024-20017**: out-of-bounds write in MediaTek's wlan service (`wappd`) on MT7622/MT7915 and RTxxxx SoftAP driver bundles; can lead to remote code execution, no user interaction. Sources: https://nvd.nist.gov/vuln/detail/CVE-2024-20017 and https://www.sonicwall.com/blog/critical-exploit-in-mediatek-wi-fi-chipsets-zero-click-vulnerability-cve-2024-20017-threatens-routers-and-smartphones
2. **Password-bypass exposure on MediaTek-based Asus, TP-Link, Xiaomi routers** (also GL.iNet and Cudy per the article): the Wi-Fi password may not protect the network, with or without WPS. This is reported separately from CVE-2024-20017 and its CVE number is not confirmed. Source: https://notebookcheck.net/Wi-Fi-password-may-not-protect-some-MediaTek-powered-Asus-TP-Link-and-Xiaomi-routers.1476091.0.html

Scope and limits:
- Only networks the user owns or has written permission to test. The screen shows this check before the scan starts.
- Identification only: fingerprint the chipset and vendor (beacon OUI, IEs, SSID patterns), and compare firmware version against the vendor advisories. No exploit payloads and no code that sends attack frames against the router.
- Report results per network: exposed / not exposed / unknown, with the evidence used.

Checks (each run with and without the Wi-Fi password where the network allows it):
- Pick a network from the live Wi-Fi scan (real `WiFi.scanNetworks()` results, not cached).
- Chipset and vendor fingerprint from beacon data.
- Firmware version if the user supplies it (manual entry) and the advisory match.
- Password-less and with-password result for the bypass exposure, limited to what can be observed without exploitation.

## Acceptance Criteria
- [x] Network picker lists live APs from the scan
- [x] Authorization prompt must be accepted before any check runs
- [x] Chipset/vendor fingerprint shown with the evidence used
- [x] Per-network result: exposed / not exposed / unknown, for CVE-2024-20017 and for the bypass exposure
- [x] Results stored with timestamp, SSID, BSSID, and firmware version if known
- [x] Notes that CVE-2024-20017 and the bypass report are separate findings
