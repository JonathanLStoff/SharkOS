from __future__ import annotations

from homeassistant.components.button import ButtonEntity
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.entity_platform import AddEntitiesCallback

from . import SharkOSHub
from .const import DOMAIN


def _device_info() -> DeviceInfo:
    return DeviceInfo(
        identifiers={(DOMAIN, "sharkos_esp32s3")},
        name="SharkOS RF Multi-Tool",
        manufacturer="SharkOS",
        model="ESP32-S3 N16R8 (CC1101x2 + LLCC68 + PN532)",
    )


async def async_setup_entry(
    hass: HomeAssistant, entry: ConfigEntry, async_add_entities: AddEntitiesCallback
) -> None:
    hub: SharkOSHub = hass.data[DOMAIN][entry.entry_id]
    specs = [
        ("run_diag", "Run Boot Diagnostics", "mdi:check-decagram", "diag.run", None),
        ("ble_scan", "Start BLE Scan", "mdi:bluetooth-audio", "ble.scan.start", None),
        ("wifi_scan", "Start Wi-Fi Scan", "mdi:wifi-sync", "wifi.sniffer.start", None),
        ("subghz_sniff", "Record Sub-GHz Signals", "mdi:record-rec", "subghz.record.start", {"bottom_frequency_mhz": 430.0, "top_frequency_mhz": 436.0, "modulation": "AUTO"}),
        ("subghz_replay", "Repeat Last Sub-GHz Signal", "mdi:repeat", "__replay__", None),
        ("ir_tv_power", "IR Universal TV Power", "mdi:remote", "ir.universal", {"preset": "tv_power"}),
        ("nfc_poll", "Poll NFC Tag", "mdi:nfc", "nfc.poll.start", None),
        ("stop_all", "Stop Active Scan", "mdi:stop-circle", "subghz.read.stop", None),
    ]
    async_add_entities([SharkOSButton(hub, *s) for s in specs])


class SharkOSButton(ButtonEntity):
    _attr_has_entity_name = True

    def __init__(self, hub: SharkOSHub, key: str, name: str, icon: str, cmd: str, params: dict | None) -> None:
        self._hub = hub
        self._cmd = cmd
        self._params = params
        self._attr_unique_id = f"sharkos_btn_{key}"
        self._attr_name = name
        self._attr_icon = icon
        self._attr_device_info = _device_info()

    async def async_press(self) -> None:
        if self._cmd == "__replay__":
            sig = self._hub.last_signal
            await self._hub.async_send_command(
                "subghz.packet.send",
                {
                    "frequency_mhz": float(sig.get("frequency_mhz", 433.92)),
                    "modulation": str(sig.get("modulation", "2-FSK")),
                    "data": str(sig.get("raw_data", "534841524B3031")),
                },
            )
            return
        await self._hub.async_send_command(self._cmd, self._params)
