import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor
from esphome.const import (
    DEVICE_CLASS_CONNECTIVITY,
    DEVICE_CLASS_LIGHT,
    DEVICE_CLASS_PROBLEM,
    DEVICE_CLASS_RUNNING,
    ENTITY_CATEGORY_DIAGNOSTIC,
)

from .. import CONF_LEVOIT_ID, Levoit

DEPENDENCIES = ["levoit"]

CONF_PM25_SENSOR_ACTIVE = "pm25_sensor_active"
CONF_PM25_SENSOR_ERROR = "pm25_sensor_error"
CONF_FILTER_LOW = "filter_low"
CONF_FILTER_LED = "filter_led"
CONF_DISPLAY_LIT = "display_lit"
CONF_MCU_CONNECTED = "mcu_connected"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_PM25_SENSOR_ACTIVE): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_RUNNING,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_PM25_SENSOR_ERROR): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_FILTER_LOW): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_FILTER_LED): binary_sensor.binary_sensor_schema(
            icon="mdi:led-on",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_DISPLAY_LIT): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_LIGHT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_MCU_CONNECTED): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_CONNECTIVITY,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if conf := config.get(CONF_PM25_SENSOR_ACTIVE):
        var = await binary_sensor.new_binary_sensor(conf)
        cg.add(parent.set_pm25_sensor_active_binary_sensor(var))

    if conf := config.get(CONF_PM25_SENSOR_ERROR):
        var = await binary_sensor.new_binary_sensor(conf)
        cg.add(parent.set_pm25_sensor_error_binary_sensor(var))

    if conf := config.get(CONF_FILTER_LOW):
        var = await binary_sensor.new_binary_sensor(conf)
        cg.add(parent.set_filter_low_binary_sensor(var))

    if conf := config.get(CONF_FILTER_LED):
        var = await binary_sensor.new_binary_sensor(conf)
        cg.add(parent.set_filter_led_binary_sensor(var))

    if conf := config.get(CONF_DISPLAY_LIT):
        var = await binary_sensor.new_binary_sensor(conf)
        cg.add(parent.set_display_lit_binary_sensor(var))

    if conf := config.get(CONF_MCU_CONNECTED):
        var = await binary_sensor.new_binary_sensor(conf)
        cg.add(parent.set_mcu_connected_binary_sensor(var))
