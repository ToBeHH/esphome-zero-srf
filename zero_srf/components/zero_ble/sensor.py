import esphome.codegen as cg
from esphome.components import sensor
import esphome.config_validation as cv

from . import CONF_ZERO_BLE_ID, ZERO_BLE_COMPONENT_SCHEMA

DEPENDENCIES = ["zero_ble"]

DIAG = "diagnostic"
MEAS = "measurement"


def _s(unit=cv.UNDEFINED, dec=0, dc=cv.UNDEFINED, sc=MEAS, icon=cv.UNDEFINED, cat=cv.UNDEFINED):
    return sensor.sensor_schema(
        unit_of_measurement=unit,
        accuracy_decimals=dec,
        device_class=dc,
        state_class=sc,
        icon=icon,
        entity_category=cat,
    )


# key -> schema (key is also the C++ setter prefix: set_<key>_sensor)
SENSORS = {
    "state_of_charge": _s("%", 0, "battery"),
    "charge_power": _s("W", 0, "power"),
    # whole kW as sent by the bike, negative while charging
    "battery_power": _s("kW", 0, "power"),
    "charge_time_remaining": _s("min", 0, "duration", icon="mdi:timer-sand"),
    "odometer": _s("km", 1, "distance", "total_increasing", "mdi:counter"),
    "speed": _s("km/h", 1, "speed"),
    "lean_angle": _s("°", 1, icon="mdi:angle-acute"),
    "charge_target": _s("%", 0, icon="mdi:battery-arrow-up"),
    # estimated like the Zero app: SoC x fixed factors (type 23) x the range_* selects
    "range": _s("km", 0, "distance", icon="mdi:map-marker-distance"),
    # raw values, scale not verified
    "energy_consumed_raw": _s(dec=0, icon="mdi:lightning-bolt", cat=DIAG),
    "consumption_raw": _s(dec=0, icon="mdi:gauge", cat=DIAG),
    "torque_raw": _s(dec=0, icon="mdi:engine", cat=DIAG),
    "regen_raw": _s(dec=0, icon="mdi:recycle", cat=DIAG),
    "regen_brake_raw": _s(dec=0, icon="mdi:car-brake-alert", cat=DIAG),
    "latitude": _s("°", 6, sc=cv.UNDEFINED, icon="mdi:latitude", cat=DIAG),
    "longitude": _s("°", 6, sc=cv.UNDEFINED, icon="mdi:longitude", cat=DIAG),
    # diagnostics
    "rssi": _s("dBm", 0, "signal_strength", cat=DIAG),
    "frames_ok": _s(dec=0, sc="total_increasing", icon="mdi:check-network", cat=DIAG),
    "crc_errors": _s(dec=0, sc="total_increasing", icon="mdi:alert-network", cat=DIAG),
    "resyncs": _s(dec=0, sc="total_increasing", icon="mdi:sync-alert", cat=DIAG),
    "remote_credits": _s(dec=0, icon="mdi:upload-network", cat=DIAG),
    "local_credits": _s(dec=0, icon="mdi:download-network", cat=DIAG),
    "last_packet_age": _s("s", 0, "duration", icon="mdi:timer-outline", cat=DIAG),
    "connection_count": _s(dec=0, sc="total_increasing", icon="mdi:bluetooth-connect", cat=DIAG),
    "bond_count": _s(dec=0, icon="mdi:link-variant", cat=DIAG),
}

CONFIG_SCHEMA = ZERO_BLE_COMPONENT_SCHEMA.extend(
    {cv.Optional(key): schema for key, schema in SENSORS.items()}
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_ZERO_BLE_ID])
    sensors = sensor.sub_sensors(config)
    for key in SENSORS:
        await sensors(key, getattr(hub, f"set_{key}_sensor"))
