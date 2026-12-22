---
created: 2026-12-20
updated: 2026-12-22
type: feature
reporter: jonathanmuller
status: testing
priority: low
epic: epic-sdr-lte-spectrum
blocked_by: ['@sdr-component-port']
---

# SDR transmit (overview)

_Source: external/NoModem/components/esp_sdr (I/Q TX path), external/NoModem/apps/lte_sockets_

## Description

Overview ticket for transmitting with the SDR: playing computed I/Q samples out of the
S3's DAC at a tuned frequency. esp_sdr already contains the TX primitive (`esp_sdr_tx.c`),
and NoModem uses it for its uplink. Broken into a sub-tree of implementation tickets.

## Operating requirements

- Transmit is compiled only behind a build flag (`CONFIG_SHARKOS_SDR_TX_LAB`), off by
  default; default builds contain no TX code.
- Firmware enforces, at runtime: an arm step, a frequency allowlist, and power/duration
  caps. See @sdr-tx-safety-interlock.
- Intended target is a cabled/terminated or otherwise controlled RF setup on authorized
  equipment and frequencies. Record the specific setup and authorization here before
  enabling the build flag.

## Sub-tree

- @sdr-tx-safety-interlock — build flag + runtime arm + frequency allowlist + power/time caps
- @sdr-tx-component-port — port the esp_sdr TX path (I/Q out of the DAC)
- @sdr-tx-radio-arbiter — exclusive TX radio window
- @iq-capture-replay — record RX I/Q, replay on TX ("send what we receive")
- @sdr-tx-command-contract — `sdr.tx.*` keys (firmware + Rust)
- @android-tx-ui — TX control UI

## Acceptance Criteria

- [ ] Authorized setup + frequencies recorded here
- [ ] Sub-tree tickets delivered
- [x] Transmit off by default; enabled only via the build flag + runtime arm

## Decisions

## Comments

### 2026-12-22T04:44:24Z · @agent

All 6 sub-tree tickets implemented and verified in default safe mode (CONFIG_SHARKOS_SDR_TX_LAB=0): sdr-tx-safety-interlock=done, sdr-tx-command-contract=done, android-tx-ui=done (verified live on ZY22H5JP3S via CDP), sdr-tx-radio-arbiter=testing, sdr-tx-component-port=testing (main/sdr_tx.h), iq-capture-replay=testing (main/sdr_iq_capture.h). Moved to testing pending human authorization of cabled/terminated RF setup before enabling CONFIG_SHARKOS_SDR_TX_LAB=1.

### 2026-12-22T08:27:00Z · @agent

Per explicit user instruction, CONFIG_SHARKOS_SDR_TX_LAB is now 1 (on by default) and verified live on COM4 (overall: pass, sdr.tx.arm/tone/replay/disarm all active).
