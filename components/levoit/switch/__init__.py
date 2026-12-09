import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import switch
from esphome.const import (
    CONF_POWER,
    ENTITY_CATEGORY_CONFIG,
    ICON_BRIGHTNESS_5,
    ICON_POWER,
    ICON_SECURITY,
)

from .. import CONF_LEVOIT_ID, Levoit, levoit_ns

DEPENDENCIES = ["levoit"]

CONF_DISPLAY_LOCK = "display_lock"
CONF_DISPLAY_ON = "display_on"

LevoitSwitch = levoit_ns.class_("LevoitSwitch", switch.Switch, cg.Component)
LevoitSwitchPurpose = levoit_ns.enum("LevoitSwitchPurpose", True)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_POWER): switch.switch_schema(
            LevoitSwitch, icon=ICON_POWER
        ).extend(cv.COMPONENT_SCHEMA),
        cv.Optional(CONF_DISPLAY_ON): switch.switch_schema(
            LevoitSwitch, entity_category=ENTITY_CATEGORY_CONFIG, icon=ICON_BRIGHTNESS_5
        ).extend(cv.COMPONENT_SCHEMA),
        cv.Optional(CONF_DISPLAY_LOCK): switch.switch_schema(
            LevoitSwitch, entity_category=ENTITY_CATEGORY_CONFIG, icon=ICON_SECURITY
        ).extend(cv.COMPONENT_SCHEMA),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if conf := config.get(CONF_POWER):
        var = await switch.new_switch(conf, parent, LevoitSwitchPurpose.POWER)
        await cg.register_component(var, conf)
        cg.add(parent.set_power_switch(var))

    if conf := config.get(CONF_DISPLAY_ON):
        var = await switch.new_switch(conf, parent, LevoitSwitchPurpose.DISPLAY_ON)
        await cg.register_component(var, conf)
        cg.add(parent.set_display_on_switch(var))

    if conf := config.get(CONF_DISPLAY_LOCK):
        var = await switch.new_switch(conf, parent, LevoitSwitchPurpose.DISPLAY_LOCK)
        await cg.register_component(var, conf)
        cg.add(parent.set_display_lock_switch(var))
