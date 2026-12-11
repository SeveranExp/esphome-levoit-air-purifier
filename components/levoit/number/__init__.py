import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import number
from esphome.const import (
    DEVICE_CLASS_DURATION,
    ENTITY_CATEGORY_CONFIG,
    UNIT_MINUTE,
)

from .. import CONF_LEVOIT_ID, Levoit, levoit_ns

DEPENDENCIES = ["levoit"]

CONF_ROOM_SIZE = "room_size"
CONF_TIMER = "timer"
CONF_FAN_SPEED = "fan_speed"

LevoitNumber = levoit_ns.class_("LevoitNumber", number.Number, cg.Component)
LevoitNumberPurpose = levoit_ns.enum("LevoitNumberPurpose", True)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_ROOM_SIZE): number.number_schema(
            LevoitNumber,
            unit_of_measurement="m²",
            icon="mdi:floor-plan",
            entity_category=ENTITY_CATEGORY_CONFIG,
        ).extend(cv.COMPONENT_SCHEMA),
        cv.Optional(CONF_FAN_SPEED): number.number_schema(
            LevoitNumber,
            icon="mdi:fan",
        ).extend(cv.COMPONENT_SCHEMA),
        cv.Optional(CONF_TIMER): number.number_schema(
            LevoitNumber,
            unit_of_measurement=UNIT_MINUTE,
            icon="mdi:timer-outline",
            device_class=DEVICE_CLASS_DURATION,
        ).extend(cv.COMPONENT_SCHEMA),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if conf := config.get(CONF_ROOM_SIZE):
        var = await number.new_number(
            conf,
            parent,
            LevoitNumberPurpose.ROOM_SIZE,
            min_value=10,
            max_value=98,
            step=1,
        )
        await cg.register_component(var, conf)
        cg.add(parent.set_room_size_number(var))

    if conf := config.get(CONF_FAN_SPEED):
        var = await number.new_number(
            conf,
            parent,
            LevoitNumberPurpose.FAN_SPEED,
            min_value=0,
            max_value=4,
            step=1,
        )
        await cg.register_component(var, conf)
        cg.add(parent.set_fan_speed_number(var))

    if conf := config.get(CONF_TIMER):
        var = await number.new_number(
            conf,
            parent,
            LevoitNumberPurpose.TIMER,
            min_value=0,
            max_value=720,
            step=1,
        )
        await cg.register_component(var, conf)
        cg.add(parent.set_timer_number(var))
