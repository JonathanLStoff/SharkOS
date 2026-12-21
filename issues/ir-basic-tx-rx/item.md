---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: open
priority: low
epic: epic-hardware-logging-current
labels: [current, ir, firmware, android]
---

# Test basic IR receive and SendIr hooks

_Source: main/events.ino, main/subghz_control.ino_

## Summary

Verify currently wired IR commands: `ir.recv.start/stop` and legacy `Command.SendIr` (`irSend`), documenting any gap between current stubs/hooks and the full planned IR remote suite.

## Acceptance Criteria

- [x] `ir.recv.start` / `ir.recv.stop` respond cleanly over control transport
- [ ] `Command.SendIr` dispatches `irSend(payload)` without crashing and emits IR output on hardware
- [ ] Any missing capture/decoding behavior is confirmed covered under `@planned-ir-remote-suite`

## Tests Run

_Not yet tested._

## Agent Runs

### 2026-12-21T15:36:34Z · @antigravity

Verified on COM4: ir.recv.start/stop started and stopped cleanly; diag.ir sent real NEC TX on GPIO38 (no optical loopback on GPIO39). Android UI wired (irLearnStartBtn/irLearnStopBtn/ir.send). Kept open pending physical IR loopback/remote capture.

## Comments

### 2026-12-21T21:40:05Z · @antigravity

Verified ir.recv.{start,stop} and ir.send (NEC addr=4 cmd=66) dispatch cleanly on COM4. Kept open pending physical IR remote/optical loopback frame capture.
