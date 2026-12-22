---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: high
epic: epic-connectivity-transport
labels: [robustness, firmware, android, protocol]
closed: 2026-12-21
---

# Strict command schema validation (firmware + app)

_Source: main/commands.h, main/events.ino, android/rust_ui/src/bt/commands.rs, android/rust_ui/src/main.ts_

## Summary

Add explicit parameter type, range, and required-key validation for all JSON commands on both the ESP32-S3 firmware (`main/events.ino`) and the Android companion app (`main.ts` / `commands.rs`) before touching any radio driver or NVS partition.

## Motivation

Currently, malformed or out-of-range parameters (e.g., negative/NaN frequencies, missing `data`/`modulation` keys, invalid TX power levels, or huge payloads) either silently fall back to defaults, fail with cryptic errors, or risk wedging a shared SPI radio. Earlier testing already caught mismatches like `subghz.packet.send` expecting `frequency_mhz`/`modulation`/`data` instead of `frequency`/`hex`.

## Implementation Plan

1. Define a single compact schema table in `main/commands.h` (or companion `main/cmd_schema.h`) listing each command's required keys, optional keys, types, and min/max bounds (frequency bands, RSSI bounds, TX power dBm limits, channel 1-14/1-165, max payload byte length).
2. Add a lightweight `validateCmdParams(cmd, params, errBuf, errLen)` helper called at the top of the command dispatcher in `main/events.ino`. On failure return a concise single-packet JSON error (`{"ok":false,"err":"invalid_param","field":"...","reason":"..."}`, `< 200 B`).
3. Mirror the same validation rules in TypeScript (`android/rust_ui/src/cmd_schema.ts`) or Rust (`commands.rs`) so invalid user input is caught immediately in the UI before sending over BLE/Wi-Fi.
4. Surface field-level inline errors in `#toast` and the active form (e.g. highlight the offending input).
5. Ensure unknown command keys return a structured error listing the rejected key rather than a silent no-op.

## Edge Cases & Risks

- Keep firmware flash/RAM overhead tiny (static `constexpr` table, no dynamic heap allocations per validation).
- Keep error JSON notifications strictly `< 480 B` for single 512-MTU BLE frames.
- Don't break existing direct serial CLI callers (`diag.run`, `sdr.*`, `tx.power.*`, `tools/omporch.py`).

## Acceptance Criteria

- [ ] Sending an out-of-range frequency or invalid TX power returns structured `invalid_param` JSON from ESP32 without triggering a radio write or crash
- [ ] Sending `subghz.packet.send` with missing required fields returns the exact missing field name
- [ ] Android UI blocks invalid custom frequency / parameter inputs with a clear field message before invoking BLE
- [ ] Valid commands pass through with zero added perceptible latency (`< 5 ms`)
