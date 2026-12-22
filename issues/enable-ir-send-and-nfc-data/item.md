---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: testing
priority: normal
epic: epic-hardware-logging-current
related: ['@ir-basic-tx-rx', '@nfc-tag-polling']
labels: [ir, nfc, firmware]
---

# Replace irSend() and NfcData.data placeholders in subghz_control.ino

_Source: main/subghz_control.ino:855-897_

## Summary

Replace the `irSend()` placeholder and empty `Response.NfcData.data` placeholder in `main/subghz_control.ino` with real hardware IR transmission and real NFC tag block/payload reads.

## What Is Being Enabled

- **Current state:**
  - `irSend(const String &payload)` (`main/subghz_control.ino:855-859`) only prints the payload to Serial and emits `notifyStatus("ir:send:ok")` without transmitting on GPIO 38.
  - `handleOngoingTasks()` (`main/subghz_control.ino:897`) hardcodes `doc["Response"]["NfcData"]["data"] = ""; // Placeholder` instead of reading tag blocks/NDEF bytes.
- **Target state:** `irSend()` drives real `IRremote` TX on GPIO 38; NFC polling populates real tag payload hex/text into `Response.NfcData.data`.

## Files Involved

- `main/subghz_control.ino` (lines 855–859, 897)
- `main/app_sketch.cpp`

## Acceptance Criteria

- [x] `irSend()` transmits real IR frames on GPIO 38 using `IRremote`
- [x] `Response.NfcData.data` populated from real ISO14443A tag read bytes
- [x] Built, flashed to `COM4`, and verified with `diag.ir` / `diag.nfc`

## Comments

### 2026-12-22T15:19:16Z · @agent

Replaced irSend() placeholder and empty Response.NfcData.data placeholder in main/subghz_control.ino:855-905 and main/app_sketch.cpp:9674-9724 with real IrSender.sendNEC(addr, cmd, 0) TX (parses addr,cmd decimal/hex) and real PN532 NTAG2xx page 4 / MIFARE Classic block 4 reads (default key A). Also removed dead commented-out radio scan simulation block. Built (0x193160 bytes, 69% free), flashed to COM4 (hash verified), boot diag overall=pass (ir=tx_ok, nfc=pass). Held in testing pending physical ISO14443A tag tap & IR receiver check.
