---
created: 2026-11-27
updated: 2026-12-21
type: feature
status: open
priority: high
epic: epic-hardware-logging-current
labels: [current, logging, wifi, firmware, android]
---

# Test PostgreSQL & MQTT real-time packet logging and ESP32 Wi-Fi/MQTT config

_Source: android/rust_ui/src/pg_logger.rs, android/rust_ui/src/mqtt_publisher.rs, main/mqtt_wifi.ino, main/events.ino_

## Summary

Verify Settings menu PostgreSQL and MQTT configuration, Test & Save buttons, auto-creation of `wifi_packets`/`subghz_packets`/`bluetooth_packets` tables, live publishing to `sharkos/*/packets`, pushing credentials via `wifi.mqtt.config` to ESP32 NVS, and remote command execution via MQTT topic `sharkos/cmd`.

## Acceptance Criteria

- [ ] PostgreSQL Test & Save connect over TCP and auto-create `wifi_packets`, `subghz_packets`, `bluetooth_packets`
- [ ] Captured Wi-Fi, Sub-GHz, and BLE packets insert into PostgreSQL in real time
- [ ] MQTT Test & Save connect and publish JSON payloads to `sharkos/{wifi,subghz,bluetooth}/packets`
- [ ] `wifi.mqtt.config` persists SSID/broker settings to ESP32 NVS and reconnects across reboot
- [ ] Commands published to `sharkos/cmd` execute on the ESP32 via `events_enqueue_command`

## Tests Run

_Not yet tested._

## Comments

### 2026-12-21T22:37:26Z · @antigravity

Live MQTT VERIFIED against 192.168.1.112:1883 (bunkeriot/bunkerm): saved MQTT_HOST/PORT/USER/PASS to ~/.config/env/secret, CONNACK 20020000 (rc=0), PUBLISH OK -> sharkos/wifi/packets (32B). Note: only pgadmin (5435) is running on 192.168.1.112, no Postgres server container found.
