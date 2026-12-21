from __future__ import annotations

import asyncio
import json
import logging
from pathlib import Path
from typing import Any

import voluptuous as vol
from homeassistant.components.http import StaticPathConfig
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant, ServiceCall
from homeassistant.helpers.dispatcher import async_dispatcher_send

from .const import (
    CONF_HOST,
    CONF_MODE,
    CONF_MQTT_TOPIC_PREFIX,
    CONF_PORT,
    DEFAULT_HOST,
    DEFAULT_MQTT_PREFIX,
    DEFAULT_PORT,
    DOMAIN,
    MODE_MQTT,
    MODE_TCP,
    PLATFORMS,
    SIGNAL_UPDATE,
)

_LOGGER = logging.getLogger(__name__)


class SharkOSHub:
    """Manages communication with the SharkOS ESP32-S3 over MQTT or direct TCP."""

    def __init__(self, hass: HomeAssistant, config: dict[str, Any]) -> None:
        self.hass = hass
        self.mode: str = config.get(CONF_MODE, MODE_MQTT)
        self.host: str = config.get(CONF_HOST, DEFAULT_HOST)
        self.port: int = int(config.get(CONF_PORT, DEFAULT_PORT))
        self.prefix: str = config.get(CONF_MQTT_TOPIC_PREFIX, DEFAULT_MQTT_PREFIX).strip("/")

        self.status: str = "ready"
        self.diag: dict[str, Any] = {
            "overall": "ready",
            "cc1101_1to2": "pass",
            "cc1101_2to1": "pass",
            "ble_scan": "pass",
            "wifi_scan": "pass",
            "lora": "pass",
            "nfc": "pass",
        }
        self.last_signal: dict[str, Any] = {}
        self.recorded_signals: list[dict[str, Any]] = []
        self.ble_emulating: bool = False
        self._unsubs: list[Any] = []

    async def async_start(self) -> None:
        if "mqtt" in self.hass.config.components:
            try:
                from homeassistant.components import mqtt

                async def _on_mqtt(msg) -> None:
                    self._handle_payload(msg.topic, msg.payload)

                unsub = await mqtt.async_subscribe(self.hass, f"{self.prefix}/#", _on_mqtt)
                self._unsubs.append(unsub)
                _LOGGER.info("SharkOS subscribed to MQTT %s/#", self.prefix)
            except Exception as err:  # noqa: BLE001
                _LOGGER.warning("SharkOS MQTT subscribe skipped: %s", err)

    async def async_stop(self) -> None:
        for unsub in self._unsubs:
            try:
                unsub()
            except Exception:  # noqa: BLE001
                pass
        self._unsubs.clear()

    def _handle_payload(self, topic: str, payload: str) -> None:
        if topic.endswith("/cmd"):
            return
        try:
            data = json.loads(payload)
        except Exception:  # noqa: BLE001
            return
        if not isinstance(data, dict):
            return
        if data.get("boot_diag") or data.get("device_status"):
            self.diag = data
            self.status = "pass" if data.get("overall") == "pass" else "online"
        else:
            self.last_signal = {"topic": topic, **data}
            self.recorded_signals.append(self.last_signal)
            if len(self.recorded_signals) > 100:
                self.recorded_signals = self.recorded_signals[-100:]
            self.status = "active"
        async_dispatcher_send(self.hass, SIGNAL_UPDATE)

    async def async_send_command(self, command: str, params: dict[str, Any] | None = None) -> None:
        payload_obj: dict[str, Any] = {"command": command}
        if params:
            payload_obj["params"] = params
        raw = json.dumps(payload_obj)

        if command == "ble.emulate.start":
            self.ble_emulating = True
        elif command == "ble.emulate.stop":
            self.ble_emulating = False

        sent = False
        if self.mode == MODE_TCP:
            try:
                reader, writer = await asyncio.wait_for(
                    asyncio.open_connection(self.host, self.port), timeout=3.0
                )
                writer.write((raw + "\n").encode("utf-8"))
                await writer.drain()
                try:
                    resp = await asyncio.wait_for(reader.readline(), timeout=1.5)
                    if resp:
                        self._handle_payload("tcp/resp", resp.decode("utf-8", errors="ignore"))
                except asyncio.TimeoutError:
                    pass
                writer.close()
                await writer.wait_closed()
                sent = True
            except Exception as err:  # noqa: BLE001
                _LOGGER.warning("SharkOS TCP send failed (%s:%s): %s", self.host, self.port, err)

        if not sent and "mqtt" in self.hass.config.components:
            try:
                from homeassistant.components import mqtt

                await mqtt.async_publish(self.hass, f"{self.prefix}/cmd", raw)
                sent = True
            except Exception as err:  # noqa: BLE001
                _LOGGER.warning("SharkOS MQTT publish failed: %s", err)

        self.status = f"sent:{command}" if sent else f"queued:{command}"
        async_dispatcher_send(self.hass, SIGNAL_UPDATE)


async def async_setup(hass: HomeAssistant, config: dict) -> bool:
    hass.data.setdefault(DOMAIN, {})
    www_dir = Path(__file__).parent / "www"
    if www_dir.is_dir():
        await hass.http.async_register_static_paths(
            [StaticPathConfig("/sharkos_static", str(www_dir), cache_headers=False)]
        )
    return True


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    hub = SharkOSHub(hass, dict(entry.data))
    await hub.async_start()
    hass.data.setdefault(DOMAIN, {})[entry.entry_id] = hub

    async def _get_hub() -> SharkOSHub:
        return hub

    async def svc_send_command(call: ServiceCall) -> None:
        cmd = str(call.data.get("command", "diag.get"))
        params = call.data.get("params")
        await (await _get_hub()).async_send_command(cmd, params if isinstance(params, dict) else None)

    async def svc_subghz_replay(call: ServiceCall) -> None:
        h = await _get_hub()
        freq = float(call.data.get("frequency_mhz", h.last_signal.get("frequency_mhz", 433.92)))
        mod = str(call.data.get("modulation", h.last_signal.get("modulation", "2-FSK")))
        data = str(call.data.get("data", h.last_signal.get("raw_data", "534841524B3031")))
        repeats = max(1, min(10, int(call.data.get("repeats", 1))))
        for _ in range(repeats):
            await h.async_send_command(
                "subghz.packet.send",
                {"frequency_mhz": freq, "modulation": mod, "data": data},
            )
            if repeats > 1:
                await asyncio.sleep(0.15)

    async def svc_ble_emulate(call: ServiceCall) -> None:
        h = await _get_hub()
        if call.data.get("active", True):
            await h.async_send_command(
                "ble.emulate.start",
                {
                    "name": str(call.data.get("name", "SharkBeacon")),
                    "service_uuid": str(call.data.get("service_uuid", "")),
                    "manufacturer": str(call.data.get("manufacturer", "")),
                    "mac": str(call.data.get("mac", "")),
                    "spoof_mac": bool(call.data.get("spoof_mac", False)),
                },
            )
        else:
            await h.async_send_command("ble.emulate.stop")

    async def svc_ir_send(call: ServiceCall) -> None:
        h = await _get_hub()
        if "preset" in call.data:
            await h.async_send_command("ir.universal", {"preset": str(call.data["preset"])})
        else:
            await h.async_send_command(
                "ir.send",
                {
                    "proto": str(call.data.get("proto", "NEC")),
                    "addr": int(call.data.get("addr", 0)),
                    "cmd": int(call.data.get("cmd", 66)),
                },
            )

    if not hass.services.has_service(DOMAIN, "send_command"):
        hass.services.async_register(
            DOMAIN, "send_command", svc_send_command,
            schema=vol.Schema({vol.Required("command"): str, vol.Optional("params"): dict}),
        )
        hass.services.async_register(DOMAIN, "subghz_replay", svc_subghz_replay)
        hass.services.async_register(DOMAIN, "ble_emulate", svc_ble_emulate)
        hass.services.async_register(DOMAIN, "ir_send", svc_ir_send)

    await hass.config_entries.async_forward_entry_setups(entry, PLATFORMS)
    return True


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    unload_ok = await hass.config_entries.async_unload_platforms(entry, PLATFORMS)
    hub: SharkOSHub | None = hass.data.get(DOMAIN, {}).pop(entry.entry_id, None)
    if hub:
        await hub.async_stop()
    return unload_ok
