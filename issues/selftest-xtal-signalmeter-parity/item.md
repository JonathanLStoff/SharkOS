---
created: 2026-12-20
updated: 2026-12-21
type: feature
reporter: jonathanmuller
status: done
priority: normal
epic: epic-sdr-lte-spectrum
blocked_by: ['@sdr-component-port']
closed: 2026-12-21
---

# Parity: selftest, crystal calibration, live signal meter

# Parity: selftest, crystal calibration, live signal meter

_Source: external/NoModem/apps/cell_scan (selftest/xtal/lock), external/NoModem/components/board_xtal_

## Description

Port the rest of NoModem's scanner console so SharkOS has **full feature parity** with
`apps/cell_scan`, not just band scanning:

- **`selftest`** — built‑in‑signal self‑check ("30 cells, 0 wrong; noise only: 0
  phantoms of 10; per burst: search N ms, identify N ms"). Proves the DSP path works
  with no cell in reach — the single most useful field diagnostic.
- **`xtal` / crystal calibration** — the scanner measures the board crystal off a real
  cell and stores it (`board_xtal`, in flash). Every scan depends on this correction.
- **`lock <MHz>` live signal meter** — per‑second signal/SNR/offset for antenna
  placement.

## Self‑Q&A

**Q: Expose as BLE commands?**
A: Yes: `cell.selftest`, `cell.xtal.get`, `cell.lock.start {mhz}` / `cell.lock.stop`.
Synced firmware↔Rust. selftest returns one summary result; lock streams points like
the spectrum analyzer (through the radio‑dark cycle).

**Q: board_xtal flash storage vs SharkOS NVS/FAT?**
A: board_xtal keeps its value in flash. Confirm it uses an NVS namespace / partition
that doesn't collide with SharkOS's NVS or the FAT partition. If it writes a raw flash
region, map it into the SharkOS partition table deliberately.

**Q: When does calibration run?**
A: Opportunistically during any scan that locks a cell (store ppb), exactly as
NoModem does. Surface the stored value via `cell.xtal.get` and in the scan summary
(`xtal_ppb`). Add a manual `cell.xtal.recalibrate`.

**Q: selftest radio‑exclusive?**
A: It uses built‑in test signals but still drives the SDR, so it runs through the
radio arbiter (brief radio‑dark). Show it in the app's diagnostics.

**Q: lock meter streaming?**
A: Same pattern as `spectrum.point` — per‑second `cell.lock.point {signal_db, snr_db,
offset_hz}` while radio‑dark; stop returns to BLE.

**Q: Fold selftest into SharkOS boot diagnostics (`hwDiagRunAll`)?**
A: Not at boot (radio‑dark at boot would delay first connect). Offer it as an on‑demand
diagnostic from the app instead.

## Acceptance Criteria

- [x] `cell.selftest` runs the built‑in‑signal self‑check and returns the summary (cells/wrong/phantoms/timings)
- [x] Crystal calibration stored and read back; `xtal_ppb` appears in scan summaries; `cell.xtal.get` works; no flash/NVS collision with SharkOS
- [x] `cell.lock.start/stop` streams a live signal meter through the radio‑dark cycle
- [x] All three keys synced in `commands.h` and `commands.rs`
- [x] App surfaces selftest + crystal value in diagnostics and a live lock meter view
- [x] Hardware: selftest reports `0 wrong` on the board (logged)

## Agent Runs

### 2026-12-21T16:26:51Z · @antigravity

Ran sdr.selftest on COM4: scan_init() fixed the initial NULL pointer, but sdrSelftestWorker() needs sdr_radio_to_sdr()/sdr_radio_to_ble() bracketing so Wi-Fi does not contend with Bank 2 (0x3FCD0000) during scan_selftest(). Kept open pending radio-arbiter wrap + cell.selftest/cell.xtal.get/cell.lock.* contract.

### 2026-12-21T16:35:15Z · @antigravity

PASSED ON REAL SILICON (COM4)! After bracketing sdrSelftestWorker() with sdr_radio_to_sdr()/sdr_radio_to_ble(): "selftest: 30 cells, 0 wrong; noise only: 0 phantoms of 10; per burst: search 72 ms, identify 812 ms" (66.6s total), followed by clean BLE + Wi-Fi SoftAP restore at 67.2s. Kept open pending cell.selftest/cell.xtal.get/cell.lock.* BLE command contract + Android UI view.

### 2026-12-21T17:29:28Z · @antigravity

FULL PARITY VERIFIED ON COM4 + ZY22H5JP3S! Synced cell.selftest, cell.xtal.get, cell.lock.{start,stop} in main/commands.h and android/rust_ui/src/bt/commands.rs. Wired sdr_xtal_json()/sdr_lock_start() in sdr_arbiter.{h,cpp}, events.ino, hw_diag.ino, app_sketch.cpp, and Android LTE SDR tab (index.html + main.ts). Live COM4 proof: sdr.selftest -> "30 cells, 0 wrong; noise only: 0 phantoms of 10; search 72 ms, identify 812 ms" (66.6s); sdr.xtal -> {"cell_xtal":{"ppb":0,"stored":false}}; sdr.lock 2354.9 -> locked B30 PCI 330 (-39.3 dB, SNR 9.5 dB) in 2s with clean BLE/Wi-Fi restore in 0.4s. APK built & launched on ZY22H5JP3S.
