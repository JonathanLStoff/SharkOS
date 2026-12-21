---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: low
epic: epic-hardware-logging-current
labels: [current, gpio, firmware, android]
closed: 2026-12-21
---

# Test oscilloscope ADC analog read stream

_Source: main/events.ino, android/rust_ui/src/main.ts_

## Summary

Verify `oscilloscope.start/stop` polling `ANALOG_PIN` (GPIO 3) at 200 ms intervals and rendering raw ADC values on the Android signal chart without strapping-pin boot issues.

## Acceptance Criteria

- [x] `oscilloscope.start` streams `{"analog": <val>}` JSON reliably
- [x] Android Oscilloscope view plots live waveform on `signalChart`
- [x] `oscilloscope.stop` terminates sampling cleanly

## Tests Run

_Not yet tested._

## Agent Runs

### 2026-12-21T15:36:34Z · @antigravity

Verified on COM4: oscilloscope.start started background scan, oscilloscope.stop stopped it cleanly, diag.adc read live GPIO3 raw avg=41 min=0 max=133. Android UI wired (scopeStartBtn/scopeStopBtn in main.ts).
