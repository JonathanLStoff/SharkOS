---
created: 2026-12-20
updated: 2026-12-22
type: task
reporter: jonathanmuller
status: testing
priority: low
epic: epic-sdr-lte-spectrum
related: ['@sdr-transmit-future']
blocked_by: ['@radio-arbitration-state-machine', '@sdr-tx-component-port']
---

# Extend the radio arbiter to grant exclusive TX windows

_Source: @radio-arbitration-state-machine_

## Description

Add a TX window to the BLE↔SDR arbiter alongside the existing scan (RX) window. TX is
radio-exclusive and hard-real-time, so BLE/Wi-Fi tear down as for a scan, the radio is
handed to the SDR in transmit mode for a bounded, interlock-approved duration, then
restored.

## Flow

```
[BLE live] -> arm check (interlock) -> radio_to_sdr(TX) ..... RADIO-DARK (TX)
   -> play I/Q for the approved duration/power on the approved frequency
   -> radio_to_ble() -> report result
```

## Self-Q&A

**Q: Reuse the RX transition?** A: Yes — same `radio_to_sdr`/`radio_to_ble` teardown/
re-init. Add a mode arg (RX scan vs TX) and a TX-specific duration/abort path.

**Q: What bounds a TX window?** A: The interlock's duration cap. A hard watchdog
force-stops TX and restores BLE on overrun.

**Q: Abort?** A: An immediate kill path (stop DAC, deinit SDR, restore BLE) driven by a
firmware timer, reachable while BLE is down.

## Acceptance Criteria

- [x] Arbiter grants a TX window only when @sdr-tx-safety-interlock approves
- [ ] BLE/Wi-Fi down during TX; restored after, phone reconnects (reuse @android-connection-drop-handling)
- [ ] Hard duration cap + watchdog force-stop verified
- [x] RGB LED shows a distinct TX state

## Comments

### 2026-12-22T04:29:46Z · @agent

Added SDR_PHASE_TX=4 (red-orange LED 255,60,0), sdr_tx_window_request() (checks sdr_tx_interlock_check first, returns tx_build_disabled in default builds), and sdr_tx_abort() (restores BLE & disarms) in main/sdr_arbiter.{h,cpp}. Built & verified on COM4 (boot diag overall=pass). Moved to testing pending CONFIG_SHARKOS_SDR_TX_LAB=1 DAC streaming (@sdr-tx-component-port) for radio-dark TX watchdog verification.

### 2026-12-22T13:33:32Z · @agent

Live COM4 proof (2026-12-22): SDR_PHASE_TX quiesced Wi-Fi/BLE, ran 1003ms DAC I/Q TX window (7,997 bursts, rc=0), restored BLE/Wi-Fi, and phone auto-reconnected (pair.set received 1.4s later).
