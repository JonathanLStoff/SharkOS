#!/usr/bin/env python3
"""
Cross-platform (macOS + Windows + Linux) PC hardware test runner for SharkOS.
Zero third-party dependencies: uses pyserial if installed, otherwise falls back
to Win32 kernel32 (Windows) or POSIX termios/fcntl (macOS/Linux).
"""

import argparse
import glob
import json
import os
import platform
import re
import select
import subprocess
import sys
import time


# ── Cross-platform port auto-detection ───────────────────────────────────────

def detect_esp32_port() -> str | None:
    """Try arduino-cli board list first, then OS-specific heuristics."""
    try:
        out = subprocess.check_output(
            ["arduino-cli", "board", "list"],
            stderr=subprocess.DEVNULL,
            text=True,
            timeout=8,
        )
        for line in out.splitlines():
            low = line.lower()
            if "esp32" in low or "usbmodem" in low or "usbserial" in low:
                parts = line.split()
                if parts:
                    return parts[0]
    except Exception:
        pass

    sys_name = platform.system()
    if sys_name == "Darwin":
        for pat in ("/dev/cu.usbmodem*", "/dev/cu.usbserial*", "/dev/cu.SLAB*", "/dev/cu.wchusbserial*"):
            hits = sorted(glob.glob(pat))
            if hits:
                return hits[0]
    elif sys_name == "Linux":
        for pat in ("/dev/ttyACM*", "/dev/ttyUSB*"):
            hits = sorted(glob.glob(pat))
            if hits:
                return hits[0]
    elif sys_name == "Windows":
        try:
            import winreg
            key = winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"HARDWARE\DEVICEMAP\SERIALCOMM")
            ports = []
            i = 0
            while True:
                try:
                    name, val, _ = winreg.EnumValue(key, i)
                    ports.append((name, val))
                    i += 1
                except OSError:
                    break
            winreg.CloseKey(key)
            # Prefer USB/CDC ports over COM1
            for name, val in ports:
                if "usb" in name.lower() or "cdc" in name.lower() or val != "COM1":
                    return val
            if ports:
                return ports[0][1]
        except Exception:
            pass
    return None


# ── Zero-dependency cross-platform Serial wrapper ────────────────────────────

class SimpleSerial:
    def __init__(self, port: str, baud: int = 115200):
        self.port = port
        self.baud = baud
        self._backend = None
        self._buf = b""
        self._open()

    def _open(self):
        # 1) Use pyserial if available
        try:
            import serial  # type: ignore
            self._ser = serial.Serial()
            self._ser.port = self.port
            self._ser.baudrate = self.baud
            self._ser.timeout = 0.25
            self._ser.dtr = False
            self._ser.rts = False
            self._ser.open()
            self._backend = "pyserial"
            return
        except ImportError:
            pass

        # 2) Windows Win32 API via ctypes
        if platform.system() == "Windows":
            self._open_win32()
            self._backend = "win32"
        else:
            # 3) macOS / Linux POSIX termios
            self._open_posix()
            self._backend = "posix"

    def _open_win32(self):
        import ctypes
        from ctypes import wintypes

        class DCB(ctypes.Structure):
            _fields_ = [
                ("DCBlength", wintypes.DWORD),
                ("BaudRate", wintypes.DWORD),
                ("fFlags", wintypes.DWORD),
                ("wReserved", wintypes.WORD),
                ("XonLim", wintypes.WORD),
                ("XoffLim", wintypes.WORD),
                ("ByteSize", wintypes.BYTE),
                ("Parity", wintypes.BYTE),
                ("StopBits", wintypes.BYTE),
                ("XonChar", ctypes.c_char),
                ("XoffChar", ctypes.c_char),
                ("ErrorChar", ctypes.c_char),
                ("EofChar", ctypes.c_char),
                ("EvtChar", ctypes.c_char),
                ("wReserved1", wintypes.WORD),
            ]

        class COMMTIMEOUTS(ctypes.Structure):
            _fields_ = [
                ("ReadIntervalTimeout", wintypes.DWORD),
                ("ReadTotalTimeoutMultiplier", wintypes.DWORD),
                ("ReadTotalTimeoutConstant", wintypes.DWORD),
                ("WriteTotalTimeoutMultiplier", wintypes.DWORD),
                ("WriteTotalTimeoutConstant", wintypes.DWORD),
            ]

        k32 = ctypes.WinDLL("kernel32", use_last_error=True)
        self._k32 = k32
        dev = self.port if self.port.startswith(r"\\.") else f"\\\\.\\{self.port}"
        GENERIC_READ = 0x80000000
        GENERIC_WRITE = 0x40000000
        OPEN_EXISTING = 3
        INVALID_HANDLE_VALUE = wintypes.HANDLE(-1).value

        k32.CreateFileW.restype = wintypes.HANDLE
        h = k32.CreateFileW(dev, GENERIC_READ | GENERIC_WRITE, 0, None, OPEN_EXISTING, 0, None)
        if h == INVALID_HANDLE_VALUE:
            err = ctypes.get_last_error()
            raise OSError(f"Failed to open {self.port} (Win32 error {err})")
        self._handle = h

        dcb = DCB()
        dcb.DCBlength = ctypes.sizeof(DCB)
        if not k32.GetCommState(h, ctypes.byref(dcb)):
            raise OSError("GetCommState failed")
        dcb.BaudRate = self.baud
        dcb.ByteSize = 8
        dcb.Parity = 0
        dcb.StopBits = 0
        # fBinary=1, disable DTR/RTS auto-handshake so we control reset explicitly
        dcb.fFlags = 0x0001
        if not k32.SetCommState(h, ctypes.byref(dcb)):
            raise OSError("SetCommState failed")

        timeouts = COMMTIMEOUTS(50, 0, 200, 0, 2000)
        k32.SetCommTimeouts(h, ctypes.byref(timeouts))
        # Clear DTR & RTS initially
        k32.EscapeCommFunction(h, 6)  # CLRDTR
        k32.EscapeCommFunction(h, 4)  # CLRRTS

    def _open_posix(self):
        import termios
        fd = os.open(self.port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
        self._fd = fd
        attrs = termios.tcgetattr(fd)
        attrs[0] = 0  # iflag
        attrs[1] = 0  # oflag
        attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
        attrs[3] = 0  # lflag (raw)
        baud_const = getattr(termios, f"B{self.baud}", None)
        if baud_const is not None:
            attrs[4] = baud_const
            attrs[5] = baud_const
        attrs[6][termios.VMIN] = 0
        attrs[6][termios.VTIME] = 2
        termios.tcsetattr(fd, termios.TCSANOW, attrs)
        termios.tcflush(fd, termios.TCIOFLUSH)

    def reset_board(self):
        """Pulse RTS low->high->low to reset ESP32-S3 cleanly (without entering bootloader)."""
        if self._backend == "pyserial":
            self._ser.dtr = False
            self._ser.rts = True
            time.sleep(0.12)
            self._ser.rts = False
        elif self._backend == "win32":
            self._k32.EscapeCommFunction(self._handle, 6)  # CLRDTR
            self._k32.EscapeCommFunction(self._handle, 3)  # SETRTS
            time.sleep(0.12)
            self._k32.EscapeCommFunction(self._handle, 4)  # CLRRTS
        elif self._backend == "posix":
            import fcntl
            import struct
            TIOCM_RTS = 0x004
            TIOCMBIS = 0x5416 if platform.system() == "Linux" else 0x8004746C
            TIOCMBIC = 0x5417 if platform.system() == "Linux" else 0x8004746B
            try:
                fcntl.ioctl(self._fd, TIOCMBIS, struct.pack("I", TIOCM_RTS))
                time.sleep(0.12)
                fcntl.ioctl(self._fd, TIOCMBIC, struct.pack("I", TIOCM_RTS))
            except OSError:
                pass
        self._buf = b""

    def drain(self, duration: float = 0.15):
        end = time.monotonic() + duration
        while time.monotonic() < end:
            data = self._read_chunk(0.05)
            if not data:
                break
        self._buf = b""

    def write_line(self, text: str):
        raw = (text.rstrip("\r\n") + "\n").encode("utf-8")
        if self._backend == "pyserial":
            self._ser.write(raw)
            self._ser.flush()
        elif self._backend == "win32":
            import ctypes
            from ctypes import wintypes
            written = wintypes.DWORD(0)
            self._k32.WriteFile(self._handle, raw, len(raw), ctypes.byref(written), None)
        elif self._backend == "posix":
            os.write(self._fd, raw)

    def _read_chunk(self, timeout: float = 0.2) -> bytes:
        if self._backend == "pyserial":
            return self._ser.read(256)
        elif self._backend == "win32":
            import ctypes
            from ctypes import wintypes
            buf = ctypes.create_string_buffer(256)
            read = wintypes.DWORD(0)
            ok = self._k32.ReadFile(self._handle, buf, 256, ctypes.byref(read), None)
            if not ok:
                return b""
            return buf.raw[: read.value]
        elif self._backend == "posix":
            r, _, _ = select.select([self._fd], [], [], timeout)
            if not r:
                return b""
            try:
                return os.read(self._fd, 256)
            except BlockingIOError:
                return b""
        return b""

    def read_line(self, timeout: float = 0.5) -> str | None:
        deadline = time.monotonic() + timeout
        while True:
            nl = self._buf.find(b"\n")
            if nl >= 0:
                line = self._buf[:nl].rstrip(b"\r")
                self._buf = self._buf[nl + 1 :]
                return line.decode("utf-8", errors="replace")
            if time.monotonic() >= deadline:
                return None
            chunk = self._read_chunk(min(0.2, max(0.02, deadline - time.monotonic())))
            if chunk:
                self._buf += chunk

    def close(self):
        if self._backend == "pyserial":
            self._ser.close()
        elif self._backend == "win32":
            self._k32.CloseHandle(self._handle)
        elif self._backend == "posix":
            os.close(self._fd)


# ── Main runner ──────────────────────────────────────────────────────────────

def main() -> int:
    ap = argparse.ArgumentParser(description="SharkOS real-world hardware test runner (macOS + Windows)")
    ap.add_argument("--port", "-p", default=None, help="Serial port (e.g. COM4 or /dev/cu.usbmodem*). Auto-detected if omitted.")
    ap.add_argument("--baud", "-b", type=int, default=115200, help="Baud rate (default: 115200)")
    ap.add_argument("--cmd", "-c", default="diag.run", help="Serial command to send (default: diag.run)")
    ap.add_argument("--timeout", "-t", type=int, default=60, help="Timeout in seconds (default: 60)")
    ap.add_argument("--reset", action="store_true", help="Reset ESP32 before running")
    ap.add_argument("--boot-diag", action="store_true", help="Wait for automatic boot HWDIAG_JSON without sending a command")
    args = ap.parse_args()

    port = args.port or detect_esp32_port()
    if not port:
        print("[PC] ERROR: No ESP32 serial port detected. Pass --port COM4 (or PORT=/dev/cu.usbmodem*).", file=sys.stderr)
        return 2

    print(f"[PC] Opening {port} @ {args.baud} baud ({platform.system()})...")
    ser = SimpleSerial(port, args.baud)
    try:
        if args.reset:
            print(f"[PC] Sending reset pulse on {port}...")
            ser.reset_board()
            if not args.boot_diag:
                boot_end = time.monotonic() + 25.0
                while time.monotonic() < boot_end:
                    line = ser.read_line(0.5)
                    if line is None:
                        continue
                    print(line, flush=True)
                    if re.search(r"WiFiCtrl|Pairing mode|Already paired|HWDIAG_JSON:", line):
                        break
                time.sleep(0.3)
        else:
            ser.drain(0.2)

        if not args.boot_diag:
            print(f"\n[PC] >>> Sending command: {args.cmd}", flush=True)
            ser.write_line(args.cmd)

        json_str = None
        deadline = time.monotonic() + args.timeout
        while time.monotonic() < deadline:
            line = ser.read_line(0.5)
            if line is None:
                continue
            print(line, flush=True)
            if line.startswith("HWDIAG_JSON:"):
                json_str = line[len("HWDIAG_JSON:"):].strip()
                break

        if not json_str:
            print(f"\n[PC] ERROR: Timed out after {args.timeout}s waiting for HWDIAG_JSON.", file=sys.stderr)
            return 2

        diag = json.loads(json_str)
        overall = str(diag.get("overall", "unknown")).upper()
        print("\n================ SHARKOS HARDWARE TEST SUMMARY ================")
        print(f"Overall : {overall}")
        print(f"JSON len: {len(json_str)} bytes (BLE 512-MTU safe: {len(json_str) <= 490})")
        for k, v in diag.items():
            if k in ("boot_diag", "overall"):
                continue
            print(f"  {k:<18}: {v}")
        print("===============================================================")
        return 0 if diag.get("overall") == "pass" else 1
    finally:
        ser.close()


if __name__ == "__main__":
    sys.exit(main())
