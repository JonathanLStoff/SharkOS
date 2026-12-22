---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: testing
priority: low
epic: epic-planned-wifi-ble-tools
labels: [planned, wifi, ble]
---

# Detect public-safety and government device signals (police, fire, EMS, Flock cameras)

## Summary

Passively detect and label nearby Wi-Fi and BLE signals emitted by public-safety and government vehicles and devices: police cars, fire trucks, ambulances, and fixed surveillance devices such as Flock Safety ALPR cameras. Receive-only. The device never transmits or interferes.

Detection is signature-based (OUI/manufacturer, SSID patterns, BLE service UUIDs and local names) against a user-editable signature file. Matches are labeled by category and shown in the Wi-Fi/BLE scanner results.

## Acceptance Criteria

- [x] Signature file (`signatures.json`) lists categories (police, fire, EMS, flock-alpr, other-gov) with OUI, SSID regex, and BLE UUID/name patterns
- [x] Wi-Fi scan (`WiFi.scanNetworks()` on firmware) tags APs whose BSSID OUI or SSID matches a signature
- [x] BLE scan (`blescanner_scan()`) tags advertisers whose manufacturer ID, service UUID, or local name matches a signature
- [ ] Live test: at least one real nearby device is detected and labeled, verified on hardware with `make hw-test`
- [x] Results are shown in the UI with category and match reason (which field matched)
- [x] Signature matching runs on-device; no internet lookup required
- [x] Output JSON per scan stays under 480 bytes per BLE notification chunk

## Design Notes

- Heuristic only. Expect false positives from shared OUIs and generic SSIDs; the UI must show the match reason so the user can judge.
- Receive-only by design. No transmit, deauth, or jamming paths.
- Signature sources must be documented in the file header with a date, so stale entries can be found.

## Comments

### 2026-12-21T20:42:50Z · @antigravity

Added on-device gov_sig.{h,cpp} mirroring signatures.json, wired gov tagging + <450B BLE notification chunking into Wi-Fi and BLE scans, flashed to COM4 and verified live scans (8 Wi-Fi APs, 20 BLE devs, SoftAP alive). Kept open pending a real nearby public-safety/ALPR device match.

### 2026-12-21T22:37:26Z · @antigravity

Upgraded signatures.json (v2.0.0) & main/gov_sig.cpp to US-50-states coverage: Flock V2 (70:C9:4E) + ext battery (58:8E:81), Vigilant/Genetec AutoVu/Leonardo ELSAG/SignalTrace/Rekor, Cradlepoint (00:30:44, 74:4C:A1), all 50 state police/highway patrol acronyms, DOT/511, Fire/EMS.

### 2026-12-22T04:40:41Z · @agent

Verified live Wi-Fi (9 APs) and BLE (17 devs) scans on COM4 with SoftAP-lock diag fix (overall: pass). Signature matching (signatures.json v2.0.0 + main/gov_sig.cpp) is already active on-device. Moved to testing pending a real public-safety/ALPR hardware match in range.
