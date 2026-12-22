# SharkOS Third-Party & Combined-Work License Notice

> **License note (2026-12-22):** The entire SharkOS repository (`main/`, `android/rust_ui/`, `tools/`) is licensed under **GNU Affero General Public License v3.0 (AGPL-3.0)** — see [LICENSE](LICENSE). **This was not the project's choice/preference**; it is required by upstream copyleft obligations because the firmware links `external/NoModem` (**AGPL-3.0**) and `components/esp_sdr` (**GPL-3.0-or-later**).

## 1. Combined Firmware Notice

When built with the NoModem LTE/SDR components (`CONFIG_ENABLE_SDR` / `components/esp_sdr` / `external/NoModem`), the compiled **ESP32-S3 firmware binary** is a combined work incorporating AGPL-3.0 and GPL-3.0-or-later code. Under those licenses, distributed copies of the combined firmware binary must be accompanied by corresponding source code (including build instructions and submodules).

## 2. Vendored & Submodule Components

| Component | Path | License | Notes |
|---|---|---|---|
| **NoModem** (`lte_phy`, `sdr_os`, `board_xtal`, `apps/cell_scan/main/*.c`) | `external/NoModem/` (pristine submodule) | **AGPL-3.0** | Includes portions derived from srsRAN (AGPL-3.0). Keep SPDX headers and `external/NoModem/third_party/README.md` intact. |
| **esp_sdr** (single-bank adaptation) | `components/esp_sdr/` | **GPL-3.0-or-later** | Derived from `external/NoModem/components/esp_sdr`. Modified in `src/esp_sdr.c` to reserve Bank 2 only (`0x3FCD0000..0x3FCE0000`, 64 KiB) for SharkOS coexistence. |
| **SharkOS original firmware, app & tools** | `main/`, `android/rust_ui/`, `tools/` | **AGPL-3.0** (`LICENSE`) | Relicensed to AGPL-3.0 due to upstream NoModem/esp_sdr copyleft requirements (not by preference). |

## 3. Firmware ↔ Android Companion App Boundary

- The **Android companion app** (`android/rust_ui/`) communicates with the ESP32-S3 firmware solely over **BLE GATT JSON notifications** or **Wi-Fi SoftAP TCP port 5555** (not linked against `NoModem` or `esp_sdr`).
- `android/rust_ui/` is included under **AGPL-3.0** along with the rest of the repository for uniform licensing (required upstream for the combined firmware, not by preference).

## 4. Corresponding Source

- Repository includes `.gitmodules` and the `external/NoModem` submodule pointer.
- Before publishing firmware binaries or a web flasher, ensure the public repo includes all current commits in `main/`, `components/esp_sdr/`, and `external/NoModem/`.

## Offline Device Identity Databases

- **`macaddr-ouidb` (v0.3.2, Apache-2.0)**: Full offline IEEE Registration Authority MA-L, MA-M, MA-S, and IAB MAC-prefix lookup tables compiled into the Android companion app (`android/rust_ui/Cargo.toml`). No GPL Wireshark `manuf` or NPSL Nmap database files are bundled.
- **IEEE Registration Authority** (`standards-oui.ieee.org`): Underlying public factual OUI/MA-M/MA-S/IAB/CID assignment registries.
- **Bluetooth SIG Assigned Numbers** (`bitbucket.org/bluetooth-SIG/public`): Company Identifier and 16-bit Member Service UUID reference values used in `android/rust_ui/src/identity.ts`. Not a Bluetooth Specification; does not grant any license under Bluetooth SIG IP.
