#!/usr/bin/env python3
"""24-hour 900 MHz disruption scanner (no AI, zero external pip packages).

Continuously cycles across 890-930 MHz and the two disrupting sub-harmonic
fundamental bands whose harmonics land inside 890-930 MHz:
  - 300-310 MHz (3rd sub-harmonic: 3x = 900-930 MHz, e.g. 306 -> 918 MHz)
  - 445-465 MHz (2nd sub-harmonic: 2x = 890-930 MHz, e.g. 459 -> 918 MHz)
  - 890-930 MHz (fundamental target band)

Logs newline-delimited JSON (JSONL) straight to disk with line buffering so a
Home Assistant USB host or any PC can safely record for 24h without data loss.
Auto-reconnects if serial drops momentarily.
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from run_hw_tests import SimpleSerial, detect_esp32_port  # noqa: E402

BANDS: list[tuple[float, float, str]] = [
    (300.0, 310.0, "3rd_sub"),
    (445.0, 465.0, "2nd_sub"),
    (890.0, 930.0, "fund"),
]


def utc_now() -> str:
    return dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")


def run_scan(args: argparse.Namespace) -> int:
    out_path = Path(args.out)
    out_path.parent.mkdir(parents=True, exist_ok=True)
    deadline = time.time() + args.hours * 3600.0
    cycle = 0
    total_lines = 0
    ser: SimpleSerial | None = None

    print(
        f"SharkOS 900 MHz scanner | hours={args.hours} dwell={args.dwell}s "
        f"out={out_path} port={args.port or 'auto'}",
        flush=True,
    )

    try:
        with out_path.open("a", encoding="utf-8", buffering=1) as fh:
            while time.time() < deadline:
                if ser is None:
                    port = args.port or detect_esp32_port()
                    if not port:
                        print(f"[{utc_now()}] No ESP32 port found; retrying in 5s...", flush=True)
                        time.sleep(5.0)
                        continue
                    try:
                        ser = SimpleSerial(port, args.baud)
                        ser.drain()
                        print(f"[{utc_now()}] Connected on {port}", flush=True)
                    except Exception as exc:  # noqa: BLE001
                        print(f"[{utc_now()}] Open failed on {port}: {exc}; retrying in 5s...", flush=True)
                        time.sleep(5.0)
                        continue

                cycle += 1
                try:
                    for lo, hi, tag in BANDS:
                        if time.time() >= deadline:
                            break
                        start_cmd = json.dumps({
                            "command": "subghz.read.start",
                            "params": {
                                "bottom_frequency_mhz": lo,
                                "top_frequency_mhz": hi,
                                "modulation": "ASK",
                                "rssi_threshold": args.rssi,
                            },
                        })
                        ser.write_line(start_cmd)
                        t0 = time.time()
                        band_lines = 0
                        while time.time() - t0 < args.dwell and time.time() < deadline:
                            raw = ser.read_line(0.35)
                            if not raw:
                                continue
                            ls = raw.strip()
                            if not ls:
                                continue
                            rec = {
                                "ts": utc_now(),
                                "epoch": round(time.time(), 3),
                                "cycle": cycle,
                                "band": tag,
                                "lo_mhz": lo,
                                "hi_mhz": hi,
                                "line": ls,
                            }
                            fh.write(json.dumps(rec) + "\n")
                            band_lines += 1
                            total_lines += 1
                        ser.write_line("subghz.read.stop")
                        time.sleep(0.25)
                        rem_h = max(0.0, (deadline - time.time()) / 3600.0)
                        print(
                            f"[{utc_now()}] cycle={cycle} band={tag} ({lo:g}-{hi:g} MHz) "
                            f"lines={band_lines} total={total_lines} rem={rem_h:.2f}h",
                            flush=True,
                        )
                except Exception as exc:  # noqa: BLE001
                    print(f"[{utc_now()}] Serial error: {exc}; reconnecting...", flush=True)
                    try:
                        ser.close()
                    except Exception:  # noqa: BLE001
                        pass
                    ser = None
                    time.sleep(3.0)
    except KeyboardInterrupt:
        print(f"\n[{utc_now()}] Stopped by user. Saved {total_lines} line(s) to {out_path}", flush=True)
        return 0
    finally:
        if ser is not None:
            try:
                ser.write_line("subghz.read.stop")
            except Exception:  # noqa: BLE001
                pass
            ser.close()

    print(f"[{utc_now()}] Done. Saved {total_lines} line(s) to {out_path}", flush=True)
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Continuous 24h 900 MHz disruption scanner (no AI)")
    ap.add_argument("--port", default=None, help="Serial port (auto-detected if omitted)")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--hours", type=float, default=24.0, help="Total run duration in hours")
    ap.add_argument("--dwell", type=float, default=10.0, help="Seconds per band window per cycle")
    ap.add_argument("--rssi", type=int, default=-85, help="RSSI threshold in dBm")
    ap.add_argument("--out", default="scan_24h_900mhz.jsonl", help="Output JSONL log path")
    return run_scan(ap.parse_args())


if __name__ == "__main__":
    raise SystemExit(main())
