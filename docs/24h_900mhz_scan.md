# 24-Hour 900 MHz Disruption Scan (Plug-and-Run, No AI)

Continuous 24-hour (`86,400 s`) scan across **890–930 MHz** plus only the two fundamental bands whose harmonics land inside **890–930 MHz**:

- **`300–310 MHz`** (3rd sub-harmonic: `3× = 900–930 MHz`, e.g. `306 → 918 MHz`)
- **`445–465 MHz`** (2nd sub-harmonic: `2× = 890–930 MHz`, e.g. `459 → 918 MHz`)
- **`890–930 MHz`** (fundamental target band)

*(Pure Python — no AI, zero external pip packages, auto-reconnects on serial drops, line-buffered JSONL output.)*

---

## Simple Command (Any Computer: macOS / Windows / Linux)

Plug in the SharkOS ESP32-S3 over USB and run from the repo root:

```bash
python3 tools/scan_900mhz_24h.py
```

Or via Make:

```bash
make scan-900
```

### Optional Flags
```bash
# Pin serial port or change output file / duration
python3 tools/scan_900mhz_24h.py --port COM4 --hours 24 --dwell 10 --out scan_24h_900mhz.jsonl
```

On Windows where only `python` is installed, replace `python3` with `python`.

---

## Output Format (`scan_24h_900mhz.jsonl`)

Each line is a self-contained JSON record:

```json
{"ts":"2026-12-21T21:30:00Z","epoch":1797888600.123,"cycle":1,"band":"fund","lo_mhz":890.0,"hi_mhz":930.0,"line":"..."}
```
