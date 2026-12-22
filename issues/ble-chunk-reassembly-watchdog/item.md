---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: high
epic: epic-connectivity-transport
labels: [robustness, ble, android, protocol]
closed: 2026-12-21
---

# BLE CHK chunk reassembly watchdog and recovery

_Source: android/rust_ui/gen/android/app/src/main/java/com/sharkos/MainActivity.kt_

## Summary

Add a timeout watchdog, sequence-index validation, and explicit corruption recovery to `handleRadioNotification()`'s `CHK:i/n:slice` multi-packet reassembler in `MainActivity.kt`.

## Motivation

In `MainActivity.kt`, `chunkBuffer` appends incoming `CHK:i/n:` slices indefinitely until `idx + 1 >= expectedChunks`. If a single BLE notification drops, arrives out of order, or the ESP32 resets mid-transfer, `chunkBuffer` can stay dirty and splice the tail of an old response onto the start of the next response, producing invalid JSON that breaks UI parsing.

## Implementation Plan

1. Track `chunkStartMs`, `lastChunkMs`, `lastChunkIdx`, and `expectedChunks` alongside `chunkBuffer`.
2. Add a 2-second inactivity timeout: if a new chunk arrives with `now - lastChunkMs > 2000`, discard the stale buffer before processing.
3. Validate strict ordering (`idx == lastChunkIdx + 1` for continuation chunks, `idx == 0` resets immediately, reject `total == 0` or `total > 64` or `idx >= total`).
4. Enforce a hard max reassembled payload size (e.g. 64 KB) to prevent OOM from malformed headers.
5. On disconnect (`STATE_DISCONNECTED`), immediately clear `chunkBuffer`, `expectedChunks`, and `lastChunkIdx`.
6. Increment and expose a lightweight counter (`droppedChunkSeqs`) so the diagnostic bundle can report packet-loss events.

## Edge Cases & Risks

- Don't reject valid single-packet JSON or binary `0xAA 0x55` protobuf telemetry frames arriving between chunks? Check if ESP32 can interleave non-chunked frames during a chunked transfer; if yes, handle non-`CHK:` frames without wiping an active chunk sequence unless timed out.
- Synchronize buffer access (BLE callbacks can run on binder threads while `onDestroy` runs on main).

## Acceptance Criteria

- [ ] Dropping a middle chunk resets cleanly after 2s without corrupting the next complete JSON message
- [ ] Disconnecting mid-transfer clears `chunkBuffer` immediately
- [ ] Out-of-order chunk index (`idx != lastChunkIdx + 1`) logs a warning, increments `droppedChunkSeqs`, and resets cleanly
- [x] Multi-chunk `wifi.capture` and `sdr.scan` responses still reassemble cleanly with zero regressions
