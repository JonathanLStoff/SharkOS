---
created: 2026-11-28
updated: 2026-11-28
type: feature
status: done
priority: high
epic: epic-planned-sd-system-apps
labels: [planned, logging, ui]
closed: 2026-11-28
---

# Build & deploy Home Assistant SharkOS integration and web controller

_Source: homeassistant/custom_components/sharkos/_

## Summary
Build a Home Assistant custom integration (`homeassistant/custom_components/sharkos/`) and Lovelace web controller card so SharkOS exposes real HA entities (status, diagnostics, last signal, scan/record/replay/spoof controls) and installs onto the Home Assistant server.

## Acceptance Criteria
- [ ] Custom integration registers SharkOS device & entities in Home Assistant
- [ ] Web UI controller panel/card controls SharkOS (Sub-GHz, BLE, Wi-Fi, NFC, IR, Diag, record/replay/spoof)
- [ ] Deployed and verified on the Home Assistant server with live SharkOS entities visible
