---
created: 2026-12-20
updated: 2026-12-20
type: feature
reporter: jonathanmuller
status: open
priority: low
epic: epic-sdr-lte-spectrum
related: ['@sdr-transmit-future']
blocked_by: ['@sdr-tx-safety-interlock', '@sdr-tx-radio-arbiter']
---

# `sdr.tx.*` command contract (firmware + Rust)

_Source: main/commands.h, android/rust_ui/src/bt/commands.rs, @cell-scan-command-contract_

## Description

The BLE command surface that drives TX, mirroring the RX `cell.scan.*` / `spectrum.*`
contracts. Every command routes through @sdr-tx-safety-interlock. Keys synced
firmware↔Rust (AGENTS.md rule).

## Command surface

| Command | Params | Meaning |
|---|---|---|
| `sdr.tx.arm` | `token`, `freq_allow` (list) | Arm TX for a session; sets the frequency allowlist. Logged. |
| `sdr.tx.disarm` | — | Disarm; clears allowlist. |
| `sdr.tx.replay` | `capture_id`, `freq`, `power`, `duration_s` | Replay a stored I/Q capture (@iq-capture-replay). Rejected if not armed / freq not allowed / caps exceeded. |
| `sdr.tx.tone` | `freq`, `power`, `duration_s` | Emit a known test tone (bring-up). Same guards. |
| `sdr.tx.stop` | — | Abort any TX immediately. |
| `sdr.tx.status` | — | Armed? allowlist? last TX? |

## Self-Q&A

**Q: Why arm/disarm instead of a bare transmit command?** A: Arming is the auditable
step; it forces the allowlist to be set per session rather than defaulting open.

**Q: Firmware validation?** A: Reject unknown freq, over-power, over-duration, and any TX
while disarmed — with a clear error result, logged. The app cannot override.

**Q: Reuse RX plumbing?** A: Yes — same command envelope and notify path as
`cell.scan.*`; only the handlers and guards are new.

## Acceptance Criteria

- [ ] `sdr.tx.*` keys identical in `main/commands.h` and `commands.rs`
- [ ] Every handler routes through the interlock; rejections logged with reason
- [ ] `sdr.tx.stop` aborts immediately regardless of state
- [ ] Invalid params rejected with explicit errors
