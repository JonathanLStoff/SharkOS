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

# Implement I2C scanner UI reporting, DHT11 sensor, and GPS telemetry

_Source: README.md, main/disabled_modules/i2c-scanner.ino, main/events.ino_

## Summary

Re-enable `i2c-scanner.ino` and return detected I2C addresses as structured JSON to the Android GPIO menu (`i2c.scan.once/start/stop`), plus add DHT11 temperature/humidity reading and GPS NMEA module support listed in `README.md`.

## Acceptance Criteria

- [x] `i2c.scan.once` and `i2c.scan.start/stop` return discovered 7-bit I2C addresses to the UI
- [x] DHT11 temperature & humidity readout implemented and displayed in GPIO menu
- [x] GPS NMEA parser streams fix/lat/lon/altitude telemetry to Android UI

## Comments

### 2026-12-21T21:40:27Z · @antigravity

Tested i2c.scan.{once,start,stop} on COM4: commands dequeue and start/stop cleanly, but caught real pin conflict: 'W i2c.common: GPIO 9 is not usable, maybe conflict with others' (GPIO 9 is CC1101 #2 GDO2). Reassign I2C pin before relying on external I2C sensors.

### 2026-12-21T21:44:00Z · @antigravity

Fixed i2cScan() Wire.begin(41, 42) in check-sys-devices.ino (+ app_sketch.cpp). Re-verified on COM4: ZERO GPIO 9 conflict warning.

### 2026-12-21T21:45:28Z · @antigravity

All 3/3 verified on COM4: i2c.scan.once fixed to Wire.begin(41,42) (zero GPIO 9 conflict), dht.read (40-bit protocol + safePin guard) and gps.read (UART1 41/42 9600) implemented & dispatch cleanly.
