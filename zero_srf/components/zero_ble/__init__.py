"""Zero Motorcycles Gen3 (Cypher III) BLE bridge - SR/F, SR/S, SR, DSR/X, S/DS/DSR MY24+.

Hub component. Entities are added via the sensor / binary_sensor / text_sensor platforms
``zero_ble``. Protocol references: Belkaar/ZeroBLE and zerologs.bike (bluetooth-protocol).
"""

from esphome import automation
import esphome.codegen as cg
from esphome.components import ble_client, esp32_ble_tracker
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_TRIGGER_ID

CODEOWNERS = ["@ToBeHH"]
DEPENDENCIES = ["ble_client", "esp32_ble_tracker"]
AUTO_LOAD = ["sensor", "binary_sensor", "text_sensor"]

CONF_ZERO_BLE_ID = "zero_ble_id"
CONF_POLL_INTERVAL = "poll_interval"
CONF_REQUEST_TIMEOUT = "request_timeout"
CONF_INITIAL_CREDITS = "initial_credits"
CONF_CHUNK_DELAY = "chunk_delay"
CONF_SECURITY_LEVEL = "security_level"
CONF_SECURITY_TIMEOUT = "security_timeout"
CONF_SETUP_STEP_TIMEOUT = "setup_step_timeout"
CONF_NAME_PREFIX = "name_prefix"
CONF_BIKE_MAC = "bike_mac"
CONF_LEARN_TIMEOUT = "learn_timeout"
CONF_MASK_SENSITIVE = "mask_sensitive"
CONF_IDLE_RELEASE = "idle_release"
CONF_RECONNECT_HOLDOFF = "reconnect_holdoff"
CONF_GATT_DUMP = "gatt_dump"
CONF_RESTORE_VALUES = "restore_values"
CONF_WRITE_MTU_CHAR = "write_mtu_char"
CONF_ON_PACKET = "on_packet"

zero_ble_ns = cg.esphome_ns.namespace("zero_ble")
ZeroBLE = zero_ble_ns.class_(
    "ZeroBLE",
    cg.Component,
    ble_client.BLEClientNode,
    esp32_ble_tracker.ESPBTDeviceListener,
)
PacketTrigger = zero_ble_ns.class_(
    "PacketTrigger",
    automation.Trigger.template(cg.uint16, cg.std_vector.template(cg.uint8)),
)

# esp_ble_sec_act_t: ESP_BLE_SEC_ENCRYPT=1, _NO_MITM=2, _MITM=3 (0 = skip, test only)
SECURITY_LEVELS = {"none": 0, "encrypt": 1, "no_mitm": 2, "mitm": 3}

ZERO_BLE_COMPONENT_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_ZERO_BLE_ID): cv.use_id(ZeroBLE),
    }
)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(ZeroBLE),
            cv.Optional(
                CONF_POLL_INTERVAL, default="5s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_REQUEST_TIMEOUT, default="4s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_INITIAL_CREDITS, default=32): cv.int_range(
                min=4, max=255
            ),
            cv.Optional(
                CONF_CHUNK_DELAY, default="30ms"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_SECURITY_LEVEL, default="mitm"): cv.enum(
                SECURITY_LEVELS, lower=True
            ),
            cv.Optional(
                CONF_SECURITY_TIMEOUT, default="45s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_SETUP_STEP_TIMEOUT, default="6s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_NAME_PREFIX, default="Zero"): cv.string,
            cv.Optional(CONF_BIKE_MAC): cv.mac_address,
            cv.Optional(
                CONF_LEARN_TIMEOUT, default="5min"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_MASK_SENSITIVE, default=True): cv.boolean,
            cv.Optional(
                CONF_IDLE_RELEASE, default="0s"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(
                CONF_RECONNECT_HOLDOFF, default="10min"
            ): cv.positive_time_period_milliseconds,
            cv.Optional(CONF_GATT_DUMP, default=True): cv.boolean,
            cv.Optional(CONF_RESTORE_VALUES, default=True): cv.boolean,
            cv.Optional(CONF_WRITE_MTU_CHAR, default=False): cv.boolean,
            cv.Optional(CONF_ON_PACKET): automation.validate_automation(
                {
                    cv.GenerateID(CONF_TRIGGER_ID): cv.declare_id(PacketTrigger),
                }
            ),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(ble_client.BLE_CLIENT_SCHEMA)
    .extend(esp32_ble_tracker.ESP_BLE_DEVICE_SCHEMA)
)


async def to_code(config):
    var = await ble_client.new_ble_node_component(config)
    await esp32_ble_tracker.register_ble_device(var, config)

    cg.add(var.set_poll_interval(config[CONF_POLL_INTERVAL]))
    cg.add(var.set_request_timeout(config[CONF_REQUEST_TIMEOUT]))
    cg.add(var.set_initial_credits(config[CONF_INITIAL_CREDITS]))
    cg.add(var.set_chunk_delay(config[CONF_CHUNK_DELAY]))
    cg.add(var.set_security_action(config[CONF_SECURITY_LEVEL]))
    cg.add(var.set_security_timeout(config[CONF_SECURITY_TIMEOUT]))
    cg.add(var.set_setup_step_timeout(config[CONF_SETUP_STEP_TIMEOUT]))
    cg.add(var.set_name_prefix(config[CONF_NAME_PREFIX]))
    if CONF_BIKE_MAC in config:
        cg.add(var.set_fixed_address(config[CONF_BIKE_MAC].as_hex))
    cg.add(var.set_learn_timeout(config[CONF_LEARN_TIMEOUT]))
    cg.add(var.set_mask_sensitive(config[CONF_MASK_SENSITIVE]))
    cg.add(var.set_idle_release(config[CONF_IDLE_RELEASE]))
    cg.add(var.set_reconnect_holdoff(config[CONF_RECONNECT_HOLDOFF]))
    cg.add(var.set_gatt_dump(config[CONF_GATT_DUMP]))
    cg.add(var.set_restore_values(config[CONF_RESTORE_VALUES]))
    cg.add(var.set_write_mtu_char(config[CONF_WRITE_MTU_CHAR]))

    for conf in config.get(CONF_ON_PACKET, []):
        trigger = cg.new_Pvariable(conf[CONF_TRIGGER_ID], var)
        await automation.build_automation(
            trigger,
            [(cg.uint16, "type"), (cg.std_vector.template(cg.uint8), "payload")],
            conf,
        )
