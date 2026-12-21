---
created: 2026-11-28
updated: 2026-11-28
type: task
status: done
priority: high
epic: epic-planned-wifi-ble-tools
closed: 2026-11-28
---

# Wire remaining firmware and Android commands

_Source: android/rust_ui/src/bt/commands.rs, main/commands.h, main/events.ino, android/rust_ui/src/index.html_

## Description

Implement firmware dispatch and Android UI controls for the 17 command keys added to commands.rs (ble.gatt.explore, hid.script, nfc.emulate, nfc.p2p, dht.read, gps.read, gpio.monitor.start/stop, files.write/read/rename/delete, sd.format, sd.flash, wifi.beacon.send, wifi.spoofer.start/stop).
