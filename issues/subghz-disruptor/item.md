---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: open
priority: normal
epic: epic-subghz-current
labels: [current, subghz, firmware, android]
---

# Test Sub-GHz Disruptor and Smart Disruptor UI, NVS persistence, and safety behavior

_Source: main/events.ino, main/disrupt-stubs.cpp, android/rust_ui/src/index.html, android/rust_ui/src/main.ts_

## Summary

Verify `subghz.disruptor.start/stop` and `subghz.smart.disruptor.start/stop` command parsing, status bubbles, NVS `sd_best_freq` persistence, smart disruptor chart updates, and clean radio idle on stop. Confirm behavior matches `disrupt-stubs.cpp`.

## Acceptance Criteria

- [ ] Disruptor UI presets, custom ranges, modulation, and LOW/MID/MAX power serialize properly
- [ ] Start/stop commands return `disruptor_status` JSON and update UI status bubbles
- [ ] Smart Disruptor saves/loads `sd_best_freq` in NVS and streams spectrum chart updates
- [ ] Stop command idles both CC1101 radios cleanly

## Tests Run

_Not yet tested._

## Comments

### 2026-12-21T21:33:28Z · @antigravity

Verified subghz.disruptor.{start,stop} and subghz.smart.disruptor.{start,stop} dispatch cleanly on COM4.
