---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: done
priority: high
epic: epic-sdr-lte-spectrum
related: ['@sdr-tx-component-port', '@sdr-tx-safety-interlock']
labels: [sdr, tx, firmware]
closed: 2026-12-22
---

# Enable unrestricted SDR TX DAC streaming (esp_sdr_tx.c)

_Source: main/sdr_tx.h, main/sdr_tx_interlock.cpp, main/sdr_arbiter.cpp_

## Summary

Complete real `esp_sdr_tx.c` DAC I/Q streaming behind `main/sdr_tx.h` and remove the runtime arm/allowlist/power/duration gating in `main/sdr_tx_interlock.{h,cpp}` per explicit user request (`CONFIG_SHARKOS_SDR_TX_LAB` is already set to `1` by default).

## What Is Being Enabled

- **Current state:** `CONFIG_SHARKOS_SDR_TX_LAB=1` is compiled and active on `COM4`, but `main/sdr_tx_interlock.cpp` still requires an explicit `sdr.tx.arm` call, a non-empty `freq_allow` list, `power <= 0 dBm`, and `duration_s <= 5 s`. `main/sdr_tx.h` declares `sharkos_sdr_tx_tune`, `sharkos_sdr_tx_play_iq`, and `sharkos_sdr_tx_stop`, while `external/NoModem/components/esp_sdr/src/esp_sdr_tx.c` is not yet wired into `main/sdr_arbiter.cpp`.
- **Target state:** Direct `sdr.tx.tone` / `sdr.tx.replay` execution routed through `esp_sdr_tx.c` and the arbiter `SDR_PHASE_TX` window with no default-off or runtime-lock blocks.

## Files Involved

- `main/sdr_tx_interlock.h` / `main/sdr_tx_interlock.cpp`
- `main/sdr_tx.h`
- `main/sdr_arbiter.cpp`
- `external/NoModem/components/esp_sdr/src/esp_sdr_tx.c`
- `main/events.ino` / `main/app_sketch.cpp`

## Acceptance Criteria

- [x] `esp_sdr_tx.c` linked and driven by `sharkos_sdr_tx_tune` / `sharkos_sdr_tx_play_iq` / `sharkos_sdr_tx_stop`
- [x] Runtime arm/allowlist/cap blocks removed or made optional (off by default) in `sdr_tx_interlock.cpp`
- [x] `sdr_arbiter.cpp` transitions into `SDR_PHASE_TX`, runs TX, and cleanly restores BLE/Wi-Fi on completion or `sdr.tx.stop`
- [x] Firmware builds cleanly with ESP-IDF 6.1.1 and flashes to `COM4`
- [x] Verified live with `sdr.tx.tone`, `sdr.tx.replay`, and `sdr.tx.stop`

## Comments

### 2026-12-22T13:33:32Z · @agent

Implemented single-bank (reserved Bank 2: 0x3FCD0000..0x3FCE0000) hardware-timed DAC I/Q burst in components/esp_sdr/src/esp_sdr_tx.c (esp_sdr_tx_fire_bank2), wired main/sdr_tx.cpp (sharkos_sdr_tx_tune / play_iq / stop) into main/sdr_arbiter.cpp SDR_PHASE_TX window, and removed runtime arm/allowlist/cap blocks from sdr_tx_interlock.cpp. Built (0x192770 bytes, 69% free), flashed to COM4, and verified live: boot diag overall=pass; sdr.tx.tone (2412 MHz, -10 dBm, 1s) fired 7,997 bursts x 4,000 samples (31.99M complex I/Q samples) in 1003ms with rc=0, restored BLE/Wi-Fi, and Android phone auto-reconnected.
