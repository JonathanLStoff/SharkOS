---
created: 2026-12-20
updated: 2026-12-20
type: feature
reporter: jonathanmuller
status: open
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
- [ ] Transmit off by default; enabled only via the build flag + runtime arm

## Decisions
