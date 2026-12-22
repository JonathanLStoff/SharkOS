# SharkOS

<img width="160" height="160" alt="SharkOS icon" src="android/rust_ui/icons/icon.png" />

SharkOS is an Android companion app + ESP32 firmware that provides a compact, mobile‑first toolbox for scanning, logging and interacting with radio and sensor hardware. The Android application (Tauri + web UI + Rust backend) pairs with an ESP32-based device (firmware in `main/`) over Bluetooth to perform scans, stream sensors, and control device features.

This repository contains:
- `android/rust_ui/` — Android app (frontend + Rust JNI/helpers)
- `main/` — ESP32 firmware (Arduino `.ino` files)

---

## Features

Core functionality
- BLE device picker, bonding and connection flow
- BLE scanning and device listing
- Wi‑Fi network scanning and a Wi‑Fi packet sniffer (promiscuous mode)
- nRF (2.4 GHz) channel analysis and visualization
- IR receive & save remote signals
- NFC read (PN532)
- HID / BadUSB demo and HID script execution
- SD card file browser (list, rename, delete)
- Mini apps and utilities (oscilloscope stubs, games, tools)
- Persistent saved device and runtime permission handling on Android

Notes
- Several features are under active development — see project TODOs.

---

## Getting started

Prerequisites
- Node.js + npm
- Rust toolchain (stable)
- Android SDK/NDK and Java 17
- A physical Android device (ADB) for APK install
- ESP32 (ESP32‑S3 recommended) for firmware testing

Build & install Android APK

```bash
# from repository root
cd android/rust_ui
npm install          # first time only
npm run build
cd ../..
make apk-run         # builds and installs debug APK on connected device
```

Flash ESP32 firmware

- Open the `main/` firmware in the Arduino IDE / PlatformIO and upload to your ESP32 board.
- The firmware exposes BLE characteristics the Android app uses for commands and telemetry.

---

## Development

Frontend (hot reload)

```bash
cd android/rust_ui
npm run dev
```

Run/build the mobile app

```bash
# debug APK -> install via adb
make apk-run
```

Rust checks and builds live inside `android/rust_ui` (Tauri backend + JNI helpers).

---
## Tested on:
### Android devices:
- Motorola One 5G UW ace Android 12 (stock, no root)

### ESP32 hardware:
    Chip type:          ESP32-S3 (QFN56) (revision v0.2)
    Features:           Wi-Fi, BT 5 (LE), Dual Core + LP Core, 240MHz, Embedded PSRAM 8MB (AP_3v3)
    Crystal frequency:  40MHz
    USB mode:           USB-Serial/JTAG
    MAC:                1c:db:d4:ad:dd:64
## External logging: PostgreSQL & MQTT

SharkOS can log every captured packet to a PostgreSQL database and/or publish it to an MQTT broker in real-time. Both are configured in the **Settings** menu inside the app.

### PostgreSQL

The app connects to any PostgreSQL 12+ server over plain TCP (no TLS). It creates three tables automatically on first connection:

| Table | Contents |
|-------|----------|
| `wifi_packets` | Wi-Fi scan results — frequency, channel, RSSI, SSID, raw payload |
| `subghz_packets` | Sub-GHz / LoRa captures — frequency, modulation, RSSI, raw hex data, radio module |
| `bluetooth_packets` | BLE advertisement results — frequency, channel, RSSI, device name, raw payload |

**Required fields:** Host/IP, Port (default `5432`), Database name, Username, Password.

### MQTT

The app publishes JSON payloads to an MQTT v3.1.1 broker (QoS 0, no TLS). Username and password are optional.

#### MQTT Topics

| Topic | Trigger | Payload fields |
|-------|---------|---------------|
| `sharkos/wifi/packets` | Wi-Fi scan / channel scan result | `frequency_mhz`, `channel`, `rssi`, `ssid`, `extra`, `payload_b64` |
| `sharkos/subghz/packets` | Sub-GHz spectrum scan or packet sniffer capture | `frequency_mhz`, `modulation`, `rssi`, `data_length`, `raw_data`, `module_id` |
| `sharkos/bluetooth/packets` | BLE advertisement scan result | `frequency_mhz`, `channel`, `rssi`, `device_name`, `extra`, `payload_b64` |

Example MQTT subscription to monitor all SharkOS traffic:
```
mosquitto_sub -h 192.168.1.100 -t "sharkos/#" -v
```

---

## Commands & protocol

SharkOS documents BLE control commands (start/stop scanners, sensor streams, status reports) in `src/bt/commands.rs`. The Android UI sends these to the ESP32; see the firmware sources in `main/` for how the device responds.

---

## Contributing

Contributions welcome — open issues or PRs.

---

## License

See `LICENSE` in this repository. Short version: use and modify SharkOS freely as long as your use complies with applicable law.

---

If you want a deeper developer guide (firmware flashing commands, protocol schema, or CI instructions), tell me which section to expand and I'll add it.


# Planned future sections (not yet written):
- "i2c scanner"
- "dth11"
- "gps"
- "signal generator"
- "button tester"
- "pomdoro timer"
- "oscilloscope"
    - "Analog Read",
    - "Wave Creator"
- "sd flasher tool"
- "pass generator"
- Bad usb scripts:
    - "DEMO",
    - "KEYBOARD",
    - "HID SCRIPT",
    - "Open Notepad",
    - "Open CMD",
    - "Show IP",
    - "Shutdown",
    - "RickRoll",
    - "Create Admin",
    - "Disable Defender",
    - "Open YouTube",
    - "Lock PC",
    - "Fake Update",
    - "Endless Notepad",
    - "Fake BSOD",
    - "Flip Screen",
    - "Matrix Effect",
    - "I'm Watching U",
    - "Open Google",
    - "Open telegram",
    - "Play Alarm Sound",
    - "Endless CMD",
    - "Type Gibberish",
    - "Spam CAPSLOCK",
    - "Open Calc",
    - "Auto 'Hacked!'",
    - "Turn Off Monitor",
    - "Open RegEdit",
    - "Kill Explorer",
    - "Flash Screen",
    - "Rename Desktop",
    - "Toggle WiFi",
    - "Auto Screenshot",
    - "Spam Emojis",
    - "Open Ctrl Panel",
    - "Troll Wallpaper",
    - "Open MS Paint",
    - "Tab Switcher"
- RFID/NFC tools
    - "Read tag", 
    - "Write Data", 
    - "Saved Tags", 
    - "Emulate Tag", 
    - "P2P comunication"
- "Wi‑Fi deauth"
- "CC1101 Disruption"
- "LoRa Disruption"
- BLE tools
    - "ble scanner",
    - "BLE MOUSE", 
    - "BLE KEYBOARD", 
    - "BLE SCRIPT"
    - "Scanner", 
    - "Packet Sniffer",
    - "Spoof Device",
    - "GATT Explorer"
- "UNIVERSAL REMOTE", 
- "LEARN NEW REMOTE", 
- "SAVED SIGNALS"
- "IR BLASTER",
- "IR Disruption"
- Settings
    - "show usage"
    - "format sd", 
    - "restart", 
    - "batt info", 
    - "sd info", 
    - "about",
    - "check sys devices"
- Packet Analyzers
    - "Wi‑Fi Channel Analysis",
    - "nRF (2.4 GHz) Channel Analysis"


MQTT config:
- host == 192.168.1.112
- port == 1883
- username == sharkos
- password == no

---

## License

- **Entire SharkOS repository** (ESP32-S3 firmware, Android companion app, and tools): **GNU Affero General Public License v3.0 (AGPL-3.0)** — see [LICENSE](LICENSE). This license was adopted **due to upstream copyleft obligations**, not by preference, because the firmware links `external/NoModem` (**AGPL-3.0**, includes srsRAN code) and `components/esp_sdr` (**GPL-3.0-or-later**).
- **Third-party & submodule credits:** see [NOTICE.md](NOTICE.md) (`external/NoModem` is AGPL-3.0; `components/esp_sdr` is GPL-3.0-or-later; `macaddr-ouidb` is Apache-2.0).
- Corresponding source is published in this repository (including the `external/NoModem` submodule).