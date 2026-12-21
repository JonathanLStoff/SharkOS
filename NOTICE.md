# SharkOS Third-Party & Combined-Work License Notice

> Draft prepared for owner review under `agpl-license-compliance`. Final licensing decision belongs to the repository owner.

## 1. Combined Firmware Notice

When built with the NoModem LTE/SDR components (`CONFIG_ENABLE_SDR` / `components/esp_sdr` / `external/NoModem`), the compiled **ESP32-S3 firmware binary** is a combined work incorporating AGPL-3.0 and GPL-3.0-or-later code. Under those licenses, distributed copies of the combined firmware binary must be accompanied by corresponding source code (including build instructions and submodules).

## 2. Vendored & Submodule Components

| Component | Path | License | Notes |
|---|---|---|---|
| **NoModem** (`lte_phy`, `sdr_os`, `board_xtal`, `apps/cell_scan/main/*.c`) | `external/NoModem/` (pristine submodule) | **AGPL-3.0** | Includes portions derived from srsRAN (AGPL-3.0). Keep SPDX headers and `external/NoModem/third_party/README.md` intact. |
| **esp_sdr** (single-bank adaptation) | `components/esp_sdr/` | **GPL-3.0-or-later** | Derived from `external/NoModem/components/esp_sdr`. Modified in `src/esp_sdr.c` to reserve Bank 2 only (`0x3FCD0000..0x3FCE0000`, 64 KiB) for SharkOS coexistence. |
| **SharkOS original firmware & tools** | `main/`, `tools/` | Project license (`LICENSE`) | Separate original work; when linked with AGPL/GPL components above, the combined binary follows AGPL-3.0 terms. |

## 3. Firmware ↔ Android Companion App Boundary

- The **Android companion app** (`android/rust_ui/`) communicates with the ESP32-S3 firmware solely over **BLE GATT JSON notifications** or **Wi-Fi SoftAP TCP port 5555**.
- It is **not** statically or dynamically linked against `NoModem` or `esp_sdr`.
- Owner sign-off is required to confirm the chosen license for `android/rust_ui/` and any public binary/flasher distribution.

## 4. Corresponding Source

- Repository includes `.gitmodules` and the `external/NoModem` submodule pointer.
- Before publishing firmware binaries or a web flasher, ensure the public repo includes all current commits in `main/`, `components/esp_sdr/`, and `external/NoModem/`.
