---
created: 2026-12-20
updated: 2026-12-20
type: feature
reporter: jonathanmuller
status: open
priority: low
epic: epic-sdr-lte-spectrum
related: ['@sdr-transmit-future']
blocked_by: ['@sdr-tx-command-contract']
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

- [ ] Distinct "SDR Transmit" section, collapsed by default
- [ ] Explicit arm step sets the allowlist; disarm on exit
- [ ] Offers capture-replay and test-tone, bounded by the interlock
- [ ] Armed state, allowlist, countdown, and STOP shown; BLE-drop handled during TX
- [ ] `npm run build` type-checks clean
