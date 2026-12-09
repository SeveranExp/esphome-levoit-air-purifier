import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import select
from esphome.const import ENTITY_CATEGORY_CONFIG, ICON_FAN

from .. import CONF_LEVOIT_ID, Levoit, levoit_ns

DEPENDENCIES = ["levoit"]

CONF_FAN_MODE = "fan_mode"
CONF_AUTO_MODE = "auto_mode"

LevoitSelect = levoit_ns.class_("LevoitSelect", select.Select, cg.Component)
LevoitSelectPurpose = levoit_ns.enum("LevoitSelectPurpose", True)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_FAN_MODE): select.select_schema(
            LevoitSelect, icon=ICON_FAN
        ).extend(cv.COMPONENT_SCHEMA),
        cv.Optional(CONF_AUTO_MODE): select.select_schema(
            LevoitSelect, entity_category=ENTITY_CATEGORY_CONFIG, icon="mdi:fan-auto"
        ).extend(cv.COMPONENT_SCHEMA),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if conf := config.get(CONF_FAN_MODE):
        var = await select.new_select(
            conf,
            parent,
            LevoitSelectPurpose.FAN_MODE,
            options=["Manual", "Sleep", "Auto"],
        )
        await cg.register_component(var, conf)
        cg.add(parent.set_fan_mode_select(var))

    if conf := config.get(CONF_AUTO_MODE):
        var = await select.new_select(
            conf,
            parent,
            LevoitSelectPurpose.AUTO_MODE,
            options=["Default", "Quiet", "Efficient"],
        )
        await cg.register_component(var, conf)
        cg.add(parent.set_auto_mode_select(var))
