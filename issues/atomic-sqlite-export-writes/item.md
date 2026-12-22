---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: normal
epic: epic-hardware-logging-current
labels: [robustness, android, sqlite, rust]
closed: 2026-12-21
---

# Atomic SQLite transactions and export error surfacing

_Source: android/rust_ui/src/recorder_store.rs, android/rust_ui/src/main.ts_

## Summary

Wrap batch SQLite inserts/clears and CSV/`.sub` file exports in atomic transactions and write-to-temp-then-rename operations inside `recorder_store.rs`, and surface any storage/permission error directly to the user in the UI.

## Motivation

An interrupted write (low battery, app kill during capture, or full storage) can leave a half-written CSV export or partially committed sniffer batch. Earlier SQLite debugging also showed how silent failures (like mismatched payload keys or startup cleanup) hide until the user taps **Load DB**.

## Implementation Plan

1. In `recorder_store.rs`, enable WAL mode (`PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL;`) on `sharkos-sniffer-persistent.db`.
2. Wrap `append_packets` in an explicit `BEGIN IMMEDIATE ... COMMIT` transaction with automatic rollback on error.
3. For `export_packets_csv` (and `.sub` / PCAP exports), write to `<path>.tmp`, `sync_all()`, then atomically `rename()` to `<path>`. Remove `.tmp` on failure.
4. Return structured errors with the failing path and OS reason (`disk full`, `permission denied`, `invalid path`).
5. Display export/DB errors in a dismissible inline banner on **Sniffer** / **Captures** rather than only a brief toast.

## Edge Cases & Risks

- Ensure SQLite connection handles concurrent `append_packets` and `page_packets` cleanly without `SQLITE_BUSY` errors (set `busy_timeout(3000)`).
- On Android scoped storage, verify `rename()` stays within the same directory/filesystem.

## Acceptance Criteria

- [ ] Exporting to an unwritable path surfaces a clear error banner in the UI with the failing path and reason
- [ ] Failed batch insert rolls back cleanly without partial rows in `sharkos-sniffer-persistent.db`
- [ ] Interrupted export never leaves a truncated target file (only atomic complete output)
- [ ] Sniffer Save DB / Load DB / Clear continue working across app restarts
