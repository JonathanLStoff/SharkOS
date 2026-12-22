---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: open
priority: high
epic: epic-subghz-current
related: ['@subghz-disruptor']
labels: [subghz, lora, firmware]
---

# Enable full disrupt.ino implementation and remove stubs/disabled labels

_Source: main/disrupt.ino, main/disrupt-stubs.cpp, main/app_sketch.cpp_

## Summary

Replace the weak no-op stubs in `main/disrupt-stubs.cpp` by integrating `main/disrupt.ino` into `main/app_sketch.cpp`, removing the `ERROR: jamming_disabled` return in `loraDisrupt()`, and updating legacy `"disabled"` menu labels in `main/hardware-utils.ino`.

## What Is Being Enabled

- **Current state:** `main/CMakeLists.txt` compiles `disrupt-stubs.cpp`, while `main/disrupt.ino` is excluded from `app_sketch.cpp`. Calling `subghz.disruptor.start` or `subghz.smart.disruptor.start` runs the weak stub (`[stub] cc1101Disrupt() — disrupt.ino not present, skipping`). `disrupt.ino:580` also returns `ERROR: jamming_disabled`, and `hardware-utils.ino:978` displays `"CC1101 Jam (disabled)"` / `"LoRa Jam (disabled)"`.
- **Target state:** `disrupt.ino` compiled and active in `app_sketch.cpp`, overriding all weak stubs; menu labels updated; clean radio idle on stop.

## Files Involved

- `main/disrupt.ino`
- `main/disrupt-stubs.cpp`
- `main/app_sketch.cpp`
- `main/hardware-utils.ino` (line 978)

## Acceptance Criteria

- [ ] `main/disrupt.ino` integrated into `main/app_sketch.cpp` without ODR/duplicate-symbol errors
- [ ] Strong `cc1101Disrupt`, `cc1101SmartDisrupt`, and `loraDisrupt` symbols override weak stubs at link time
- [ ] `ERROR: jamming_disabled` guard removed from `loraDisrupt()`
- [ ] Legacy menu labels in `hardware-utils.ino:978` no longer say `(disabled)`
- [ ] Built, flashed to `COM4`, and verified live (`subghz.disruptor.start/stop`, `subghz.smart.disruptor.start/stop`, and `CC1101_SIDLE` stop)
