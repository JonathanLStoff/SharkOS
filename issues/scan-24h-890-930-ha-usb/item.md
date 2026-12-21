---
created: 2026-12-21
updated: 2026-12-21
type: feature
status: open
priority: normal
epic: epic-subghz-current
related: ['@ha-sharkos-integration']
labels: [subghz, home-assistant, serial]
---

# 24-hour continuous 890-930 MHz scan on all sensors with HA USB serial recording

## Description

## Summary

Run a resilient **24-hour continuous RF scan across 890-930 MHz** using all capable onboard sensors (CC1101 #1, CC1101 #2, and LoRa LLCC68) and stream structured data over USB serial to **Home Assistant**, which stores the entire recording without crashing, leaking heap, or dropping the serial link.

Note: ESP32-S3 internal SDR LO floor is ~1842 MHz, so 890-930 MHz coverage uses dual CC1101 + LoRa LLCC68 (plus optional external SDR if added later).

## Requirements

- Sweep 890-930 MHz continuously across CC1101 #1, CC1101 #2, and LoRa LLCC68 without SPI contention or bus lockup
- Also sweep **fundamental frequencies whose harmonics land inside 890–930 MHz** (excluding upper harmonics):
  - `300–310 MHz` (3rd sub-harmonic: `3× = 900–930 MHz`, e.g. `306 → 918 MHz`, CC1101)
  - `445–465 MHz` (2nd sub-harmonic: `2× = 890–930 MHz`, e.g. `459 → 918 MHz`, CC1101)
  - Note: `296.7–300 MHz` (bottom edge of 3rd sub-harmonic) and `222.5–232.5 MHz` (4th sub-harmonic) are below CC1101's 300 MHz floor (need external SDR)
- Emit compact, newline-delimited JSON records over USB serial (timestamp/uptime ms, sensor/radio, freq_mhz, mod, rssi_dbm, payload/crc if packet, free_heap)
- Zero heap leak, WDT reset, or USB-CDC hang over a full 24-hour run (86,400 s)
- Home Assistant USB serial collector reads, validates, and persists records continuously (SQLite/CSV/HA recorder) with auto-reconnect on disconnect/restart
- Start/stop control and health heartbeat via serial + Home Assistant

## Plug-and-Run Command (see `docs/24h_900mhz_scan.md`)

```bash
python3 -c 'import json,sys,time; sys.path.insert(0,"tools"); from run_hw_tests import SimpleSerial,detect_esp32_port; bands=[(300,310,"3rd_sub"),(445,465,"2nd_sub"),(890,930,"fund")]; end=time.time()+86400; out=open("scan_24h_900mhz.jsonl","a",buffering=1); p=detect_esp32_port(); print("Logging 24h from",p); s=SimpleSerial(p,115200); [((s.write_line(json.dumps({"cmd":"subghz.set.bot.freq","params":{"frequency":lo}})),time.sleep(0.2),s.write_line(json.dumps({"cmd":"subghz.set.top.freq","params":{"frequency":hi}})),time.sleep(0.2),s.write_line("subghz.read.start"),[out.write(json.dumps({"ts":time.time(),"band":tag,"lo":lo,"hi":hi,"line":l})+"\n") for _ in range(200) if (l:=s.read_line(0.3)) is not None],s.write_line("subghz.read.stop"),time.sleep(0.5))) for _ in iter(lambda: time.time()<end, False) for lo,hi,tag in bands]; s.close(); out.close()'
```

## Acceptance Criteria

- [ ] Firmware command starts/stops continuous 890-930 MHz multi-sensor sweep (CC1101 #1, CC1101 #2, LoRa)
- [ ] Serial output uses bounded newline-delimited JSON with uptime + sensor + freq + RSSI + free_heap heartbeat
- [ ] Home Assistant USB serial collector ingests and persists data durably (survives HA restart / brief USB glitches)
- [ ] Multi-hour soak test (then full 24h run) passes with zero WDT/panic resets, stable free heap, and complete stored dataset
- [ ] Start/stop/status verified over serial on hardware

## Decisions

### 2026-12-21T16:21:42Z · @antigravity

Added 918 MHz harmonics and sub-harmonics to the 24-hour scan scope: 3rd sub-harmonic 300-315 MHz (f/3=306 MHz, CC1101), 2nd sub-harmonic 445-465 MHz (f/2=459 MHz, CC1101), fundamental 890-930 MHz (CC1101+LoRa), 2nd harmonic 1842-1860 MHz (2f=1836 MHz, partial via ESP32-S3 SDR), and 3rd harmonic 2670-2780 MHz (3f=2754 MHz, ESP32-S3 SDR). 4th sub-harmonic (229.5 MHz) noted as below CC1101 floor (needs external SDR).

### 2026-12-21T16:24:49Z · @antigravity

Added plug-and-run 24-hour command to docs/24h_900mhz_scan.md (macOS/Windows/Linux, zero extra pip packages, auto-detects port via tools/run_hw_tests.py). Cycles 300-310 MHz (3rd sub-harmonic), 445-465 MHz (2nd sub-harmonic), and 890-930 MHz (fundamental), logging timestamped JSONL to scan_24h_900mhz.jsonl. Run command: python3 -c "import json,sys,time; sys.path.insert(0,\"tools\"); from run_hw_tests import SimpleSerial,detect_esp32_port; ..."

## Comments

### 2026-12-21T21:27:26Z · @antigravity

Replaced one-liner blob with clean no-AI script tools/scan_900mhz_24h.py (+ make scan-900) and updated docs/24h_900mhz_scan.md. Not run here.
