---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: normal
epic: epic-connectivity-transport
labels: [healing, ble, android, protocol]
closed: 2026-12-21
---

# Command queue with idempotent retry across drops

_Source: android/rust_ui/gen/android/app/src/main/java/com/sharkos/MainActivity.kt, android/rust_ui/src/main.ts_

## Summary

Replace single-slot `pendingPayload` overwrite in `MainActivity.kt` with a small FIFO command queue that serializes concurrent BLE writes, retries idempotent read-only commands after brief drops/reboots, and never replays dangerous TX commands accidentally.

## Motivation

Currently, `MainActivity.kt` stores only one `@Volatile private var pendingPayload: String?`. If two buttons are tapped quickly or a UI auto-load (`tx.power.get`, `diag.get`) fires while another write is in flight, one command silently overwrites the other or returns `false` on timeout.

## Implementation Plan

1. Replace single `pendingPayload` / `writeLatch` with a bounded thread-safe queue (e.g. max 16 items), each carrying `{ id, payload, idempotent, retriesLeft, enqueuedAtMs }`.
2. Explicitly classify commands as `idempotent: true` (reads, status, `pair.set`, `diag.get`, `tx.power.get`, `gpio.read`) vs `idempotent: false` (TX, blast, `sys.restart`, `ble.emulate.start`, NVS writes).
3. Drain one GATT operation at a time on `onCharacteristicWrite` completion (strictly respecting Android's single-in-flight-GATT rule).
4. During brief disconnects (`< 10s`), keep queued idempotent commands and replay automatically right after `pair.set` succeeds; immediately expire non-idempotent commands with a clear toast (`TX cancelled — link dropped`).
5. Drop any queued item older than 15s so stale commands never fire unexpectedly minutes later.

## Edge Cases & Risks

- **Safety critical:** Never auto-retry RF transmit (`subghz.packet.send`, `lora.send`, `ble.blast`, `ir.send`, `disruptor.start`) or `sys.restart` after a reconnect!
- Avoid deadlocking `onCharacteristicWrite` if a queued command fails `writeCharacteristic() == false` (immediately advance to next item).

## Acceptance Criteria

- [ ] Rapidly triggering `tx.power.get` + `diag.get` + `sys.info` executes all 3 sequentially with zero lost writes or overwritten payloads
- [ ] Idempotent read commands queued during a brief reboot replay automatically after `pair.set`
- [ ] Non-idempotent TX/reboot commands are NEVER silently replayed after a disconnect (toast notifies cancellation)
- [ ] Queue bounds (max 16 items, 15s TTL) prevent memory growth or stale command execution
