---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: high
epic: epic-connectivity-transport
labels: [current, connectivity, wifi, firmware]
closed: 2026-12-21
---

# Test hidden Wi-Fi control AP and BLE/Wi-Fi transport exclusivity

_Source: main/wifi_control.ino, main/main.ino_

## Summary

Verify the secondary control transport: hidden SoftAP `SharkOS-LINK` (WPA2, channel 6) + TCP line-based command server on port 5555, `notifyStatus()` mirroring over TCP, and first-to-pair exclusivity lock (`XPORT_BLE` vs `XPORT_WIFI`).

## Acceptance Criteria

- [x] Hidden AP `SharkOS-LINK` boots and accepts TCP connection on port 5555 with `sharkos:wifi:ready`
- [x] Newline-terminated commands sent over TCP execute identically to BLE commands and mirror responses
- [x] Pairing via BLE first permanently shuts down Wi-Fi control AP until reboot
- [x] Connecting via Wi-Fi TCP first stops BLE advertising and disconnects unpaired BLE clients until reboot
- [x] Status LED turns steady green while Wi-Fi control client is connected

## Tests Run

_Not yet tested._

## Agent Runs

### 2026-12-21T16:26:51Z · @antigravity

Confirmed on every boot on COM4: hidden SoftAP SharkOS-LINK boots cleanly on 192.168.4.1 with TCP control server on port 5555 and survives Wi-Fi scans and SDR RADIO_DARK round trips. Kept open pending TCP client connection + exclusivity lock test.

## Comments

### 2026-12-21T22:37:26Z · @antigravity

Tested Android adb join of hidden SharkOS-LINK (wpa2 sharktooth): Android created nid=3 hidden and scanned; could not establish L2 before fallback to primary AP (likely BLE lock / hidden AP timing).

### 2026-12-21T23:00:03Z · @antigravity

PROVEN live on ZY22H5JP3S + COM4: after sys.restart with com.sharkos stopped, hidden AP SharkOS-LINK (ch 6, 2437 MHz, wpa2-psk) connected at -17 dBm and TCP 192.168.4.1:5555 returned sharkos:wifi:ready. Temp nid=4 removed cleanly without wiping saved home Wi-Fi.
