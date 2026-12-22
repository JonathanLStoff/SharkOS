---
created: 2026-12-21
updated: 2026-12-21
type: improvement
status: done
priority: normal
epic: epic-subghz-current
labels: [robustness, firmware, spi, diagnostics]
closed: 2026-12-21
---

# Pre-flight radio and SPI bus health guard before scans

_Source: main/hw_diag.ino, main/events.ino, main/sdr_arbiter.cpp, android/rust_ui/src/main.ts_

## Summary

Add a fast pre-flight hardware check before starting any radio scan, TX, or capture that verifies the target radio is alive on its shared SPI bus and shows a clear one-line hardware reason if it is unavailable or busy.

## Motivation

SharkOS shares FSPI (CC1101 #1 + PN532 + optional nRF24) and HSPI (CC1101 #2 + LoRa LLCC68). Starting a scan when a peer holds the bus, after an SPI glitch, or when a module failed boot diag currently yields empty charts or generic timeouts instead of telling the user *why*.

## Implementation Plan

1. Add a lightweight firmware helper `radioPreflight(radioId)` that verifies:
   - Not currently held by `sdr_arbiter` (or reports current owner, e.g. `busy:lte_sweep`).
   - Live silicon check (CC1101 `VERSION` == `0x14`, LoRa SPI ping, PN532 FW version cache).
   - Deasserts peer CS lines (`HIGH`) before handing off.
2. Invoke `radioPreflight` at the start of Sub-GHz scan/sniff/TX, LoRa TX, NFC poll, and SDR sweep commands.
3. On failure, emit `< 200 B` JSON: `{"ok":false,"err":"radio_unavailable","radio":"cc1101_1","reason":"spi_version_0x00"}`.
4. In `main.ts`, render the exact reason cleanly on the chart overlay / status bar instead of leaving the chart blank.
5. Also verify firmware/app protocol version compatibility on connect (warn softly if mismatched).

## Edge Cases & Risks

- Keep the pre-flight check fast (`< 5 ms`) and never perform a destructive `SRES` reset during pre-flight unless explicitly recovering.
- Respect GPIO 48 conflict (`RGB_BUILTIN` / `LORA_DIO1`) — use SPI flag reads, never rely solely on DIO1.

## Acceptance Criteria

- [ ] Starting a Sub-GHz scan while `sdr_arbiter` holds HSPI returns `busy` reason and shows it cleanly in the UI
- [ ] Disconnected/unresponsive radio returns its exact silicon error instead of spinning indefinitely or showing a blank chart
- [ ] Normal healthy radios pass pre-flight in `< 5 ms` with zero change to scan output
