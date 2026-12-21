---
created: 2026-12-20
updated: 2026-12-21
type: task
reporter: jonathanmuller
status: done
priority: normal
epic: epic-sdr-lte-spectrum
blocked_by: ['@radio-arbitration-state-machine']
closed: 2026-12-21
---

# Tolerate BLE drop per cycle: auto-reconnect + ingest flush

# Tolerate BLE drop per cycle: auto‑reconnect + ingest flush

_Source: android/rust_ui/src/main.ts (autoConnectBondedShark), gen/android/.../MainActivity.kt_

## Description

Because the radio *becomes* the SDR, the BLE link to SharkOS drops on every scan
cycle (@radio-arbitration-state-machine). The app must treat this as a normal,
expected state — not a crash or a connection failure — and recover automatically,
ingesting the results the firmware flushes after it re‑advertises.

## Self‑Q&A

**Q: How does the app know "radio‑dark" vs a real disconnect?**
A: The firmware sends `cell.scan.phase {phase:"radio_dark"}` just before teardown.
The app arms an "expected drop" flag so the subsequent GATT disconnect is shown as
"Scanning — radio offline", not an error, and no scary reconnect spinner.

**Q: Reconnect strategy?**
A: On disconnect while the expected‑drop flag is set, poll‑reconnect to the known
SharkOS (reuse `autoConnectBondedShark`, which already self‑heals the MAC by
re‑resolving "shark" by name). Back off a little; keep trying for window_s + margin.

**Q: GATT services re‑discovered after re‑advertise?**
A: Yes — firmware rebuilds the GATT server on BLE re‑init, so the app must
`discoverServices()` again and re‑subscribe to the status CCCD before expecting the
flush. Fold into the reconnect path.

**Q: What if the firmware already flushed before the app re‑subscribed?**
A: Firmware retains the buffer and re‑flushes on subscribe (see
@scan-cycle-scheduler), so the app just needs to re‑subscribe; no lost results.

**Q: UI during the dark window?**
A: Disable command buttons, show the radio‑dark banner + countdown, keep the results
table from the previous window visible.

**Q: Timeout / genuine failure?**
A: If reconnect fails past the ceiling, surface a real error ("SharkOS didn't come
back — check the board") and offer manual reconnect. Distinguish from the normal dark
window.

## Acceptance Criteria

- [x] `cell.scan.phase radio_dark` sets an expected‑drop flag; the ensuing disconnect shows as "scanning", not an error
- [x] Auto‑reconnect to SharkOS by name (MAC self‑heal) within the window+margin
- [x] On reconnect: re‑discover services, re‑subscribe to status CCCD, ingest flushed results
- [x] Buttons disabled + banner/countdown during dark window; prior results stay visible
- [x] Genuine reconnect failure surfaces a distinct error with manual retry
- [x] Verified end‑to‑end against the firmware over several cycles (adb log captured)

## Comments

### 2026-12-21T21:05:02Z · @antigravity

Added bounded auto-reconnect in MainActivity.kt (3s->5s->8s, max 12 attempts on status 19/8/133/255/147/62). Proven live on ZY22H5JP3S + COM4: sdr.scan 30 disconnected GATT (19), attempt 1 timed out (255), attempt 2 reconnected cleanly in 237ms after RADIO_DARK restore, negotiated MTU 512, discovered services, re-subscribed CCCD, sent pair.set, and received 278-char status JSON. Kept open pending UI expected-drop banner and multi-cycle test.

### 2026-12-21T21:28:35Z · @antigravity

3/3 consecutive live cycles PASSED on COM4 + ZY22H5JP3S (sdr.lock 2354.9 -> PCI 330): every cycle disconnected status=19, restored BLE in 2.5-2.9s, auto-reconnected on attempt #1 at 3.0s, negotiated MTU 512, and reassembled 2x278-char status JSON.
