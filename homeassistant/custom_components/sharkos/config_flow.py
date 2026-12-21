from __future__ import annotations

import voluptuous as vol
from homeassistant import config_entries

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
)


class SharkOSConfigFlow(config_entries.ConfigFlow, domain=DOMAIN):
    """Handle a config flow for SharkOS."""

    VERSION = 1

    async def async_step_user(self, user_input=None):
        if user_input is not None:
            await self.async_set_unique_id("sharkos_rf_controller")
            self._abort_if_unique_id_configured()
            return self.async_create_entry(
                title=f"SharkOS ({user_input[CONF_MODE].upper()})",
                data=user_input,
            )

        schema = vol.Schema(
            {
                vol.Required(CONF_MODE, default=MODE_MQTT): vol.In([MODE_MQTT, MODE_TCP]),
                vol.Optional(CONF_MQTT_TOPIC_PREFIX, default=DEFAULT_MQTT_PREFIX): str,
                vol.Optional(CONF_HOST, default=DEFAULT_HOST): str,
                vol.Optional(CONF_PORT, default=DEFAULT_PORT): int,
            }
        )
        return self.async_show_form(step_id="user", data_schema=schema)
