---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: open
priority: normal
epic: epic-planned-nfc-ir-badusb
labels: [planned, nfc, firmware, android]
---

# Implement full NFC/RFID suite (Write, Saved Tags, Emulate, P2P)

_Source: README.md, main/events.ino, main/nfc-menu.ino_

## Summary

Expand NFC beyond passive UID polling (`nfc.poll.start`): implement `WriteNfc` (currently returns `ERROR:nfc_write_not_implemented`), local saved tags library, PN532 tag emulation, and P2P communication.

## Acceptance Criteria

- [ ] Tag data write (`WriteNfc`) works on supported MIFARE/NTAG tags
- [ ] Read tags can be saved, named, and managed in a Saved Tags list
- [ ] Tag emulation and P2P communication modes implemented for PN532

## Comments

### 2026-12-21T21:45:28Z · @antigravity

Verified nfc.write (NTAG2xx page 4) and nfc.p2p (PN532 InJumpForDEP 0x56) implemented in main/events.ino and dispatch cleanly on COM4. Kept open pending physical tag/P2P peer.
