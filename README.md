<div align="center">

<img src="docs/readme/hero.svg" width="100%" alt="SharkOS, a pocket radio lab: ESP32-S3 + Android" />

**[Tools](#one-app-for-every-radio) · [Hardware](#the-hardware) · [Wiring](#wiring) · [Get started](#get-started) · [How it works](#how-it-works) · [Logging](#send-packets-to-your-own-server)**

<img src="docs/readme/intro.webp" width="100%" alt="See, record and replay the signals around you. SharkOS turns an ESP32-S3 and a handful of radio boards into a lab you drive from your Android phone." />

</div>

**No root needed.** The app runs on a normal, unrooted Android phone.

**Laptop version in the works.** You'll host the page locally and use SharkOS from your laptop, so it won't be limited to the Android app.

## One app for every radio

These are real screenshots, taken from a phone connected to the board shown below.

<table>
<tr>
<td width="25%" align="center"><img src="docs/readme/app-subghz.webp" alt="Live 902 to 928 MHz sweep" /></td>
<td width="25%" align="center"><img src="docs/readme/app-sniffer.webp" alt="Packet sniffer and inspector" /></td>
<td width="25%" align="center"><img src="docs/readme/app-wifi.webp" alt="Wi-Fi scanner" /></td>
<td width="25%" align="center"><img src="docs/readme/app-nfc.webp" alt="NFC reader" /></td>
</tr>
<tr valign="top">
<td><b>Sub-GHz</b><br/>Live spectrum and waterfall across the 315, 433, 868 and 915 MHz bands.</td>
<td><b>Sniffer</b><br/>Record packets, read them as hex, bits or text, then replay them. Opens and saves <code>.sub</code> files.</td>
<td><b>Wi-Fi</b><br/>Scan networks and channels, capture frames, and see which clients use which router.</td>
<td><b>NFC</b><br/>Read, write and emulate tags with the PN532.</td>
</tr>
<tr>
<td align="center"><img src="docs/readme/app-lte.webp" alt="LTE cell tower scanner" /></td>
<td align="center"><img src="docs/readme/app-jammer.webp" alt="Jammer guard" /></td>
<td align="center"><img src="docs/readme/app-ir.webp" alt="Infrared remote" /></td>
<td align="center"><img src="docs/readme/app-gpio.webp" alt="Oscilloscope and GPIO tools" /></td>
</tr>
<tr valign="top">
<td><b>LTE SDR</b><br/>Find nearby cell towers using only the ESP32's own radio.</td>
<td><b>Jammer guard</b><br/>Watches the bands and alerts you when something is jamming them.</td>
<td><b>IR remote</b><br/>Send common TV codes, or learn and save your own remotes.</td>
<td><b>Bench tools</b><br/>Oscilloscope, wave generator, I²C scan and pin reads.</td>
</tr>
</table>

It also records and replays **Bluetooth** remotes, and works with **Home Assistant**.

## The hardware

<img src="docs/readme/hardware.jpg" width="100%" alt="A working SharkOS build: ESP32-S3 in a 3D-printed case with four antennas and a red PN532 NFC board" />

<sub>A working build. The ESP32-S3 is on the left, the red board in front is the PN532 NFC reader, and the other radios sit inside the printed case.</sub>

| Part | Used for | Needed? |
|---|---|---|
| ESP32-S3 **N16R8** (16 MB flash, 8 MB PSRAM) | Brain, Wi-Fi, Bluetooth, LTE scan | Yes |
| 2 × CC1101 | Sub-GHz receive and transmit | For Sub-GHz |
| LLCC68 module with TXEN / RXEN pins | LoRa | For LoRa |
| PN532, set to SPI mode | NFC | For NFC |
| IR LED and IR receiver | Remotes | For IR |
| nRF24L01+ | 2.4 GHz channel activity | Optional |

## Wiring

<img src="docs/readme/wiring.drawio.svg" width="100%" alt="Wiring diagram. The pin table below lists the same connections." />

> [!WARNING]
> Power the CC1101, LLCC68 and nRF24 from **3.3 V**; 5 V can destroy them. Join every ground, and fit the antennas before you transmit.

<details>
<summary><b>Pin table</b></summary>

| Module | Connections (module pin → GPIO) |
|---|---|
| CC1101 #1 | SCK → 12, MISO → 13, MOSI → 11, CS → 14, GDO0 → 1, GDO2 → 16 |
| PN532 | SCK → 12, MISO → 13, MOSI → 11, SS → 10, IRQ → 7, RST → 21 |
| CC1101 #2 | SCK → 5, MISO → 4, MOSI → 6, CS → 17, GDO0 → 2, GDO2 → 9 |
| LLCC68 | SCK → 5, MISO → 4, MOSI → 6, NSS → 45, RST → 46, BUSY → 8, DIO1 → 48, TXEN → 18, RXEN → 15 |
| nRF24 (optional) | SCK → 12, MISO → 13, MOSI → 11, CSN → 10, CE → 9 |
| Bench | IR LED → 38, IR receiver → 39, scope in → 3, wave out → 47, I²C SDA → 41, I²C SCL → 42 |

The pins are set in [`main/globals.h`](main/globals.h). Leave GPIO 19/20 (USB) and 33–37 (PSRAM) unconnected.

</details>

The diagrams are editable: open any `.drawio.svg` in [draw.io](https://app.diagrams.net).

## Get started

These steps work on Windows and macOS. On Windows, run them in **Git Bash**.

### Before you begin

- **Hardware:** a [wired board](#wiring), a USB **data** cable, and a phone with Android 7 or later. It does not need to be rooted.
- **Install yourself:** Git, Make, Python 3, [Arduino CLI](https://arduino.github.io/arduino-cli/latest/installation/), Java 17, and the [Android SDK](https://developer.android.com/studio) with its command-line tools.
- **Set two variables:** `ANDROID_HOME` to your SDK folder and `JAVA_HOME` to Java 17.

### 1. Get the code

`make install` adds Rust, the Tauri CLI, the Android NDK and the app's packages.

```bash
git clone --recursive https://github.com/JonathanLStoff/SharkOS.git
cd SharkOS
make install
```

### 2. Flash the board

Plug the ESP32-S3 in over USB. The first two commands are only needed once.

```bash
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
make deps
make flash
```

### 3. Test the board

This runs the hardware checks from your PC. A module you haven't fitted won't pass.

```bash
make hw-test
```

### 4. Install the app

Turn on USB debugging, connect the phone, and accept the prompt on its screen.

```bash
make apk-run
```

### 5. Pair

1. In Android's Bluetooth settings, pair with **SharkOS**. Use PIN `6942` if asked.
2. In the app, open **Device** and tap **Choose Device**.
3. Tap **Refresh**, pick SharkOS, then tap **Save & Connect**.

The light turns green and the self-test results appear on the Device tab.

<img src="docs/readme/boot-sequence.drawio.svg" width="100%" alt="Boot sequence: power on, self-test, pair, ready, with the LED colour for each step" />

### 6. Try a scan

Open **Tools**, choose **Sub-GHz**, pick a band and tap **Scan**. Press a remote for that band near the antenna and watch for a peak.

### If something goes wrong

| Problem | Fix |
|---|---|
| No serial port detected | Use a USB data cable, or name the port: `make flash PORT=COM4` |
| Upload doesn't start | Hold **BOOT**, tap **RST**, release **BOOT**, then run `make flash` again |
| A module fails its check | Recheck its wires, 3.3 V and ground. Set the PN532 switches to SPI |
| SharkOS isn't in the app's list | Pair it in Android's Bluetooth settings first, then tap **Refresh** |
| Solid red light | The last boot crashed. Unplug the board and plug it back in |

## How it works

<img src="docs/readme/architecture.drawio.svg" width="100%" alt="Architecture: the Android app talks to the ESP32-S3 over Bluetooth or hidden Wi-Fi, and the ESP32-S3 drives the radios" />

| Folder | What's inside |
|---|---|
| [`main/`](main) | ESP32-S3 firmware |
| [`android/rust_ui/`](android/rust_ui) | Android app: TypeScript, Rust and Kotlin |
| [`homeassistant/`](homeassistant) | Home Assistant integration and dashboard card |
| [`flipper_app/`](flipper_app) | Companion app for Flipper Zero |
| [`tools/`](tools) | Hardware tests and long-running scans |

Developers: start with [AGENTS.md](AGENTS.md). Planned work is in [`issues/`](issues).

## Send packets to your own server

Turn on either one in the app's settings. Neither connection uses TLS, so keep them on a network you trust.

<details>
<summary><b>PostgreSQL</b> (version 12 or later)</summary>

The app creates these tables the first time it connects:

| Table | Contents |
|---|---|
| `wifi_packets` | Frequency, channel, RSSI, SSID, raw payload |
| `subghz_packets` | Frequency, modulation, RSSI, raw hex data, radio module |
| `bluetooth_packets` | Frequency, channel, RSSI, device name, raw payload |

</details>

<details>
<summary><b>MQTT</b> (v3.1.1, QoS 0)</summary>

| Topic | JSON fields |
|---|---|
| `sharkos/wifi/packets` | `frequency_mhz`, `channel`, `rssi`, `ssid`, `extra`, `payload_b64` |
| `sharkos/subghz/packets` | `frequency_mhz`, `modulation`, `rssi`, `data_length`, `raw_data`, `module_id` |
| `sharkos/bluetooth/packets` | `frequency_mhz`, `channel`, `rssi`, `device_name`, `extra`, `payload_b64` |

```bash
mosquitto_sub -h <broker-ip> -t "sharkos/#" -v
```

</details>

## Tested on

- **Phone:** Motorola One 5G UW Ace, Android 12, no root
- **Board:** YD-ESP32-S3 N16R8, chip revision v0.2

## License

[AGPL-3.0](LICENSE), required by the [NoModem](https://github.com/jonathanmuller/NoModem) and `esp_sdr` code the firmware links. Third-party credits are in [NOTICE.md](NOTICE.md).

Only transmit on frequencies you are allowed to use, and only test devices you own or have permission to test.
