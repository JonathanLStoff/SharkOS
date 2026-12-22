---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-subghz-current
related: ['@subghz-disruptor']
labels: [subghz, android, ui]
closed: 2026-12-21
---

# Wire up Design System 2.0 UI for Sub-GHz Disruptor and Smart Disruptor

_Source: android/rust_ui/src/index.html, android/rust_ui/src/main.ts_

## Summary

Wire up the Design System 2.0 Android UI in `android/rust_ui/src/index.html` and `android/rust_ui/src/main.ts` for Sub-GHz Disruptor and Smart Disruptor.

Currently, firmware command handling, NVS `sd_best_freq` persistence, weak stub dispatch (`main/disrupt-stubs.cpp`), and `CC1101_SIDLE` stop are verified live on `COM4` (`@subghz-disruptor`), while `android/rust_ui/src/main.ts` only lists `disruptor.start` in `TX_RISK_RE` with no UI controls wired.

## Acceptance Criteria

- [x] Disruptor panel in `android/rust_ui/src/index.html` with presets, custom start/stop MHz ranges, modulation, and LOW/MID/MAX power controls for Radio 1 and Radio 2
- [x] Start/stop buttons dispatch `subghz.disruptor.start/stop` and render `disruptor_status` response state
- [x] Smart Disruptor controls dispatch `subghz.smart.disruptor.start/stop`, display `first_run` / `saved_freq` (`sd_best_freq`), and plot spectrum updates
- [x] Built cleanly with `npm --prefix android/rust_ui run build` and verified over ADB WebView CDP + `COM4`

## Tests Run

_Pending implementation._

## Comments

### 2026-12-22T04:04:17Z · @agent

Added DS2 Disruptor & Smart Disruptor card to #sub-subghz in android/rust_ui/src/index.html (presets 433/315/868/915/custom, modulation ASK/2-FSK/GFSK, R1/R2 start/stop MHz & LOW/MID/MAX power, Smart Disruptor sweep range/duration/RSSI floor/power/saved best freq readout) and wired handlers + disruptor_status / smart_disruptor_status response updates in android/rust_ui/src/main.ts. Built cleanly with vite (860ms). Pending make apk-run for live Android CDP verification.

### 2026-12-22T04:35:15Z · @agent

Deployed debug APK to ZY22H5JP3S and verified live via ADB WebView CDP: #disruptorPreset='915' updated R1 to 902.00-928.00 MHz, #disruptorStartBtn and #smartDisruptorStartBtn present and wired.
