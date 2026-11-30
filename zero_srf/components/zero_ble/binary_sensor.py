import esphome.codegen as cg
from esphome.components import binary_sensor
import esphome.config_validation as cv

from . import CONF_ZERO_BLE_ID, ZERO_BLE_COMPONENT_SCHEMA

DEPENDENCIES = ["zero_ble"]

BINARY_SENSORS = {
    "connected": binary_sensor.binary_sensor_schema(
        device_class="connectivity", icon="mdi:bluetooth-connect"
    ),
    "charging": binary_sensor.binary_sensor_schema(device_class="battery_charging"),
    "plugged_in": binary_sensor.binary_sensor_schema(device_class="plug"),
    "ready": binary_sensor.binary_sensor_schema(icon="mdi:motorbike-electric"),
    "passkey_pending": binary_sensor.binary_sensor_schema(
        icon="mdi:form-textbox-password", entity_category="diagnostic"
    ),
    "bonded": binary_sensor.binary_sensor_schema(
        icon="mdi:link-lock", entity_category="diagnostic"
    ),
}

CONFIG_SCHEMA = ZERO_BLE_COMPONENT_SCHEMA.extend(
    {cv.Optional(key): schema for key, schema in BINARY_SENSORS.items()}
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_ZERO_BLE_ID])
    sensors = binary_sensor.sub_binary_sensors(config)
    for key in BINARY_SENSORS:
        await sensors(key, getattr(hub, f"set_{key}_binary_sensor"))
