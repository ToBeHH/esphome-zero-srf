import esphome.codegen as cg
from esphome.components import text_sensor
import esphome.config_validation as cv

from . import CONF_ZERO_BLE_ID, ZERO_BLE_COMPONENT_SCHEMA

DEPENDENCIES = ["zero_ble"]

DIAG = "diagnostic"

TEXT_SENSORS = {
    "link_state": text_sensor.text_sensor_schema(icon="mdi:bluetooth-settings"),
    "last_event": text_sensor.text_sensor_schema(icon="mdi:message-text-clock", entity_category=DIAG),
    "vin": text_sensor.text_sensor_schema(icon="mdi:card-text", entity_category=DIAG),
    "model": text_sensor.text_sensor_schema(icon="mdi:motorbike-electric", entity_category=DIAG),
    "protocol_version": text_sensor.text_sensor_schema(icon="mdi:information-outline", entity_category=DIAG),
    "bike_address": text_sensor.text_sensor_schema(icon="mdi:bluetooth", entity_category=DIAG),
    "last_packet": text_sensor.text_sensor_schema(icon="mdi:code-brackets", entity_category=DIAG),
    "packet_stats": text_sensor.text_sensor_schema(icon="mdi:chart-bar", entity_category=DIAG),
    "charge_config": text_sensor.text_sensor_schema(icon="mdi:ev-station", entity_category=DIAG),
}

CONFIG_SCHEMA = ZERO_BLE_COMPONENT_SCHEMA.extend(
    {cv.Optional(key): schema for key, schema in TEXT_SENSORS.items()}
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_ZERO_BLE_ID])
    sensors = text_sensor.sub_text_sensors(config)
    for key in TEXT_SENSORS:
        await sensors(key, getattr(hub, f"set_{key}_text_sensor"))
