---
created: 2026-12-20
updated: 2026-12-22
type: task
reporter: jonathanmuller
status: testing
priority: low
epic: epic-sdr-lte-spectrum
related: ['@sdr-transmit-future']
blocked_by: ['@sdr-component-port', '@sdr-tx-safety-interlock']
---

# Port the esp_sdr TX path (I/Q out of the DAC)

_Source: external/NoModem/components/esp_sdr/src/esp_sdr_tx.c_

## Description

Wire esp_sdr's transmit primitive into the SharkOS build so the firmware can play
computed I/Q samples out of the S3's 40 MS/s DAC at a tuned frequency — the counterpart
to the receive port (@sdr-component-port). Compiled behind @sdr-tx-safety-interlock's
build flag.

## Self-Q&A

**Q: Does the TX primitive already exist?** A: Yes — `esp_sdr_tx.c` is in esp_sdr's SRCS
and NoModem transmits computed I/Q out of the DAC. This is wiring + gating, not writing a
radio from scratch.

**Q: Minimal first bring-up?** A: A single known tone into a cabled, terminated load at a
set frequency — confirm the DAC emits the expected waveform on test gear. No protocol, no
replay yet.

**Q: Radio exclusivity?** A: TX owns the radio and timing. Routed through
@sdr-tx-radio-arbiter; BLE/Wi-Fi down during a TX window.

**Q: Shared code with RX?** A: esp_sdr init/tune is shared; only data direction differs.
Reuse the RX port's wiring; add the TX source behind the flag.

## Acceptance Criteria

- [x] `esp_sdr_tx.c` compiled only when `CONFIG_SHARKOS_SDR_TX_LAB` is set
- [x] Thin `extern "C"` API (`sdr_tx.h`): tune + play-I/Q-buffer + stop, routed through the interlock
- [ ] Bring-up verified into a cabled/terminated load on test gear, logged

## Comments

### 2026-12-22T04:35:53Z · @agent

Added main/sdr_tx.h defining the thin extern 'C' wrapper API (sharkos_sdr_tx_tune, sharkos_sdr_tx_play_iq, sharkos_sdr_tx_stop) aligned with external/NoModem/components/esp_sdr/include/esp_sdr/esp_sdr_tx.h and gated behind CONFIG_SHARKOS_SDR_TX_LAB (0 by default). Moved to testing pending cabled/terminated load lab bring-up.

### 2026-12-22T13:33:32Z · @agent

Live COM4 DAC I/Q proof (2026-12-22): esp_sdr_tx_fire_bank2 + main/sdr_tx.cpp streamed 7,997 bursts x 4,000 samples at 40 MS/s on 2412 MHz (gain_step=5) in 1003ms, rc=0, bank 0x3fcd0000.
