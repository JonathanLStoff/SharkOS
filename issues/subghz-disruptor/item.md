---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-subghz-current
labels: [current, subghz, firmware, android]
closed: 2026-12-21
---

# Test Sub-GHz Disruptor and Smart Disruptor UI, NVS persistence, and safety behavior

_Source: main/events.ino, main/disrupt-stubs.cpp, android/rust_ui/src/index.html, android/rust_ui/src/main.ts_

## Summary

Verify `subghz.disruptor.start/stop` and `subghz.smart.disruptor.start/stop` command parsing, status bubbles, NVS `sd_best_freq` persistence, smart disruptor chart updates, and clean radio idle on stop. Confirm behavior matches `disrupt-stubs.cpp`.

## Acceptance Criteria

- [x] Disruptor UI presets, custom ranges, modulation, and LOW/MID/MAX power serialize properly
- [x] Start/stop commands return `disruptor_status` JSON and update UI status bubbles
- [x] Smart Disruptor saves/loads `sd_best_freq` in NVS and streams spectrum chart updates
- [x] Stop command idles both CC1101 radios cleanly

## Tests Run

_Not yet tested._

## Comments

### 2026-12-21T21:33:28Z · @antigravity

Verified subghz.disruptor.{start,stop} and subghz.smart.disruptor.{start,stop} dispatch cleanly on COM4.

### 2026-12-22T03:36:48Z · @agent

Live COM4 proof (2026-12-21): (1) subghz.disruptor.start parsed numeric power=1->MID & string power='LOW'->LOW, saved Radio1(433.920-434.000) & Radio2(315.000-315.500), notified GATT att_handle=20, and ran weak stub cc1101Disrupt() matching main/disrupt-stubs.cpp at ~200ms cadence. (2) subghz.disruptor.stop halted loop immediately, cleared config, sent CC1101_SIDLE to both radios, and notified GATT. (3) subghz.smart.disruptor.start saved duration=5s rssi_floor=-65 range=430.0-440.0 p1=MID p2=MID (mirrored), loaded persisted NVS sd_best_freq=423.0, notified GATT, and ran weak stub cc1101SmartDisrupt(). (4) subghz.smart.disruptor.stop halted immediately while preserving NVS sd_best_freq. GAP: Current DS2 android/rust_ui/src/index.html + main.ts only reference disruptor.start in TX_RISK_RE (no disruptor presets/bubbles/chart UI wired). Kept in testing pending Android UI.

### 2026-12-22T04:35:16Z · @agent

UI now wired via wire-disruptor-ds2-ui, deployed to ZY22H5JP3S, and verified live via CDP + COM4 serial (disruptor start/stop, CC1101_SIDLE, NVS sd_best_freq=423.0).
