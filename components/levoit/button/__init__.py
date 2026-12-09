import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import button
from esphome.const import ENTITY_CATEGORY_CONFIG, ICON_RESTART

from .. import CONF_LEVOIT_ID, Levoit, levoit_ns

DEPENDENCIES = ["levoit"]

CONF_FILTER_RESET = "filter_reset"

LevoitButton = levoit_ns.class_("LevoitButton", button.Button, cg.Component)
LevoitButtonPurpose = levoit_ns.enum("LevoitButtonPurpose", True)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_FILTER_RESET): button.button_schema(
            LevoitButton, entity_category=ENTITY_CATEGORY_CONFIG, icon=ICON_RESTART
        ).extend(cv.COMPONENT_SCHEMA),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if conf := config.get(CONF_FILTER_RESET):
        var = await button.new_button(conf, parent, LevoitButtonPurpose.FILTER_RESET)
        await cg.register_component(var, conf)
