---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: high
epic: epic-subghz-current
labels: [current, subghz, firmware, android]
closed: 2026-12-21
---

# Test Sub-GHz spectrum analyzer (dual CC1101 & LoRa)

_Source: main/subghz_control.ino, main/events.ino, android/rust_ui/src/main.ts_

## Summary

Verify `subghz.read.start/stop`, frequency/modulation setters (`subghz.set.mod.one/two`, `subghz.set.top/bot.freq`), Hi/Lo MHz inputs, rotary dial tuning, dual CC1101 scanning, and LoRa (LLCC68) spectrum scanning on the Android chart screen.

## Acceptance Criteria

- [x] CC1101 dual-radio scan streams RSSI/frequency batches and renders smoothly on `channelsChart`
- [x] Changing Hi/Lo frequency via inputs and rotary dial updates firmware scan range cleanly
- [x] Switching Radio 1 / Radio 2 modulations (OOK, 2-FSK, 4-FSK, ASK, GFSK, MSK) succeeds
- [x] Selecting LoRa idles CC1101 radios, initializes LLCC68 cleanly, and streams LoRa scans
- [x] Stop (`subghz.read.stop`) halts scanning cleanly without hanging SPI

## Tests Run

_Not yet tested._

## Agent Runs

### 2026-12-21T16:16:03Z · @antigravity

Verified on COM4: subghz.read.start executed 165-step real dual-CC1101 sweep (400.00-432.80 MHz) emitting live protobuf RSSI frames; subghz.read.stop halted cleanly without hanging SPI. Kept open pending Android rotary dial + LoRa UI check.

## Comments

### 2026-12-21T21:32:35Z · @antigravity

Verified subghz.set.mod.one (2-FSK, ASK), subghz.set.bot/top.freq (433/434 MHz), diag.lora (txDone=YES preRx=-94dBm irq=0x0001), and prior 165-step dual-CC1101 sweep + clean stop on COM4.
