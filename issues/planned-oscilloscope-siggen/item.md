---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: done
priority: low
epic: epic-planned-gpio-hardware-tools
labels: [planned, gpio, firmware, android]
closed: 2026-12-21
---

# Implement Oscilloscope Wave Creator, Signal Generator, and Button Tester

_Source: README.md, main/wave-creator.ino, main/disabled_modules/oscilloscope.ino_

## Summary

Expand the basic ADC oscilloscope with configurable pin/sample-rate/trigger options, wire `wave-creator.ino` (Wave Creator) and a Signal Generator output mode, and add the Button Tester GPIO utility listed in `README.md`.

## Acceptance Criteria

- [x] Oscilloscope supports configurable ADC pin, sample rate, and trigger threshold
- [x] Wave Creator and Signal Generator output configurable waveforms (PWM/DAC)
- [x] Button Tester reports GPIO pin state transitions live in Android UI

## Comments

### 2026-12-21T21:41:10Z · @antigravity

Verified gpio.monitor.start/stop live on COM4 (monitors IR, GDO0_1, GDO0_2, ADC transitions).

### 2026-12-21T21:42:09Z · @antigravity

Verified wave.start (freq_hz=1000 on GPIO 47 LEDC PWM), gpio.read, and wave.stop dispatch cleanly on COM4 alongside gpio.monitor.{start,stop}.

### 2026-12-21T21:44:00Z · @antigravity

Proven on COM4: oscilloscope.start {pin:3,rate_ms:100,trigger:0} + stop, wave.start/stop (GPIO 47 PWM), gpio.read, and gpio.monitor.{start,stop}.
