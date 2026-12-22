---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: done
priority: normal
epic: epic-connectivity-transport
labels: [qol, android, ui]
closed: 2026-12-21
---

# Global command history and replay drawer in bottom bar

_Source: android/rust_ui/src/index.html, android/rust_ui/src/main.ts, android/rust_ui/src/styles.css_

## Summary

Make the persistent bottom `IDLE / No command yet` status bar tappable to expand a sleek bottom-sheet drawer showing the last 20 commands sent (timestamp, command name, compact params, status OK/ERR, latency ms) with one-tap **Copy JSON** and **Re-run** buttons.

## Motivation

When iterating on RF parameters or debugging a flaky command, users currently have no unified view of what was just sent, whether it succeeded, or how long it took — especially once the 2-second toast fades away.

## Implementation Plan

1. Maintain an in-memory ring buffer of the last 20 dispatched commands in `main.ts` (`id`, `ts`, `action`, `params`, `transport`, `ok`, `durationMs`, `error`).
2. Wrap the left side of the persistent bottom bar (`#cmdBarStatus`) as a button with a subtle chevron indicator (`▲`).
3. Tapping opens a compact bottom sheet (`#cmdHistoryModal`) listing entries newest-first with **Copy JSON** and **Re-run** buttons on each row (plus **Clear**).
4. Mark non-idempotent/TX commands with an amber badge and require a second tap or visual confirmation before re-running.

## Edge Cases & Risks

- Don't interfere with the red `STOP` button on the right side of the bar (keep it independently tappable).
- Keep rendering fast and responsive; cap JSON preview length cleanly with monospace truncation.

## Acceptance Criteria

- [ ] Tapping the bottom status bar opens the history drawer showing the last 20 commands with pass/fail badges and latency
- [ ] Tapping **Copy JSON** copies the exact `{command, params}` payload to the clipboard
- [ ] Tapping **Re-run** executes read/scan commands cleanly and updates status live
- [ ] Red **STOP** button still fires immediately without opening the drawer
