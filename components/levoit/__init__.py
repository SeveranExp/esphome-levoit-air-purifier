import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import uart
from esphome.const import CONF_ID

DEPENDENCIES = ["uart"]

CONF_LEVOIT_ID = "levoit_id"
CONF_LEVOIT_MODEL = "model"
CONF_COMMAND_DELAY = "command_delay"
CONF_COMMAND_TIMEOUT = "command_timeout"
CONF_STATUS_POLL_SECONDS = "status_poll_seconds"
CONF_PM25_HOLD_ON_STANDBY = "pm25_hold_on_standby"
CONF_FILTER_MIN_LIFETIME_HOURS = "filter_min_lifetime_hours"
CONF_FILTER_MAX_LIFETIME_HOURS = "filter_max_lifetime_hours"
CONF_FILTER_INITIAL_RUNTIME_HOURS = "filter_initial_runtime_hours"
CONF_ALLOW_PANEL_FILTER_RESET = "allow_panel_filter_reset"

VALID_MODELS = ["core400s"]

levoit_ns = cg.esphome_ns.namespace("levoit")
Levoit = levoit_ns.class_("Levoit", cg.Component, uart.UARTDevice)

CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(Levoit),
            cv.Optional(CONF_LEVOIT_MODEL, default="core400s"): cv.All(
                cv.string, cv.one_of(*VALID_MODELS, lower=True)
            ),
            cv.Optional(CONF_COMMAND_DELAY, default=100): cv.positive_int,
            cv.Optional(CONF_COMMAND_TIMEOUT, default=250): cv.positive_int,
            cv.Optional(CONF_STATUS_POLL_SECONDS, default=0): cv.positive_int,
            cv.Optional(CONF_PM25_HOLD_ON_STANDBY, default=True): cv.boolean,
            cv.Optional(CONF_FILTER_MIN_LIFETIME_HOURS, default=4380): cv.int_range(
                min=100, max=20000
            ),
            cv.Optional(CONF_FILTER_MAX_LIFETIME_HOURS, default=8760): cv.int_range(
                min=100, max=20000
            ),
            cv.Optional(CONF_FILTER_INITIAL_RUNTIME_HOURS, default=0): cv.int_range(
                min=0, max=20000
            ),
            cv.Optional(CONF_ALLOW_PANEL_FILTER_RESET, default=True): cv.boolean,
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(uart.UART_DEVICE_SCHEMA)
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)

    cg.add(var.set_command_delay(config[CONF_COMMAND_DELAY]))
    cg.add(var.set_command_timeout(config[CONF_COMMAND_TIMEOUT]))
    cg.add(var.set_status_poll_seconds(config[CONF_STATUS_POLL_SECONDS]))
    cg.add(var.set_pm25_hold_on_standby(config[CONF_PM25_HOLD_ON_STANDBY]))
    cg.add(var.set_filter_min_lifetime_hours(config[CONF_FILTER_MIN_LIFETIME_HOURS]))
    cg.add(var.set_filter_max_lifetime_hours(config[CONF_FILTER_MAX_LIFETIME_HOURS]))
    cg.add(
        var.set_filter_initial_runtime_hours(config[CONF_FILTER_INITIAL_RUNTIME_HOURS])
    )
    cg.add(var.set_allow_panel_filter_reset(config[CONF_ALLOW_PANEL_FILTER_RESET]))
