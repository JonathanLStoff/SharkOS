# SharkOS Orchestrator & Serial API Reference (`omporch`)

> **For ALL agents:** Keep this document updated whenever you add or change a firmware serial command (`main/hw_diag.ino`), command key (`main/commands.h` / `android/rust_ui/src/bt/commands.rs`), or orchestrator workflow (`tools/omporch.py`).

## 1. Purpose

`make omporch` (adapted from `../rekkit`'s overnight loop) runs a **3-agent isolated-session loop** (same AI backend, separate fresh sessions) against a SharkOS ESP32-S3 over serial for up to **24 hours**:

1. **Planner session** — reads the raw natural-language `TASK`, `docs/omporch_api.md`, `handoff.md`, and `next_strategy.md` → produces `plan.json` (no hardcoded parser).
2. **Executor session** — runs `plan.json` commands against the ESP32-S3 over serial, captures real output, and analyzes evidence into `exec_report.md` and `hits.jsonl`.
3. **Refiner session** — critiques what happened, marks `continue | done | blocked`, updates `handoff.md`, and writes `next_strategy.md` for the next fresh Planner session.

## 2. CLI Usage

```bash
# Autonomous 24h loop using your agent CLI (same AI, 3 fresh sessions per iteration)
OMPORCH_AI_CMD="omp -p" make omporch TASK="find this hex: 0x00000374362a on any possible frequency" PORT=COM4 HOURS=24

# Any natural-language goal works (no parser restrictions)
make omporch TASK="watch for unusual 915 MHz bursts and identify what is transmitting" PORT=COM4 AI_CMD="claude -p"

# Print current handoff summary without opening serial
make omporch-status TASK="find this hex: 0x00000374362a on any possible frequency"
```

If `OMPORCH_AI_CMD` / `AI_CMD` is not set, `omporch` writes the exact isolated prompt files to `target/omporch/<task_id>/prompts/iterNNN_{planner,executor,refiner}.md` so any external agent session can pick up each role cleanly.

| Flag | Default | Description |
|---|---|---|
| `--task` | _(required)_ | Raw natural-language goal passed directly to Planner, Executor, and Refiner |
| `--ai-cmd` | `$OMPORCH_AI_CMD` | CLI command invoked per fresh session (reads prompt on stdin, prints response) |
| `--role-timeout-s` | `300` | Max seconds per individual AI session |
| `--task-id` | `find-<last12>` | Folder name under `target/omporch/` |
| `--port` | auto-detect | Serial port (`COM4`, `/dev/cu.usbmodem*`) |
| `--max-hours` | `24.0` | Hard wall-clock deadline before stopping cleanly |
| `--dwell-s` | `4.0` | Listen time per Sub-GHz window per pass |
| `--once` | `false` | Execute a single sweep across all bands and exit |
| `--reset` | `false` | Discard saved `state.json` for this task |
| `--status` | `false` | Print `handoff.md` and exit |

## 3. Handoff Artifacts (`target/omporch/<task_id>/`)

| File | Format | Purpose |
|---|---|---|
| `state.json` | JSON | Machine-readable state (`status`, `iteration`, `bands_swept`, `exact_hits`, `partial_hits`, `deadline_epoch`, `last_probe`, `last_error`) |
| `handoff.md` | Markdown | Agent handoff brief updated every iteration, including exact resume command |
| `journal.log` | Text | Append-only UTC timestamped log of every probe, hit, and error |
| `hits.jsonl` | JSONL | Exact and partial hex matches (`ts`, `band`, `kind`, `line`) |

### Handoff Protocol for Agents
1. Read `target/omporch/<task_id>/handoff.md` and `state.json` before acting.
2. Check `status`:
   - `found` → stop; inspect `hits.jsonl`.
   - `running` / `paused_once` / `interrupted` → resume with the exact command in `handoff.md`.
   - `error` / `no_port` → fix `last_error` first, then resume.
   - `deadline_reached` → summarize findings for the user before starting another window.

## 4. ESP32-S3 Serial CLI API (`115200` baud, newline-terminated)

Commands accept either bare CLI names or JSON envelopes `{"command":"<key>","params":{...}}`.

### Diagnostics
| Command | Output / Effect |
|---|---|
| `diag.run` | Full hardware suite + `HWDIAG_JSON:{...}` |
| `diag.get` | Re-print cached boot diagnostic JSON |
| `diag.cc1101` | Bidirectional CC1101 RF loopback (`1→2` & `2→1`) |
| `diag.ble` | Real `blescanner_scan()` passive 2s BLE discovery |
| `diag.wifi` | Real `WiFi.scanNetworks()` 2.4 GHz AP scan (preserves SoftAP) |
| `diag.lora` | LLCC68 LoRa TX_DONE IRQ + ambient RX RSSI |
| `diag.nfc` | PN532 firmware version + ISO14443A poll + CC1101 bus check |
| `diag.ir` | IR NEC TX check on GPIO 38 |
| `diag.nrf24` | Optional nRF24 presence probe |
| `diag.adc` | Live ADC sample summary (`avg`, `min`, `max`) |

### Sub-GHz / Radio Sweep
| Command | Params | Effect |
|---|---|---|
| `subghz.read.start` | `bottom_frequency_mhz`, `top_frequency_mhz`, `modulation` (`ASK`/`FSK`), `rssi_threshold` | Continuous CC1101 sweep/receive |
| `subghz.read.stop` | — | Stop active Sub-GHz sweep |
| `subghz.packet.send` | `frequency_mhz`, `modulation` (`ASK`/`OOK`/`2-FSK`/`LoRa`), `data` (hex string) | Transmit raw packet via CC1101 or LoRa LLCC68 |
| `subghz.test` | — | Run real CC1101 bidirectional loopback (RSSI, 2-FSK 9.6k/100k, ASK 9.6k, LoRa TX) |
| `ble.scan.start` / `ble.scan.stop` | — | Continuous BLE passive scanner (chunks `< 480 B`, tags `gov`) |
| `wifi.sniffer.start` / `wifi.sniffer.stop` | — | Live Wi-Fi AP scan (chunks `< 480 B`, tags `gov`) |
| `wifi.capture.start` / `wifi.capture.stop` | `channel` (optional 1–13) | Promiscuous 802.11 frame capture |

### SDR (NoModem LTE)
| Command | Effect |
|---|---|
| `sdr.scan <band>` | Enter `RADIO_DARK`, run NoModem LTE scan on `<band>` (30s cap), restore BLE/Wi-Fi |
| `sdr.uplink <band>` | Sweep raw I/Q RMS power across reachable LTE uplink band |
| `sdr.spectrum [lo] [hi] [step]` | Sweep any tunable SDR range (default `2400 2484 4` MHz Wi-Fi/BT) in relative dBFS |
| `sdr.lock <mhz>` | Lock onto single downlink frequency (15s window) |
| `sdr.status` | Print `{"cell_scan_status":{phase,cells,last_epoch_ms,cycle,window_s,xtal_ppb}}` |
| `sdr.stop` | Request early exit from active SDR scan |
| `sdr.selftest` | Run NoModem synthetic DSP selftest (30 cells) |
| `sdr.xtal` | Return stored crystal offset (`cell_xtal`) |

### TX Power (NVS-backed)
| Command | Params | Effect |
|---|---|---|
| `tx.power.get` | — | Return all 6 radio power settings |
| `tx.power.set` | `radio` (`cc1101_1`/`cc1101_2`/`lora`/`wifi`/`ble`/`nrf24`), `value` | Persist & apply TX power |

### Hardware, GPIO, IR, NFC & HID
| Command | Params | Effect |
|---|---|---|
| `oscilloscope.start` / `stop` | `pin` (1–10 excl. 8/9), `rate_ms` (20–2000), `trigger` (0–4095) | Configurable ADC1 live stream |
| `i2c.scan.once` / `start` / `stop` | — | 7-bit I2C scan on safe pins `41/42` (avoids `GPIO 8/9` conflict) |
| `wave.start` / `wave.stop` | `freq_hz` (50–40000) | 50% duty PWM square wave on `GPIO 47` |
| `gpio.read` | — | Snapshot of `adc_gpio3`, `ir_rx_gpio39`, `gdo0_r1`, `gdo0_r2` |
| `gpio.monitor.start` / `stop` | — | Stream IR / GDO0 / ADC transitions |
| `ir.recv.start` / `stop` / `ir.send` | `proto`, `addr`, `cmd` | IR receive & NEC/Samsung TX |
| `nfc.write` / `nfc.p2p` | `text` | NTAG2xx page 4 write & PN532 active P2P (`InJumpForDEP 0x56`) |
| `dht.read` | `pin` (safe: 40/41/42/21) | 40-bit bit-banged DHT11 temp/humidity read |
| `gps.read` | `rx` (41), `tx` (42), `baud` (9600) | UART1 NMEA GPS telemetry read |
| `wifi.spoofer.start` / `stop` | — | SoftAP beacon spoofer |
| `hid.script` | `script` | Execute DuckyScript-style macro |

## 5. Sub-GHz Sweep Windows Used by `omporch`

1. `300.0–348.0 MHz` (ASK / FSK alternating per iteration)
2. `387.0–433.92 MHz`
3. `433.0–464.0 MHz`
4. `779.0–868.5 MHz`
5. `868.0–928.0 MHz`
6. Followed by `diag.ble` (2.4 GHz), `diag.wifi` (2.4 GHz), and `diag.lora`.

## 6. Maintenance Checklist
- Keep `main/commands.h` and `android/rust_ui/src/bt/commands.rs` in sync.
- Update Section 4 above whenever a serial command or JSON field is added.
- Keep single BLE notifications strictly under **480 bytes**.
