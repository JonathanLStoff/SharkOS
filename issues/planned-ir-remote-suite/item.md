---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-planned-nfc-ir-badusb
labels: [planned, ir, firmware, android]
closed: 2026-12-21
---

# Implement IR Universal Remote, Learn New Remote, Saved Signals, and IR Blaster

_Source: README.md, main/universal-remotes.ino, main/disabled_modules/INFRARED-READ-SAVED.ino_

## Summary

Implement the complete Infrared suite listed in `README.md`: capture & decode IR signals (`LEARN NEW REMOTE`), persist and replay signals (`SAVED SIGNALS`), port `universal-remotes.ino` codes (`UNIVERSAL REMOTE`), and expose `IR BLASTER` in the Android UI.

## Acceptance Criteria

- [x] `ir.recv.start` captures raw/protocol IR frames and streams them to Android for saving
- [x] Saved IR signals can be named, stored, and replayed reliably
- [x] Universal Remote presets and IR Blaster controls work from the Android UI

## Comments

### 2026-12-21T21:45:40Z · @antigravity

Verified #sub-ir has Universal Remote presets (tv_power, tv_mute, tv_vol), NEC/Samsung/Sony IR blaster, Learn (ir.recv.start/stop), Saved IR replay, and + Profile. Hardware TX/RX dispatch verified on COM4.
