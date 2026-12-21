#!/usr/bin/env python3
"""
SharkOS Sub-GHz Coax Cable Tracer — PC Control Script & Field Reference
=======================================================================

WHAT WE BUILT & WHY
-------------------
This tool turns the SharkOS ESP32-S3 into a pulsed Sub-GHz RF beacon injected
onto an unknown coax cable behind drywall, paired with the upgraded Flipper Zero
`Hot/Cold` app (`flipper_hot_cold`, Sub-GHz mode) as a handheld RSSI radar /
Geiger-counter beeper.

HARDWARE SETUP (VERIFIED ON REAL HARDWARE)
------------------------------------------
- Transmitter : ESP32-S3 (SharkOS firmware, `main/coax_beacon.ino`) on USB Serial
                (default `COM4` on Windows).
- CC1101 #1   : **CONFIRMED COAX RADIO** (FSPI bus: CS=14, GDO0=1, GDO2=16).
- CC1101 #2   : Secondary/antenna radio (HSPI bus: CS=17) — kept safely in SIDLE
                whenever the coax beacon is running.
- Coax Wiring : **Inverted polarity** so the coax outer braid radiates as an
                antenna:
                  * CC1101 RF Center ("inside")  -> Coax OUTER SHIELD / BRAID
                  * CC1101 RF Ground ("outside") -> Coax INNER CORE
- Receiver    : Flipper Zero running:
                  * `/ext/apps/GPIO/hot_cold.fap` (Sub-GHz GO mode: ~28 Hz RSSI,
                    EMA smoothing, peak-hold `Pk`, squelch `Fl`, 100 ms pulse dot,
                    Geiger-counter beeps).
                  * `/ext/apps/Tools/sharkos_control.fap` (BLE remote + standing
                    test + wiring guide).

MEASURED STANDING-TEST BASELINE (Flipper on coax, 1 ft from ESP32, 433.92 MHz)
------------------------------------------------------------------------------
- Ambient (OFF)       : -85 dBm
- CC1101 #1 @ -20 dBm : -64 dBm peak (-71 dBm avg, pulse=1)  [+20 dB over ambient]
- CC1101 #2 @ -20 dBm : -82 dBm avg (~15 dB weaker than #1)
- CC1101 #1 @ -10 dBm : -54 dBm peak (-60 dBm avg, pulse=1)  [+30 dB over ambient]
- CC1101 #2 @ -10 dBm : -70 dBm avg (~10-16 dB weaker than #1)

POWER & FIELD-TUNING NOTES
--------------------------
- Valid CC1101 power levels: -30, -20, -15, -10, 0, 5, 7, 10 dBm.
- Default here is `+10 dBm` (10 mW, CC1101 hardware max) for tracing through
  drywall/studs. If the Flipper saturates everywhere in the room, drop to
  `0 dBm` (1 mW) or `-20 dBm`.
- Standing waves: At 433.92 MHz, expect natural peaks and dips every ~10-13 in
  along the cable. Watch the peak-hold (`Pk`) readout while sweeping.
- Flipper `Hot/Cold` Sub-GHz controls:
    * Up / Down   : Raise / lower squelch floor (`Fl`)
    * Left / Right: Step frequency preset (433.92 / 315.00 / 915.00 MHz)
    * OK          : Reset peak-hold (`Pk`); Long OK calibrates floor to ambient
    * Back        : Short press mutes/unmutes beeps; Long press exits

USAGE
-----
  python tools/coax_tracer.py start                  # Start CC1101 #1 @ +10 dBm, 433.92 MHz
  python tools/coax_tracer.py start --power 0        # Start at 0 dBm (1 mW)
  python tools/coax_tracer.py start --freq 315.0     # Use 315 MHz if 433.92 is noisy
  python tools/coax_tracer.py stop                   # Stop beacon (both CC1101s idle)
  python tools/coax_tracer.py status                 # Query current beacon JSON status
"""

import argparse
import json
import sys
import time
import serial


def send_cmd(port: str, baud: int, payload: dict) -> str:
    # Open with DTR/RTS low so the ESP32-S3 does NOT reset on connect.
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = baud
    ser.dtr = False
    ser.rts = False
    ser.timeout = 0.5
    ser.open()
    try:
        time.sleep(0.2)
        ser.reset_input_buffer()
        line = json.dumps(payload) + "\n"
        ser.write(line.encode("utf-8"))
        time.sleep(0.45)
        return ser.read_all().decode("utf-8", errors="ignore").strip()
    finally:
        ser.close()


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Control SharkOS ESP32-S3 Sub-GHz Coax Cable Tracer beacon."
    )
    parser.add_argument(
        "action",
        choices=["start", "stop", "status"],
        help="Beacon action: start, stop, or status",
    )
    parser.add_argument("--port", default="COM4", help="ESP32 serial port (default: COM4)")
    parser.add_argument("--baud", type=int, default=115200, help="Baud rate (default: 115200)")
    parser.add_argument("--radio", type=int, choices=[1, 2], default=1, help="CC1101 radio #1 (coax) or #2 (default: 1)")
    parser.add_argument("--freq", type=float, default=433.92, help="Frequency in MHz (default: 433.92)")
    parser.add_argument("--power", type=int, default=10, help="TX power in dBm: -30,-20,-15,-10,0,5,7,10 (default: 10)")
    parser.add_argument("--on-ms", type=int, default=60, help="Coded bit duration in ms (default: 60)")
    parser.add_argument("--off-ms", type=int, default=60, help="Coded bit duration in ms (default: 60)")

    args = parser.parse_args()

    if args.action == "start":
        payload = {
            "command": "coax.beacon.start",
            "params": {
                "radio": args.radio,
                "freq_mhz": args.freq,
                "power_dbm": args.power,
                "on_ms": args.on_ms,
                "off_ms": args.off_ms,
            },
        }
    elif args.action == "stop":
        payload = {"command": "coax.beacon.stop"}
    else:
        payload = {"command": "coax.beacon.status"}

    out = send_cmd(args.port, args.baud, payload)
    if out:
        print(out)
    return 0


if __name__ == "__main__":
    sys.exit(main())
