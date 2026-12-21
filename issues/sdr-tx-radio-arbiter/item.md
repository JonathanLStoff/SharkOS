---
created: 2026-12-20
updated: 2026-12-20
type: task
reporter: jonathanmuller
status: open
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

- [ ] Arbiter grants a TX window only when @sdr-tx-safety-interlock approves
- [ ] BLE/Wi-Fi down during TX; restored after, phone reconnects (reuse @android-connection-drop-handling)
- [ ] Hard duration cap + watchdog force-stop verified
- [ ] RGB LED shows a distinct TX state
