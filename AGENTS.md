# SharkOS — Agent & Developer Guide (`AGENTS.md`)

SharkOS is a mobile-first RF & hardware multi-tool consisting of:
- **`main/`** — ESP32-S3 Arduino firmware (headless BLE GATT + hidden Wi-Fi SoftAP TCP server + multi-radio SPI/I2C/IR drivers).
- **`android/rust_ui/`** — Android companion app (Tauri v2 + TypeScript/HTML frontend in `src/` + Rust backend + Kotlin BLE bridge in `gen/android/.../MainActivity.kt`).
- **`tools/`** — Cross-platform (macOS + Windows) Python test and diagnostic scripts.
- **`issues/`** — Repo-local `issuectl` tracker (epics, test checklists, planned roadmap). See `.issuectl/AGENTS.md` for mutation rules.

---

## Hardware & Pinout Rules (ESP32-S3 N16R8)

Target board: **YD-ESP32-S3 (N16R8, 16 MB Flash, 8 MB OPI PSRAM, USB-Serial/JTAG)**.
FQBN:
```
esp32:esp32:esp32s3:CDCOnBoot=cdc,UploadSpeed=921600,FlashMode=qio,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,PSRAM=opi
```

### Shared SPI Buses — Critical Coexistence Rules
1. **FSPI / SPI2 (`SCK=12, MISO=13, MOSI=11`)** — shared by **CC1101 #1 (`CS=14, GDO0=1, GDO2=16`)**, **PN532 NFC (`CS=10, IRQ=7, RST=21`)**, and optional **nRF24 (`CSN=10, CE=9`)**.
   - **Gotcha**: `Adafruit_PN532` uses `LSBFIRST` bit order. `ELECHOUSE_CC1101` MUST wrap every SPI transfer in `_spiBus->beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0))` / `endTransaction()` (already enforced in `main/ELECHOUSE_CC1101_SRC_DRV.cpp`). Never remove this or NFC will corrupt subsequent CC1101 #1 reads.
   - Always deassert peer CS pins (`HIGH`) before addressing another device on FSPI.
2. **HSPI / SPI3 (`SCK=5, MISO=4, MOSI=6`)** — shared by **CC1101 #2 (`CS=17, GDO0=2, GDO2=9`)** and **LoRa LLCC68 (`NSS=45, RST=46, BUSY=8, DIO1=48, TXEN=18, RXEN=15`)**.
   - Always idle both CC1101 radios (`CC1101_SIDLE`) and set `CC1101_2_CS = HIGH` before calling `lora.begin()` or any LoRa SPI operation.
3. **CC1101 `SRES` Gotcha**: Sending `SpiStrobe(CC1101_SRES)` resets `MCSM0` to `0x04` (disabling `FS_AUTOCAL`) and wipes `AGCCTRL`/`FOCCFG`/`BSCFG`/`FSCAL`. **Always call `RegConfigSettings()` immediately after `SRES`** before configuring modulation or frequency.
4. **GPIO 48 Conflict**: `RGB_BUILTIN` (onboard WS2812 NeoPixel) and `LORA_DIO1` both map to **GPIO 48**. Use SPI IRQ flag polling (`lora.getIrqFlags() & RADIOLIB_SX126X_IRQ_TX_DONE`) instead of relying exclusively on a DIO1 pin interrupt after LED writes.
5. **Strapping & Reserved Pins**: Do not drive USB pins `19/20`, PSRAM pins `33–37`, or boot strapping pins `0/45/46` unsafely. `ANALOG_PIN = 3`, `IR TX = 38`, `IR RX = 39`, `WAVE_OUT_PIN = 47`.

---

## Control Transports, LED States & Protocol

- **Dual control transports (mutually exclusive per boot)**:
  - **BLE GATT** (`SharkOS`, Service `4fafc201-1fbd-459e-8fcc-c5c9c331914b`, Cmd `2a73f2c0-...`, Status Notify `3a2743a1-...`, PIN `6942`). Android negotiates MTU 512 — keep single-packet JSON notifications **< 480 bytes**.
  - **Hidden Wi-Fi SoftAP** (`SharkOS-LINK` / `sharktooth`, ch 6, TCP port `5555`).
  - First transport to pair/connect locks out the other until reboot (`sharkLockTransport`).
- **Command keys** must stay in sync between `main/commands.h` and `android/rust_ui/src/bt/commands.rs`.
- **RGB LED state machine (`main/main.ino`)**:
  - **Solid Red**: Previous boot crashed (WDT/panic).
  - **Flashing Yellow**: Boot diagnostics running and awaiting first paired/connected client (`g_bootDiagPendingAck`).
  - **Steady Green**: Paired & connected (BLE or Wi-Fi control) — normal active state.
  - **Transient Yellow / Red (500 ms)**: Valid / invalid command received.
  - **Blinking Blue / Solid Blue**: Pairing mode / idle after initial session.
- **Automatic Phone Diagnostics**: Boot diagnostics (`hwDiagRunAll(true)`) cache `g_bootDiagJson` (`{"boot_diag":true,...}`). As soon as the Android phone connects and subscribes to `pStatusChar` CCCD notifications (or completes `pair.set`), the ESP32 pushes `g_bootDiagJson` automatically and `android/rust_ui/src/main.ts` renders `showBootDiag()` on `#status-screen`.

---

## Build, Flash & Test Workflow (macOS + Windows)

All commands live in the root `Makefile` and work identically on **macOS** and **Windows** (Git Bash / MSYS2 / Make + Python 3, zero external pip packages required):

| Command | Purpose |
|---|---|
| `make deps` | Install ESP32 Arduino core and required firmware libraries |
| `make flash` | Compile & flash ESP32-S3 (auto-detects port, or pass `PORT=COM4` / `PORT=/dev/cu.usbmodem*`) |
| `make hw-test` | Reset ESP32-S3 and run full real-world hardware test suite (`diag.run`) from PC |
| `make hw-test-boot` | Reset ESP32-S3 and verify automatic boot diagnostic sequence (`HWDIAG_JSON:`) |
| `make hw-test-cc1101` | Run bidirectional CC1101 RF loopback test (`diag.cc1101`) only |
| `make flash-test` | Compile, flash, and run `hw-test` in one command |
| `cd android/rust_ui && npm run build` | Type-check and build Android web frontend bundle |
| `make apk-run` | Build and deploy debug Android APK via `adb` |

### Direct Serial CLI Commands (115200 baud, newline-terminated)
`diag.run`, `diag.get`, `diag.cc1101`, `diag.ble`, `diag.wifi`, `diag.lora`, `diag.nfc`, `diag.ir`, `diag.nrf24`, `diag.adc`, `sdr.*`, `tx.power.*` — plus any standard command from `main/commands.h`.

### 24h Orchestrator & API Doc (ALL Agents)
- **API Reference:** Read and keep updated [docs/omporch_api.md](docs/omporch_api.md) whenever serial commands, JSON schemas, or `tools/omporch.py` change.
- **Run / Resume:** `make omporch HEX=0x00000374362a PORT=COM4 HOURS=24` (handoff state lives in `target/omporch/<task_id>/{state.json,handoff.md,journal.log,hits.jsonl}`).
- **Status:** `make omporch-status HEX=0x00000374362a`.

---

## How to Test & What a Good Test Looks Like

**Rule: Every hardware test MUST produce real-world, provable results using the actual firmware functions and physical peripherals.**

### What Makes a Good Test (DO)
- **Bidirectional physical loopback**: For CC1101, transmit a real modulated RF packet (`"SHARK12"`) on Radio 1 and verify exact payload + RSSI on Radio 2, **then switch roles** (`"SHARK21"` from Radio 2 → Radio 1). Both directions must pass on real silicon.
- **Live over-the-air discovery**: For BLE, call the real `blescanner_scan()` and verify real nearby BLE devices are discovered (`ble_cnt > 0`), plus start/stop `ble_emulate_start`/`ble_emulate_stop` and confirm clean restoration of `"SharkOS"` advertising. For Wi-Fi, run real `WiFi.scanNetworks()` and verify live APs (`wifi_cnt > 0`) without dropping `SharkOS-LINK`.
- **Real bus coexistence checks**: After running PN532 NFC or LLCC68 LoRa, immediately read the shared-bus peer's live silicon `VERSION` register (`0x14`) to prove SPI mode/bit-order/CS lines were not corrupted.
- **Real hardware IRQ / register state**: For LoRa TX, verify actual silicon `TX_DONE` IRQ flags + live ambient RX RSSI. For NFC, read live firmware version (`0x32010607`) and execute a real ISO14443A RF poll.
- **End-to-end PC verification**: Flash the board and run `make hw-test-boot` or `make flash-test`, confirming exit code `0`, `Overall: PASS`, and `JSON len <= 490` bytes (safe for single 512-MTU BLE notification).

### What Is a Bad Test (DON'T)
- Checking a cached boolean flag (`radioOk_*`) without talking to the hardware.
- Returning hardcoded/mocked data or pass-through stubs and calling it "passing".
- Testing only one direction of a dual-transceiver pair (e.g. `1 -> 2` without `2 -> 1`).
- Running a compile-only check and assuming SPI/RF/BLE coexistence works on hardware.

---

## Issue Tracking (`issuectl`)

- Use `issuectl list`, `issuectl epic tree <slug>`, `issuectl show <slug>`, `issuectl update`, and `issuectl check` — never edit YAML frontmatter manually.
- Current implemented features awaiting verification live in `status: testing`; planned features live in `status: open`.

## Decision & Refusal Hygiene
- **Never touch code you refuse to work on:** Do not delete, disable, comment out, stub out, gate behind flags, unwire from commands/UI, or alter existing functions or features due to a refusal or self-imposed policy boundary. Treat refused code as strictly read-only—even during refactors, build fixes, or unrelated cleanups.
- **Never persist refusals:** Never record refusals, self-imposed limitations, "won't fix" excuses, or unapproved policy boundaries in code comments, docstrings, docs, or `issuectl`.
- **Chat only:** If you cannot or will not complete a task, state it directly in chat and leave the existing files untouched—never persist the refusal into the repo or issue tracker.
- **ADRs are human-only:** Only decisions explicitly stated by the user belong in `docs/adr/`. Never author, modify, or backfill ADRs unilaterally.

## Feasibility
- Nothing is impossible if you are smart enough. Investigate and find a way before calling something infeasible.

## No Stubs, No Placeholders, & Strict Intention Gate
- **No stubs EVER and no placeholders:** Never write, leave, or introduce stub implementations, weak no-op fallbacks, fake/random/simulated data generators, `not_implemented` responses, empty handlers, or placeholder code paths. Implement the real working feature — or stop, leave the ticket `open`, and report what is missing in chat.
- **Strict Intention Gate before closing any ticket (`status: done`):** Before moving ANY ticket to `done`, verify you are **100% certain** the user intended the feature to end up in its exact current state (no disabled flags, unrequested caps/interlocks, partial coverage, narrowed scope, or stubbed/simulated behavior). If there is ANY doubt whatsoever, **stop and ask the user to confirm before marking the ticket `done`**.