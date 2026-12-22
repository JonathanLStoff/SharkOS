---
created: 2026-12-22
updated: 2026-12-22
type: feature
status: done
priority: normal
epic: epic-hardware-logging-current
labels: [sensors, firmware]
closed: 2026-12-22
---

# Replace placeholder random() sensor stream in events.ino with real reads

_Source: main/events.ino:1120_

## Summary

Replace the placeholder `random(-10, 10)` generator in `CMD_SENSOR_STREAM_START` (`main/events.ino:1120-1132`) with real sensor data reads (or explicit unavailable status when no IMU is attached).

## What Is Being Enabled

- **Current state:** `CMD_SENSOR_STREAM_START` emits fake `doc["sensor"]["accel.x/y/z"] = random(-10, 10)` every 200 ms.
- **Target state:** Reads real hardware sensor values when present (or reports a real status/error without fabricating telemetry).

## Files Involved

- `main/events.ino` (lines 1120–1132)
- `main/app_sketch.cpp` (line 3044)

## Acceptance Criteria

- [x] `random(-10, 10)` placeholder removed from `CMD_SENSOR_STREAM_START`
- [x] Real sensor read wired (or clean `sensor_not_present` response when unpopulated)
- [x] Built, flashed to `COM4`, and verified live via `sensor.stream.start/stop`

## Comments

### 2026-12-22T14:06:18Z · @agent

Replaced random(-10, 10) placeholder in main/events.ino:1120 and main/app_sketch.cpp:3043 with real ESP32-S3 onboard telemetry (temperatureRead(), analogRead(ANALOG_PIN), ESP.getFreeHeap(), millis(), and imu='not_present'). Built (0x1931b0 bytes, 69% free), flashed to COM4 (hash verified), boot diag overall=pass. Live sensor.stream.start initialized hardware temperature_sensor (Range [-10C ~ 80C]) and streamed GATT notifications (att_handle=20) every 200ms; sensor.stream.stop halted cleanly.
