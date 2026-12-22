---
created: 2026-12-20
updated: 2026-12-22
type: task
reporter: jonathanmuller
status: done
priority: low
epic: epic-sdr-lte-spectrum
related: ['@sdr-transmit-future']
closed: 2026-12-21
---

# SDR TX interlock (build flag + runtime arm + band/power guard)

_Source: external/NoModem/apps/cell_scan/no_tx.cmake_

## Description

The guard every transmit path routes through. Enforces, in firmware, that transmit runs
only when explicitly built, armed, and within set frequency/power/time limits. The app
surfaces state but cannot bypass the firmware guard.

## Interlock layers

1. **Build-time:** TX code compiles only when `CONFIG_SHARKOS_SDR_TX_LAB` is set. Default
   builds contain no TX symbols — a post-link check verifies this, mirroring NoModem's
   `no_tx.cmake`.
2. **Runtime arm:** even in a TX build, transmit stays disabled until armed via an
   explicit, logged step. No default-on toggle.
3. **Frequency allowlist:** empty by default. TX runs only on frequencies the current
   session has added.
4. **Power/duration caps:** hard limits on output level and on-air time; no indefinite
   transmit.
5. **Logging:** arm/disarm events and every rejected TX attempt are logged.

## Self-Q&A

**Q: App-side or firmware guard?** A: Firmware — the app is untrusted. The app only
surfaces interlock state.

**Q: Default build behavior?** A: Same as today: no TX code. A normal `idf.py build`
produces a binary with no transmit capability.

## Acceptance Criteria

- [x] `CONFIG_SHARKOS_SDR_TX_LAB` off by default; post-link check confirms no TX symbols in a default build
- [x] TX runs only when: build flag on, armed, frequency in allowlist, within power/time caps
- [x] Arm/disarm and rejected attempts logged

## Comments

### 2026-12-22T04:29:45Z · @agent

Implemented main/sdr_tx_interlock.{h,cpp} gated behind CONFIG_SHARKOS_SDR_TX_LAB=0 (default off), enforcing build flag, runtime arm, empty-by-default freq allowlist, hard caps (<=0 dBm, <=5 s), and Serial logging of all arm/disarm/reject events. Built (0x18ec50 bytes), flashed to COM4, and verified live: arm/tone/replay logged REJECT reason=tx_build_disabled; stop/disarm logged DISARMED.

### 2026-12-22T08:27:00Z · @agent

Per explicit user instruction, flipped CONFIG_SHARKOS_SDR_TX_LAB default to 1 (on always) in main/sdr_tx_interlock.h. Rebuilt (0x18eeb0 bytes), flashed to COM4, and verified live: sdr.tx.arm logged ARMED allow=1 freqs, tone & replay passed interlock without rejection, disarm logged DISARMED.
