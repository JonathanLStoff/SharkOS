---
created: 2026-11-27
updated: 2026-11-28
type: feature
status: done
priority: normal
epic: epic-subghz-current
labels: [current, subghz, firmware, android]
closed: 2026-11-28
---

# Test CC1101 dual-radio loopback self-test (subghz.test)

_Source: main/subghz_control.ino, main/events.ino_

## Summary

Verify `subghz.test` (`performCc1101TestDetailed`) 433 MHz TX/RX loopback between CC1101 radio 1 and radio 2 and the Android pass/fail result display.

## Acceptance Criteria

- [ ] Triggering "Radio Test" in Sub-GHz menu executes `subghz.test` on ESP32
- [ ] Radio 1 <-> Radio 2 loopback passes with expected RSSI/payload match when both radios are healthy
- [ ] Pass/fail screen renders detailed diagnostics cleanly and handles failure cases gracefully

## Tests Run

_Not yet tested._
