from __future__ import annotations

from homeassistant.components.switch import SwitchEntity
from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant, callback
from homeassistant.helpers.device_registry import DeviceInfo
from homeassistant.helpers.dispatcher import async_dispatcher_connect
from homeassistant.helpers.entity_platform import AddEntitiesCallback

from . import SharkOSHub
from .const import DOMAIN, SIGNAL_UPDATE


async def async_setup_entry(
    hass: HomeAssistant, entry: ConfigEntry, async_add_entities: AddEntitiesCallback
) -> None:
    hub: SharkOSHub = hass.data[DOMAIN][entry.entry_id]
    async_add_entities([SharkOSBleEmulatorSwitch(hub)])


class SharkOSBleEmulatorSwitch(SwitchEntity):
    _attr_has_entity_name = True
    _attr_name = "BLE Spoof Emulator"
    _attr_unique_id = "sharkos_ble_emulator"
    _attr_icon = "mdi:bluetooth-transfer"

    def __init__(self, hub: SharkOSHub) -> None:
        self._hub = hub
        self._attr_device_info = DeviceInfo(
            identifiers={(DOMAIN, "sharkos_esp32s3")},
            name="SharkOS RF Multi-Tool",
            manufacturer="SharkOS",
            model="ESP32-S3 N16R8 (CC1101x2 + LLCC68 + PN532)",
        )

    async def async_added_to_hass(self) -> None:
        self.async_on_remove(
            async_dispatcher_connect(self.hass, SIGNAL_UPDATE, self._on_update)
        )

    @callback
    def _on_update(self) -> None:
        self.async_write_ha_state()

    @property
    def is_on(self) -> bool:
        return self._hub.ble_emulating

    async def async_turn_on(self, **kwargs) -> None:
        await self._hub.async_send_command("ble.emulate.start", {"name": "SharkBeacon", "spoof_mac": False})

    async def async_turn_off(self, **kwargs) -> None:
        await self._hub.async_send_command("ble.emulate.stop")
