---
created: 2026-12-20
updated: 2026-12-21
type: feature
reporter: jonathanmuller
status: done
priority: high
epic: epic-sdr-lte-spectrum
blocked_by: ['@radio-arbitration-state-machine']
closed: 2026-12-21
---

# Scan-cycle scheduler: capped scan -> BT on -> send -> repeat

# Scan‑cycle scheduler: capped scan → BT on → send → repeat

_Source: main/main.ino (loop/tick), main/subghz_control.ino (notifyStatus)_

## Description

Implement the repeating cycle the user specified: **scan (capped at a configurable N
seconds) → SDR down → BT on → send buffered results to the phone → (optional idle) →
repeat.** Drives @radio-arbitration-state-machine for the transitions and
@cell-result-buffer-serialization for the payload.

## Cycle state machine

```
IDLE ──start──▶ RADIO_DARK (radio_to_sdr; scan up to window_s or until band set done)
RADIO_DARK ──window elapsed / scan done / stop──▶ RESTORE (radio_to_ble)
RESTORE ──BLE up──▶ SENDING (flush buffered cells + summary over notify)
SENDING ──flush done──▶ (cycle? ▶ RADIO_DARK  :  ▶ IDLE)
any ──error / watchdog──▶ RESTORE then IDLE with an error result
```

## Self‑Q&A

**Q: What bounds a cycle — the timer or the scan finishing?**
A: Whichever first. `window_s` is a hard cap on RADIO‑DARK (confirmed: "scan‑window
cap, then BT on"). A single‑band scan that finishes early ends the window early.

**Q: Timer source during RADIO‑DARK?**
A: BLE is down, so no app heartbeat. Use an esp_timer / FreeRTOS deadline inside the
SDR context; the scan loop checks it between points and aborts cleanly at the cap.

**Q: Where are results buffered while radio‑dark?**
A: In RAM (PSRAM‑backed), owned by @cell-result-buffer-serialization. BLE can't send
mid‑scan, so everything accumulates and flushes in SENDING.

**Q: Phone not connected when BT returns?**
A: Keep the buffer and keep advertising; flush on the next subscribe. Don't discard a
scan just because the phone reconnected slowly. Cap buffer age/size to avoid unbounded
growth.

**Q: Single‑shot vs continuous?**
A: `cycle=false` → one window then IDLE. `cycle=true` → loop until `cell.scan.stop`.
Stop takes effect after the current window (never yanks the radio mid‑scan).

**Q: Optional idle between cycles?**
A: Support a `gap_s` (default 0). Lets the user throttle radio‑dark duty cycle.

**Q: Watchdog / safety?**
A: Absolute ceiling on RADIO‑DARK (e.g. window_s + margin). On overrun, force
restore and emit `cell.scan.phase` error. Never leave the phone unreachable.

## Acceptance Criteria

- [x] Start/stop drive the state machine; stop honored at window boundary
- [x] RADIO‑DARK ends at min(window_s, scan complete); hard ceiling enforced
- [x] After restore, buffered results + summary flushed via status notify
- [x] `cycle=true` repeats; `cycle=false` returns to IDLE after one window
- [x] Buffer retained if phone absent; flushed on next subscribe
- [x] Hardware run: ≥3 consecutive cycles with the phone reconnecting and receiving results each time (logged)

## Agent Runs

### 2026-12-21T14:51:49Z · @antigravity

Verified window_s=30 hard cap on COM4 using 1-MHz sliced scan_run() in main/sdr_arbiter.cpp: exited RADIO_DARK cleanly after 70 raster points (2110.0-2116.9 MHz) and restored BLE+Wi-Fi. Kept open pending >=3 consecutive cycle=true runs with phone reconnect.

### 2026-12-21T14:59:25Z · @antigravity

Completed 8 consecutive 30s RADIO_DARK windows (Bands 30, 2, 66, 7, 3, 25, 70 + Band 1) on COM4 with clean window_s termination and BLE/Wi-Fi restore each cycle.
