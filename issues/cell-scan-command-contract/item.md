---
created: 2026-12-20
updated: 2026-12-21
type: feature
reporter: jonathanmuller
status: done
priority: high
epic: epic-sdr-lte-spectrum
related: ['@planned-cellular-firmware-scan', '@android-sensors-cell-scan']
blocked_by: ['@radio-arbitration-state-machine']
closed: 2026-12-21
---

# Real cell.scan.* command contract (firmware + Rust)

# Real `cell.scan.*` command contract (firmware + Rust, in sync)

_Source: main/commands.h, main/events.ino:1982, android/rust_ui/src/bt/commands.rs_

## Description

Replace the current stub — `cell.scan.start` returns `{"cell_scan":{"mode":"android_native"}}`
and `cell.scan.stop` returns `cell.scan:stopped` in `main/events.ino` — with a real
command contract that drives the on‑device SDR scanner. Command keys MUST stay in sync
between `main/commands.h` and `android/rust_ui/src/bt/commands.rs` (AGENTS.md rule).

## Command surface

| Command | Params | Meaning |
|---|---|---|
| `cell.scan.start` | `scope` (`single`\|`selected`\|`all`), `bands` (int list, for single/selected), `window_s` (int, scan‑window cap), `cycle` (bool) | Begin a scan. Single‑shot when `cycle=false`; continuous cycle when `true`. |
| `cell.scan.stop` | — | Stop cycle after the current window; return to steady BLE. |
| `cell.scan.config` | `window_s`, default `bands`, default `scope` | Persist defaults (NVS). |
| `cell.scan.status` | — | Report current phase (idle / radio‑dark / sending), last scan epoch, buffered cell count. |

The app sends `scope` on every `start` (user chooses single / selected / full sweep
each scan — confirmed requirement). `window_s` is the max radio‑dark time per cycle.

## Result/event keys (firmware → phone, via status notify)

- `cell.scan.result` — one cell as the NoModem JSON object (see @cell-result-buffer-serialization).
- `cell.scan.summary` — `{cells, points, seconds, bands, xtal_ppb}` at window end.
- `cell.scan.phase` — `{phase:"radio_dark"|"sending"|"idle", since}`.

## Self‑Q&A

**Q: Reuse existing `cell.scan.start/stop` keys or new ones?**
A: Reuse — they already exist in both files and in the UI plumbing; only the handler
changes. Add `cell.scan.config` and `cell.scan.status` as new keys.

**Q: The old keys claimed Android‑native cell scan. Does that path stay?**
A: No. `android-sensors-cell-scan` (Android telephony API) is a different, OS‑level
reading. This firmware path is the real SDR survey. Note the distinction in the UI so
they aren't confused; retire the firmware "android_native" punt.

**Q: How are params carried?**
A: Same JSON command envelope the other `*.start` commands use (object payload parsed
in `bluetooth_receive_command`). Keep the whole command < the BLE write limit.

**Q: Validation?**
A: Firmware validates `scope`, `bands` (only tunable bands accepted), `window_s`
(clamp to a sane min/max). Reject with a clear error result, not a silent default.

**Q: What are the selectable bands?**
A: Proven: 1, 3, 7. Also tunable (untested, offer but mark): 2, 4, 23, 25, 30, 66, 70
ranges per NoModem README. UI shows proven vs experimental.

## Acceptance Criteria

- [x] `cell.scan.*` keys identical in `main/commands.h` and `android/rust_ui/src/bt/commands.rs`
- [x] `cell.scan.start` parses `scope`/`bands`/`window_s`/`cycle` and drives @scan-cycle-scheduler
- [x] Old `{"cell_scan":{"mode":"android_native"}}` punt removed from firmware
- [x] `cell.scan.status` returns real phase/buffer state
- [x] Invalid params rejected with an explicit error result
- [x] `planned-cellular-firmware-scan` architectural‑decision box resolved by this contract

## Agent Runs

### 2026-12-21T14:51:49Z · @antigravity

Synced cell.scan.start/stop/config/status between main/commands.h and android/rust_ui/src/bt/commands.rs, replaced old android_native stub in main/events.ino (and app_sketch.cpp) with real sdr_scan_start/stop/save_config/status_json handlers + validation, and verified JSON dequeue on COM4.

### 2026-12-21T15:17:38Z · @antigravity

Added cell.uplink.scan across main/commands.h, android/rust_ui/src/bt/commands.rs, main/events.ino, and main/app_sketch.cpp. Verified sdr.uplink 30/2/7 and repeatable sdr.scan 30 (PCI 330 @ 2354.9 MHz) on COM4.
