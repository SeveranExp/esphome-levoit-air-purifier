import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import (
    CONF_PM_2_5,
    DEVICE_CLASS_AQI,
    DEVICE_CLASS_DURATION,
    DEVICE_CLASS_PM25,
    ENTITY_CATEGORY_DIAGNOSTIC,
    ICON_BLUR,
    ICON_FAN,
    STATE_CLASS_MEASUREMENT,
    STATE_CLASS_TOTAL_INCREASING,
    UNIT_HOUR,
    UNIT_MICROGRAMS_PER_CUBIC_METER,
    UNIT_MINUTE,
    UNIT_PERCENT,
)

from .. import CONF_LEVOIT_ID, Levoit

DEPENDENCIES = ["levoit"]

CONF_AIR_QUALITY = "air_quality"
CONF_FAN_SPEED = "fan_speed"
CONF_TIMER_REMAINING = "timer_remaining"
CONF_FILTER_LIFE = "filter_life"
CONF_FILTER_RUNTIME = "filter_runtime"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_PM_2_5): sensor.sensor_schema(
            unit_of_measurement=UNIT_MICROGRAMS_PER_CUBIC_METER,
            icon=ICON_BLUR,
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_PM25,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_AIR_QUALITY): sensor.sensor_schema(
            icon=ICON_BLUR,
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_AQI,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_FAN_SPEED): sensor.sensor_schema(
            icon=ICON_FAN,
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_TIMER_REMAINING): sensor.sensor_schema(
            unit_of_measurement=UNIT_MINUTE,
            icon="mdi:timer-sand",
            accuracy_decimals=0,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_FILTER_LIFE): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            icon="mdi:air-filter",
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_FILTER_RUNTIME): sensor.sensor_schema(
            unit_of_measurement=UNIT_HOUR,
            icon="mdi:timer-outline",
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_DURATION,
            state_class=STATE_CLASS_TOTAL_INCREASING,
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if conf := config.get(CONF_PM_2_5):
        var = await sensor.new_sensor(conf)
        cg.add(parent.set_pm25_sensor(var))

    if conf := config.get(CONF_AIR_QUALITY):
        var = await sensor.new_sensor(conf)
        cg.add(parent.set_air_quality_sensor(var))

    if conf := config.get(CONF_FAN_SPEED):
        var = await sensor.new_sensor(conf)
        cg.add(parent.set_fan_speed_sensor(var))

    if conf := config.get(CONF_TIMER_REMAINING):
        var = await sensor.new_sensor(conf)
        cg.add(parent.set_timer_remaining_sensor(var))

    if conf := config.get(CONF_FILTER_LIFE):
        var = await sensor.new_sensor(conf)
        cg.add(parent.set_filter_life_sensor(var))

    if conf := config.get(CONF_FILTER_RUNTIME):
        var = await sensor.new_sensor(conf)
        cg.add(parent.set_filter_runtime_sensor(var))
