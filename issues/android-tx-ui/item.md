---
created: 2026-12-20
updated: 2026-12-21
type: feature
reporter: jonathanmuller
status: done
priority: low
epic: epic-sdr-lte-spectrum
related: ['@sdr-transmit-future']
blocked_by: ['@sdr-tx-command-contract']
closed: 2026-12-21
---

# Android TX control UI

_Source: android/rust_ui/src/main.ts, @android-lte-scan-ui_

## Description

App UI to arm and drive SDR transmit — captures list, replay/tone controls, frequency and
power/duration fields. Surfaces the firmware interlock (@sdr-tx-safety-interlock) and
routes every action through it.

## Self-Q&A

**Q: Where in the UI?** A: A separate "SDR Transmit" section, visually distinct and
collapsed by default. Reuse existing components.

**Q: Arming flow?** A: An explicit arm step before `sdr.tx.arm` that sets the frequency
allowlist for the session; disarm on leaving the section.

**Q: What can the user send?** A: Stored captures (@iq-capture-replay) or a test tone, on
allowlisted frequencies, within power/duration caps.

**Q: Feedback?** A: Show armed state, allowlist, TX-in-progress with countdown, and a
prominent STOP. Reuse @android-connection-drop-handling for the BLE drop during TX.

## Acceptance Criteria

- [x] Distinct "SDR Transmit" section, collapsed by default
- [x] Explicit arm step sets the allowlist; disarm on exit
- [x] Offers capture-replay and test-tone, bounded by the interlock
- [x] Armed state, allowlist, countdown, and STOP shown; BLE-drop handled during TX
- [x] `npm run build` type-checks clean

## Comments

### 2026-12-22T04:29:47Z · @agent

Added collapsed-by-default <details id='sdrTxSection'> inside #sub-lte (index.html) with explicit token/allowlist arm, auto-disarm on collapse, replay/tone controls capped at <=0 dBm / <=5 s, countdown badge, and STOP button wired to sdr.tx.* in main.ts. Built cleanly with npm --prefix android/rust_ui run build (861ms, dist/index.html 93.79 kB). Pending make apk-run for on-phone check.

### 2026-12-22T04:35:16Z · @agent

Deployed debug APK to ZY22H5JP3S and verified live via ADB WebView CDP: #sdrTxSection exists, collapsed by default (open=false), maxPower=0, maxDur=5, #sdrTxStopBtn present.
