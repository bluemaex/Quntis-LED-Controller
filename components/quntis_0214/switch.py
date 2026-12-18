import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv

from . import CONF_QUNTIS_0214_ID, Quntis0214, quntis_0214_ns

DEPENDENCIES = ["quntis_0214"]

Quntis0214Backlight = quntis_0214_ns.class_(
    "Quntis0214Backlight", switch.Switch, cg.Component
)

CONFIG_SCHEMA = (
    switch.switch_schema(
        Quntis0214Backlight,
        icon="mdi:led-strip-variant",
        default_restore_mode="RESTORE_DEFAULT_OFF",
    )
    .extend({cv.GenerateID(CONF_QUNTIS_0214_ID): cv.use_id(Quntis0214)})
    .extend(cv.COMPONENT_SCHEMA)
)


async def to_code(config):
    var = await switch.new_switch(config)
    await cg.register_component(var, config)
    parent = await cg.get_variable(config[CONF_QUNTIS_0214_ID])
    cg.add(var.set_parent(parent))
    cg.add(parent.set_backlight(var))
