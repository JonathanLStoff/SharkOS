---
created: 2026-12-20
updated: 2026-12-21
type: task
reporter: jonathanmuller
status: done
priority: high
epic: epic-sdr-lte-spectrum
closed: 2026-12-21
---

# Port NoModem SDR + LTE-PHY components into the merged firmware build

# Port NoModem SDR + LTE‑PHY components into the merged firmware build

_Source: external/NoModem/components, external/NoModem/apps/cell_scan, main/CMakeLists.txt_

## Description

Bring the receive‑only cell scanner's code into the SharkOS ESP‑IDF project so it
compiles and links alongside arduino‑esp32 + NimBLE. This is the foundation every
other firmware ticket in @epic-sdr-lte-spectrum builds on.

Components to vendor/wire in (from `external/NoModem/components` and the scanner's
`main/`):

- `esp_sdr` — drives the S3 radio as a software radio (GPL‑3.0).
- `sdr_os` — task + console glue around esp_sdr.
- `lte_phy` — shared LTE signal processing.
- `phy10` — 10 MHz LTE signal processing (the proven path).
- `board_xtal` — crystal correction stored in flash.
- Scanner sources: `apps/cell_scan/main/{scan.c,scan.h,pss.c,sss.c,sib1.c,synth.c,cell_search.h,app_main.c}` — `app_main.c` is NoModem's console entry and will be adapted, not linked as `app_main`.
- Vendored `third_party/` pieces the above pull in (srsRAN, esp‑dsp fragments).

## Self‑Q&A

**Q: Submodule reference or copy the sources in?**
A: Reference the submodule from CMake where possible (keeps SPDX/credits and makes
AGPL compliance cleaner), copying only where arduino‑esp32 coexistence forces edits.
Record every edited vendored file for @agpl-license-compliance.

**Q: Will esp_sdr's radio bring‑up collide with arduino‑esp32 / Wi‑Fi init?**
A: Almost certainly — both want the Wi‑Fi PHY. The port must NOT bring the SDR up at
boot. SDR init is deferred and owned entirely by @radio-arbitration-state-machine.
At boot the radio stays with Wi‑Fi/NimBLE as today.

**Q: `app_main` conflict?**
A: The merged firmware already has AUTOSTART_ARDUINO's `app_main`. Drop NoModem's
`app_main.c` entry; keep only its scan‑orchestration functions, exposed via a small
C header SharkOS calls.

**Q: C vs C++/Arduino linkage?**
A: NoModem is C. Wrap its headers in `extern "C"` where included from `.ino`/C++.

**Q: IRAM/DRAM budget — will it even fit?**
A: Unknown until it links; this is the top risk. Measure with `idf.py size` after
each component is added. phy10 + esp_sdr buffers want internal RAM; push large static
buffers to PSRAM (`EXT_RAM_BSS_ATTR`) where latency allows. If it does not fit with
BadUSB/other disabled libs, document the shortfall here and escalate.

**Q: Which partition / app size?**
A: Current merged app is ~1.67 MB in a 5 MB app partition (68% free), so flash space
is fine; the constraint is RAM, not flash.

**Q: Float/FFT deps (esp‑dsp)?**
A: Vendored under `third_party/`. Add as an IDF component; confirm S3 (xtensa) build
flags match ESP‑IDF 6.1.1.

## Acceptance Criteria

- [x] All listed components added to the IDF build; `idf.py build` links with no SDR code running at boot
- [x] `idf.py size` recorded here before/after; internal‑RAM headroom documented
- [x] A thin C API header (e.g. `sdr_scan.h`) exposes scan start/step/stop + result callback to SharkOS, with `extern "C"`
- [x] Boot still reaches the normal SharkOS state (NimBLE up, diagnostics pass) — SDR dormant
- [x] Every edited vendored (A)GPL file is listed for @agpl-license-compliance

## Notes

Risk: this may not fit in RAM alongside the full arduino‑esp32 + NimBLE stack. If so,
the fallback is a build‑time feature flag that drops optional SharkOS libraries when
SDR is enabled — capture that decision here rather than silently stubbing.

## Decisions

### 2026-12-20T17:50:13Z · @claude

Scope: the cell scanner requires only esp_sdr, sdr_os, lte_phy, board_xtal (+ third_party/esp-sdr, srsRAN includes, vendored esp-dsp FFT asm inside lte_phy). phy10 and lte_ue (the connect PHY) are not needed for scanning and are excluded, which roughly halves the port. Build notes to preserve: lte_phy needs force-include ../sdr_os/include/sdr_builtins.h, _GNU_SOURCE, and -O2 -ffast-math on pss/sss/synth; xtensa FFT assembly (dsps_fft4r_fc32_aes3_.S, dsps_fft2r_sc16_aes3.S). esp_sdr PRIV_REQUIRES esp_phy (the Wi-Fi PHY -- the runtime conflict the arbiter guards). sdr_os REQUIRES xtensa + esp_hal_usb. board_xtal PRIV_REQUIRES nvs_flash (watch for NVS namespace collision).

### 2026-12-20T21:37:09Z · @claude

external/NoModem is a submodule and stays pristine -- no edits to it. Needed source is pulled into SharkOS's own tree (main/ or a SharkOS component) and built via the top CMakeLists EXTRA_COMPONENT_DIRS; local build fixes live in SharkOS's own CMakeLists, not the submodule. A receive-only power-sweep (cmd_spectrum) drafted in the submodule's app_main.c was moved to @wifi-bt-spectrum-analyzer as the reference impl, and the submodule reverted to pristine.

### 2026-12-20T21:42:36Z · @claude

Resolved the vendored arduino-esp32 edit durably: tools/patch_managed_components.py (idempotent, cross-platform) re-adds wear_levelling to arduino-esp32 PRIV_REQUIRES after managed_components/ is regenerated. Wired as 'make patch-components'; run after idf.py reconfigure, before build. Reason: FFat.h (public arduino header) includes wear_levelling.h, so arduino-esp32's own compile needs it, and a component REQUIRES does not propagate inward. No more hand-editing the gitignored vendored file.

## Agent Runs

### 2026-12-20T17:54:08Z · @claude

Build wiring started. Added EXTRA_COMPONENT_DIRS=external/NoModem/components to top CMakeLists.txt (before project()). idf.py reconfigure (IDF S:/esp-idf, IDF_TOOLS_PATH S:/espressif) SUCCEEDED: 'Configuring done, Generating done, build files written'. All NoModem components discovered (esp_sdr, sdr_os, lte_phy, board_xtal, phy10, lte20, lte_netif, lte_ue). lte_phy's CMake (srsRAN includes + esp-dsp xtensa FFT asm + config-driven vars) parsed with no fatal error. Only warnings: lte20 private-include-dir advisories -- harmless, lte20 is never compiled (not in main's REQUIRES). NEXT: add esp_sdr sdr_os lte_phy board_xtal to main/CMakeLists.txt REQUIRES, create a thin extern-C sdr_scan.h bridge, then full idf.py build -- that compile is the real RAM-fit/compile-error gate (ticket's top risk).

### 2026-12-21T13:35:26Z · @antigravity

Wired esp_sdr, sdr_os, lte_phy, board_xtal + external/NoModem/apps/cell_scan/main/{scan,pss,sss,synth,sib1}.c into main/CMakeLists.txt without modifying external/NoModem. Added thin extern-C bridge main/sdr_scan.h. Updated sdkconfig.defaults (240 MHz CPU, core-0 affinity, PHY cert/debug/usb, LTE_PHY_ANY_CELL, -Os). Build and radio_guard.ld passed. idf.py size: total image 1,485,523 B (0x16ab50 / 0x500000, 72% app partition free); DIRAM 162,110 / 341,760 B (47.43% used, 179,650 B free); IRAM 16,384 / 16,384 B; Flash Code 1,111,928 B, Flash Data 236,153 B. Flashed COM4 and ran boot diag: cc1101_1to2=pass (-17 dBm), cc1101_2to1=pass (-23 dBm), ble_scan=pass (15), wifi_scan=pass (8), lora=pass (-96 dBm), nfc=pass (FW=0x32010607), ir=tx_ok, adc=47, CC1101#1/#2=0x14, JSON len=280 B (only pre-existing v4-BLE stub ble_emu=fail).

## Comments

### 2026-12-20T21:38:50Z · @claude

Follow-up (same no-edit-vendored principle): a prior session edited managed_components/espressif__arduino-esp32/CMakeLists.txt (added wear_levelling to priv_requires) for the FFat.h build. managed_components is now gitignored + regenerated from dependencies.lock, so that edit lives only on disk and would vanish on regeneration. Move the fix into SharkOS's own build (main/CMakeLists already REQUIRES fatfs wear_levelling -- confirm that alone suffices and drop the vendored edit) so a clean regenerate still builds.
