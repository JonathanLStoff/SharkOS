---
created: 2026-12-20
updated: 2026-12-20
type: epic
owner: jonathanmuller
status: open
priority: high
---

# SDR LTE Cell Scanner & Wi-Fi/BT Spectrum Analyzer (NoModem merge)

# Epic: SDR LTE Cell Scanner & Wi‑Fi/BT Spectrum Analyzer (NoModem merge)

_Source: external/NoModem (submodule), main/, android/rust_ui/_

Merge the receive‑only software‑defined‑radio (SDR) capability from the vendored
**NoModem** project (`external/NoModem`, ESP‑IDF 6.1.1) into the single merged
SharkOS firmware (ESP‑IDF 6.1.1 + arduino‑esp32 4.0.0 + NimBLE), and expose it to
the Android companion app with **full feature parity** against both the previous
standalone SharkOS *and* NoModem's `apps/cell_scan`.

## Goal

Turn the ESP32‑S3's Wi‑Fi radio into an SDR on demand so SharkOS can:

1. **Scan LTE cells (receive‑only):** survey nearby towers and report band, PCI,
   signal (dB), SNR, PLMN/operator, TAC, cell id, duplex, PRB width — the exact
   JSON the NoModem scanner emits.
2. **Sweep spectrum:** a Wi‑Fi/BT power‑vs‑frequency analyzer mirroring the
   existing Sub‑GHz analyzer, to show the radio's real range/sensitivity.
3. **Cycle automatically:** because the Wi‑Fi radio *becomes* the SDR, BLE cannot
   run during a scan. The firmware time‑multiplexes: **BT off → SDR scan (capped at
   a configurable N seconds) → SDR down → BT on → flush buffered results to the
   phone → repeat.** The Android app chooses the scan scope (single band / selected
   bands / full sweep) at the start of each scan.

This epic covers the receive path (cell scan + spectrum sweep). The NoModem
connect/SoftSIM/uplink path is not part of it. Transmit is tracked separately under
@sdr-transmit-future and its sub-tree, which operate behind a build flag that is off
by default.

## Key architectural facts (discovered, drive every child ticket)

- **Radio is exclusive.** esp_sdr takes over the S3 Wi‑Fi radio and (per NoModem)
  owns CPU core 1 while active. NimBLE/Wi‑Fi and the SDR cannot be live at once, so
  the BLE link to the phone *will* drop on every scan cycle. This is by design, not
  a bug to fix.
- **Memory is the hard constraint.** NoModem does LTE PHY in 512 KB internal RAM.
  The merged SharkOS firmware already carries arduino‑esp32 + NimBLE + many drivers.
  IRAM/DRAM budget and PSRAM placement are the main integration risk.
- **License:** NoModem is AGPL‑3.0, esp_sdr GPL‑3.0; SharkOS is MIT‑style
  permissive. Distributing the combined work forces (A)GPL. See @agpl-license-compliance.

## Phases

1. **Firmware foundation:** component port + build (@sdr-component-port), radio
   arbiter (@radio-arbitration-state-machine).
2. **Firmware feature:** command contract (@cell-scan-command-contract), cycle
   scheduler (@scan-cycle-scheduler), result buffer (@cell-result-buffer-serialization).
3. **App:** LTE scan UI (@android-lte-scan-ui), connection‑drop handling
   (@android-connection-drop-handling).
4. **Parity + original goal:** spectrum analyzer (@wifi-bt-spectrum-analyzer),
   selftest/xtal/signal‑meter parity (@selftest-xtal-signalmeter-parity).
5. **Compliance + future:** @agpl-license-compliance, @sdr-transmit-future.

## Issues

- [ ] @sdr-component-port — Port NoModem SDR + LTE‑PHY components into the merged build
- [ ] @radio-arbitration-state-machine — BLE↔SDR mutual‑exclusion arbiter
- [ ] @cell-scan-command-contract — `cell.scan.*` real command contract (firmware + Rust)
- [ ] @scan-cycle-scheduler — Capped scan → BT on → send → repeat scheduler
- [ ] @cell-result-buffer-serialization — Buffer + chunked BLE serialization of scan results
- [ ] @android-lte-scan-ui — Android LTE Cell Scanner section (scope picker each scan)
- [ ] @android-connection-drop-handling — Tolerate BLE drop per cycle, auto‑reconnect, ingest flush
- [ ] @wifi-bt-spectrum-analyzer — Wi‑Fi/BT power‑vs‑frequency analyzer (SubGHz parity)
- [ ] @selftest-xtal-signalmeter-parity — Port selftest, crystal calibration, live signal meter
- [ ] @agpl-license-compliance — Reconcile AGPL/GPL obligations with SharkOS license
- [ ] @merge-sdr-branch-to-main — Final: merge the branch to main (do last)
- [ ] @sdr-transmit-future — SDR transmit (overview)

### TX sub‑tree

- [ ] @sdr-tx-safety-interlock — Build flag + runtime arm + band/power guard
- [ ] @sdr-tx-component-port — Port esp_sdr TX path (I/Q out of the DAC)
- [ ] @sdr-tx-radio-arbiter — Exclusive TX radio window
- [ ] @iq-capture-replay — Record RX I/Q, replay on TX ("send what we receive")
- [ ] @sdr-tx-command-contract — `sdr.tx.*` keys (firmware + Rust)
- [ ] @android-tx-ui — TX control UI

## Comments
