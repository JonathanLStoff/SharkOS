---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: open
priority: normal
epic: epic-hardware-logging-current
labels: [current, nfc, firmware, android]
---

# Test PN532 NFC passive tag polling (ISO14443A)

_Source: main/events.ino, main/nfc-menu.ino_

## Summary

Verify `nfc.poll.start/stop` polling PN532 over I2C for ISO14443A tags and sending `Response.NfcData.uid` JSON notifications to the Android UI.

## Acceptance Criteria

- [ ] `nfc.poll.start` detects MIFARE/ISO14443A tags and emits accurate hex UID JSON
- [ ] Android NFC view displays scanned UIDs cleanly
- [x] `nfc.poll.stop` halts polling and clears `readingNfc`
- [x] Missing PN532 hardware fails gracefully without hanging main loop

## Tests Run

_Not yet tested._

## Agent Runs

### 2026-12-21T15:36:34Z · @antigravity

Verified on COM4: nfc.poll.start/stop started and stopped cleanly; diag.nfc read PN532 FW=0x32010607, ran 150ms RF poll OK, post-NFC CC1101#1 VER=0x14. Kept open pending physical ISO14443A tag tap to verify UID JSON.

## Comments

### 2026-12-21T21:40:05Z · @antigravity

Verified nfc.write dispatch, PN532 FW=0x32010607, 150ms ISO14443A poll OK, and post-NFC CC1101 #1 VER=0x14 on COM4. Kept open pending physical tag tap.
