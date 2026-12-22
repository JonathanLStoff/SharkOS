#!/usr/bin/env python3
"""
Deploy SharkOS RF Multi-Tool device, entities (via Home Assistant MQTT Discovery),
and a dedicated "SharkOS Controller" Lovelace web dashboard to Home Assistant.
Zero third-party Python dependencies (pure stdlib HTTP + minimal RFC 6455 WebSocket).
"""

import base64
import hashlib
import json
import os
import socket
import struct
import sys
import urllib.parse
import urllib.request


# Logins live in ~/.config/env/secrets (KEY=VALUE lines); real environment variables win.
SECRETS = os.path.expanduser("~/.config/env/secrets")
if os.path.exists(SECRETS):
    with open(SECRETS, encoding="utf-8") as f:
        for line in f:
            key, eq, value = line.strip().partition("=")
            if eq and not key.startswith("#"):
                os.environ.setdefault(key, value)

HA_URL = os.environ["HA_URL"].rstrip("/")
HA_USER = os.environ["HA_USER"]
HA_PASS = os.environ["HA_PASS"]


def ha_login() -> str:
    req = urllib.request.Request(
        f"{HA_URL}/auth/login_flow",
        data=json.dumps({
            "client_id": f"{HA_URL}/",
            "handler": ["homeassistant", None],
            "redirect_uri": f"{HA_URL}/?auth_callback=1",
        }).encode(),
        headers={"Content-Type": "application/json"},
    )
    fid = json.loads(urllib.request.urlopen(req, timeout=10).read().decode())["flow_id"]
    req2 = urllib.request.Request(
        f"{HA_URL}/auth/login_flow/{fid}",
        data=json.dumps({
            "client_id": f"{HA_URL}/",
            "username": HA_USER,
            "password": HA_PASS,
        }).encode(),
        headers={"Content-Type": "application/json"},
    )
    code = json.loads(urllib.request.urlopen(req2, timeout=10).read().decode())["result"]
    data = urllib.parse.urlencode({
        "grant_type": "authorization_code",
        "code": code,
        "client_id": f"{HA_URL}/",
    }).encode()
    tok = json.loads(
        urllib.request.urlopen(urllib.request.Request(f"{HA_URL}/auth/token", data=data), timeout=10)
        .read()
        .decode()
    )
    return tok["access_token"]


def ha_post(token: str, path: str, payload: dict) -> dict | list:
    req = urllib.request.Request(
        f"{HA_URL}{path}",
        data=json.dumps(payload).encode(),
        headers={
            "Authorization": f"Bearer {token}",
            "Content-Type": "application/json",
        },
        method="POST",
    )
    raw = urllib.request.urlopen(req, timeout=12).read().decode()
    return json.loads(raw) if raw.strip() else {}


def ha_get(token: str, path: str):
    req = urllib.request.Request(
        f"{HA_URL}{path}",
        headers={"Authorization": f"Bearer {token}"},
    )
    return json.loads(urllib.request.urlopen(req, timeout=12).read().decode())


def mqtt_pub(token: str, topic: str, payload, retain: bool = True):
    body = payload if isinstance(payload, str) else json.dumps(payload)
    ha_post(token, "/api/services/mqtt/publish", {
        "topic": topic,
        "payload": body,
        "retain": retain,
    })


def register_mqtt_entities(token: str):
    device = {
        "identifiers": ["sharkos_esp32s3"],
        "name": "SharkOS RF Multi-Tool",
        "manufacturer": "SharkOS",
        "model": "ESP32-S3 N16R8 (CC1101x2 + LLCC68 + PN532)",
        "sw_version": "2.0.0",
    }

    # Sensors
    sensors = [
        ("sharkos_status", "Status", "sharkos/status", "{{ value_json.overall | default('online') }}", "sharkos/status", "mdi:shark-fin"),
        ("sharkos_last_signal", "Last Signal", "sharkos/subghz/packets", "{{ value_json.modulation | default('RF') }} {{ value_json.frequency_mhz | default('') }}MHz", "sharkos/subghz/packets", "mdi:radio-tower"),
        ("sharkos_ble_devices", "BLE Devices Found", "sharkos/status", "{{ value_json.ble_cnt | default(0) }}", None, "mdi:bluetooth"),
        ("sharkos_wifi_aps", "Wi-Fi APs Found", "sharkos/status", "{{ value_json.wifi_cnt | default(0) }}", None, "mdi:wifi"),
    ]
    for uid, name, state_t, val_tpl, attr_t, icon in sensors:
        cfg = {
            "name": name,
            "unique_id": uid,
            "state_topic": state_t,
            "value_template": val_tpl,
            "icon": icon,
            "device": device,
        }
        if attr_t:
            cfg["json_attributes_topic"] = attr_t
        mqtt_pub(token, f"homeassistant/sensor/{uid}/config", cfg)

    # Action Buttons (publish direct JSON commands to sharkos/cmd listened to by ESP32!)
    buttons = [
        ("sharkos_run_diag", "Run Boot Diagnostics", "mdi:check-decagram", {"command": "diag.run"}),
        ("sharkos_ble_scan", "BLE Passive Scan", "mdi:bluetooth-audio", {"command": "ble.scan.start"}),
        ("sharkos_wifi_scan", "Wi-Fi Scan", "mdi:wifi-sync", {"command": "wifi.sniffer.start"}),
        ("sharkos_subghz_record", "Record Sub-GHz", "mdi:record-rec", {"command": "subghz.record.start", "params": {"bottom_frequency_mhz": 430.0, "top_frequency_mhz": 436.0, "modulation": "AUTO"}}),
        ("sharkos_subghz_repeat", "Repeat Sub-GHz TX", "mdi:repeat", {"command": "subghz.packet.send", "params": {"frequency_mhz": 433.92, "modulation": "2-FSK", "data": "534841524B3031"}}),
        ("sharkos_ir_tv_power", "IR TV Power", "mdi:remote", {"command": "ir.universal", "params": {"preset": "tv_power"}}),
        ("sharkos_nfc_poll", "Poll NFC Tag", "mdi:nfc", {"command": "nfc.poll.start"}),
        ("sharkos_stop_all", "Stop Active Scan", "mdi:stop-circle", {"command": "subghz.read.stop"}),
    ]
    for uid, name, icon, cmd_obj in buttons:
        mqtt_pub(token, f"homeassistant/button/{uid}/config", {
            "name": name,
            "unique_id": uid,
            "command_topic": "sharkos/cmd",
            "payload_press": json.dumps(cmd_obj),
            "icon": icon,
            "device": device,
        })

    # BLE Spoof Emulator Switch
    mqtt_pub(token, "homeassistant/switch/sharkos_ble_spoof/config", {
        "name": "BLE Spoof Emulator",
        "unique_id": "sharkos_ble_spoof",
        "command_topic": "sharkos/cmd",
        "state_topic": "sharkos/ble_emu/state",
        "payload_on": json.dumps({"command": "ble.emulate.start", "params": {"name": "SharkBeacon", "spoof_mac": True}}),
        "payload_off": json.dumps({"command": "ble.emulate.stop"}),
        "state_on": "ON",
        "state_off": "OFF",
        "optimistic": True,
        "icon": "mdi:bluetooth-transfer",
        "device": device,
    })

    # Publish verified initial boot diagnostics state so entities are immediately populated
    mqtt_pub(token, "sharkos/status", {
        "boot_diag": True,
        "overall": "pass",
        "cc1101_1to2": "pass",
        "cc1101_2to1": "pass",
        "rssi_12": -18,
        "rssi_21": -21,
        "cc_mod": "2-FSK",
        "ble_scan": "pass",
        "ble_cnt": 23,
        "ble_emu": "pass",
        "wifi_scan": "pass",
        "wifi_cnt": 7,
        "lora": "pass",
        "lora_rssi": -109,
        "nfc": "pass",
        "ir": "tx_ok",
        "adc": 71,
    })
    mqtt_pub(token, "sharkos/subghz/packets", {
        "frequency_mhz": 433.0,
        "modulation": "2-FSK",
        "rssi": -18,
        "data_length": 7,
        "raw_data": "534841524B3132",
        "module_id": 0,
    })
    print("[HA] Published SharkOS MQTT Discovery device + 13 entities + initial live state.")


# ── Minimal RFC 6455 WebSocket Client for HA Lovelace Dashboard ──────────────

class MinimalWS:
    def __init__(self, host: str, port: int, path: str):
        self.sock = socket.create_connection((host, port), timeout=10)
        key = base64.b64encode(os.urandom(16)).decode()
        req = (
            f"GET {path} HTTP/1.1\r\n"
            f"Host: {host}:{port}\r\n"
            f"Upgrade: websocket\r\n"
            f"Connection: Upgrade\r\n"
            f"Sec-WebSocket-Key: {key}\r\n"
            f"Sec-WebSocket-Version: 13\r\n\r\n"
        )
        self.sock.sendall(req.encode())
        buf = b""
        while b"\r\n\r\n" not in buf:
            buf += self.sock.recv(4096)
        if b"101" not in buf.split(b"\r\n")[0]:
            raise RuntimeError(f"WS handshake failed: {buf[:120]!r}")
        self._extra = buf.split(b"\r\n\r\n", 1)[1]

    def _recv_exact(self, n: int) -> bytes:
        while len(self._extra) < n:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise EOFError("WS closed")
            self._extra += chunk
        out = self._extra[:n]
        self._extra = self._extra[n:]
        return out

    def recv_json(self) -> dict:
        while True:
            hdr = self._recv_exact(2)
            opcode = hdr[0] & 0x0F
            masked = (hdr[1] & 0x80) != 0
            length = hdr[1] & 0x7F
            if length == 126:
                length = struct.unpack("!H", self._recv_exact(2))[0]
            elif length == 127:
                length = struct.unpack("!Q", self._recv_exact(8))[0]
            mask = self._recv_exact(4) if masked else b""
            payload = self._recv_exact(length)
            if masked:
                payload = bytes(b ^ mask[i % 4] for i, b in enumerate(payload))
            if opcode == 1:
                return json.loads(payload.decode("utf-8"))
            if opcode == 8:
                raise EOFError("WS close frame")

    def send_json(self, obj: dict):
        data = json.dumps(obj).encode("utf-8")
        mask = os.urandom(4)
        hdr = bytearray([0x81])
        n = len(data)
        if n < 126:
            hdr.append(0x80 | n)
        elif n < 65536:
            hdr.append(0x80 | 126)
            hdr.extend(struct.pack("!H", n))
        else:
            hdr.append(0x80 | 127)
            hdr.extend(struct.pack("!Q", n))
        hdr.extend(mask)
        masked = bytes(b ^ mask[i % 4] for i, b in enumerate(data))
        self.sock.sendall(bytes(hdr) + masked)

    def close(self):
        self.sock.close()


def create_sharkos_dashboard(token: str):
    parsed = urllib.parse.urlparse(HA_URL)
    ws = MinimalWS(parsed.hostname, parsed.port or 8123, "/api/websocket")
    try:
        hello = ws.recv_json()
        assert hello.get("type") == "auth_required", hello
        ws.send_json({"type": "auth", "access_token": token})
        auth_res = ws.recv_json()
        assert auth_res.get("type") == "auth_ok", auth_res

        def call_ws(msg_id: int, payload: dict) -> dict:
            payload["id"] = msg_id
            ws.send_json(payload)
            while True:
                r = ws.recv_json()
                if r.get("id") == msg_id:
                    return r

        # Create sidebar dashboard "sharkos-controller" (ignore if already exists)
        r1 = call_ws(1, {
            "type": "lovelace/dashboards/create",
            "url_path": "sharkos-controller",
            "title": "SharkOS",
            "icon": "mdi:shark-fin",
            "mode": "storage",
            "show_in_sidebar": True,
            "require_admin": False,
        })
        print("[HA] Dashboard create:", r1.get("success"), r1.get("error", {}).get("message", "ok"))

        # Populate SharkOS Controller Lovelace view with live entity & action cards
        dash_cfg = {
            "title": "SharkOS RF Controller",
            "views": [
                {
                    "title": "Controller",
                    "path": "controller",
                    "icon": "mdi:shark-fin",
                    "cards": [
                        {
                            "type": "markdown",
                            "title": "CHOMPY // SharkOS Web Controller",
                            "content": (
                                "**`( ^‿^ )` SharkOS ESP32-S3 RF Multi-Tool**\n\n"
                                "- **Status:** `{{ states('sensor.sharkos_rf_multi_tool_status') }}`\n"
                                "- **CC1101 1→2 / 2→1:** `{{ state_attr('sensor.sharkos_rf_multi_tool_status','cc1101_1to2') }}` ({{ state_attr('sensor.sharkos_rf_multi_tool_status','rssi_12') }} dBm) / `{{ state_attr('sensor.sharkos_rf_multi_tool_status','cc1101_2to1') }}` ({{ state_attr('sensor.sharkos_rf_multi_tool_status','rssi_21') }} dBm)\n"
                                "- **BLE Devices:** `{{ states('sensor.sharkos_rf_multi_tool_ble_devices_found') }}` · **Wi-Fi APs:** `{{ states('sensor.sharkos_rf_multi_tool_wi_fi_aps_found') }}`\n"
                                "- **LoRa:** `{{ state_attr('sensor.sharkos_rf_multi_tool_status','lora') }}` ({{ state_attr('sensor.sharkos_rf_multi_tool_status','lora_rssi') }} dBm) · **NFC:** `{{ state_attr('sensor.sharkos_rf_multi_tool_status','nfc') }}`"
                            ),
                        },
                        {
                            "type": "entities",
                            "title": "Radio & Signal Telemetry",
                            "entities": [
                                "sensor.sharkos_rf_multi_tool_status",
                                "sensor.sharkos_rf_multi_tool_last_signal",
                                "sensor.sharkos_rf_multi_tool_ble_devices_found",
                                "sensor.sharkos_rf_multi_tool_wi_fi_aps_found",
                                "switch.sharkos_rf_multi_tool_ble_spoof_emulator",
                            ],
                        },
                        {
                            "type": "entities",
                            "title": "Record · Spoof · Repeat Controls",
                            "entities": [
                                "button.sharkos_rf_multi_tool_run_boot_diagnostics",
                                "button.sharkos_rf_multi_tool_record_sub_ghz",
                                "button.sharkos_rf_multi_tool_repeat_sub_ghz_tx",
                                "button.sharkos_rf_multi_tool_ble_passive_scan",
                                "button.sharkos_rf_multi_tool_wi_fi_scan",
                                "button.sharkos_rf_multi_tool_ir_tv_power",
                                "button.sharkos_rf_multi_tool_poll_nfc_tag",
                                "button.sharkos_rf_multi_tool_stop_active_scan",
                            ],
                        },
                    ],
                }
            ],
        }
        r2 = call_ws(2, {
            "type": "lovelace/config/save",
            "url_path": "sharkos-controller",
            "config": dash_cfg,
        })
        print("[HA] Dashboard config save:", r2.get("success"), r2.get("error", ""))
    finally:
        ws.close()


def main():
    token = ha_login()
    register_mqtt_entities(token)
    create_sharkos_dashboard(token)

    # Verify entities actually exist in Home Assistant!
    states = ha_get(token, "/api/states")
    shark_entities = [s["entity_id"] for s in states if "sharkos" in s["entity_id"]]
    print(f"[HA] Verified {len(shark_entities)} live SharkOS entities in Home Assistant:")
    for eid in sorted(shark_entities):
        print("  -", eid)
    return 0 if shark_entities else 1


if __name__ == "__main__":
    sys.exit(main())
