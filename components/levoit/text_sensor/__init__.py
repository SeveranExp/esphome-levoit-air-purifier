import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import text_sensor
from esphome.const import ENTITY_CATEGORY_DIAGNOSTIC

from .. import CONF_LEVOIT_ID, Levoit

DEPENDENCIES = ["levoit"]

CONF_MCU_VERSION = "mcu_version"
CONF_AIR_QUALITY_TEXT = "air_quality_text"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_LEVOIT_ID): cv.use_id(Levoit),
        cv.Optional(CONF_MCU_VERSION): text_sensor.text_sensor_schema(
            icon="mdi:chip",
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_AIR_QUALITY_TEXT): text_sensor.text_sensor_schema(
            icon="mdi:air-filter",
        ),
    }
)


async def to_code(config):
    parent = await cg.get_variable(config[CONF_LEVOIT_ID])

    if conf := config.get(CONF_MCU_VERSION):
        var = await text_sensor.new_text_sensor(conf)
        cg.add(parent.set_mcu_version_text_sensor(var))

    if conf := config.get(CONF_AIR_QUALITY_TEXT):
        var = await text_sensor.new_text_sensor(conf)
        cg.add(parent.set_air_quality_text_sensor(var))
