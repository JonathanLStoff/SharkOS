from __future__ import annotations

from homeassistant.components.sensor import SensorEntity
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant, callback
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.dispatcher import async_dispatcher_connect
from homeassistant.helpers.entity_platform import AddEntitiesCallback

from . import SharkOSHub
from .const import DOMAIN, SIGNAL_UPDATE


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
    async_add_entities(
        [
            SharkOSStatusSensor(hub),
            SharkOSLastSignalSensor(hub),
            SharkOSRecordedCountSensor(hub),
        ]
    )


class _SharkBaseSensor(SensorEntity):
    _attr_has_entity_name = True

    def __init__(self, hub: SharkOSHub) -> None:
        self._hub = hub
        self._attr_device_info = _device_info()

    async def async_added_to_hass(self) -> None:
        self.async_on_remove(
            async_dispatcher_connect(self.hass, SIGNAL_UPDATE, self._on_update)
        )

    @callback
    def _on_update(self) -> None:
        self.async_write_ha_state()


class SharkOSStatusSensor(_SharkBaseSensor):
    _attr_name = "Status"
    _attr_unique_id = "sharkos_status"
    _attr_icon = "mdi:shark-fin"

    @property
    def native_value(self):
        return self._hub.status

    @property
    def extra_state_attributes(self):
        return {
            "mode": self._hub.mode,
            "ble_emulating": self._hub.ble_emulating,
            "diag": self._hub.diag,
        }


class SharkOSLastSignalSensor(_SharkBaseSensor):
    _attr_name = "Last Signal"
    _attr_unique_id = "sharkos_last_signal"
    _attr_icon = "mdi:radio-tower"

    @property
    def native_value(self):
        sig = self._hub.last_signal
        if not sig:
            return "none"
        freq = sig.get("frequency_mhz", "")
        mod = sig.get("modulation", sig.get("topic", "rf"))
        return f"{mod} {freq}MHz".strip()

    @property
    def extra_state_attributes(self):
        return dict(self._hub.last_signal)


class SharkOSRecordedCountSensor(_SharkBaseSensor):
    _attr_name = "Recorded Signals"
    _attr_unique_id = "sharkos_recorded_count"
    _attr_icon = "mdi:database"

    @property
    def native_value(self):
        return len(self._hub.recorded_signals)
