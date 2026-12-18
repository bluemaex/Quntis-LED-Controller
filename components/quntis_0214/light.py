import esphome.codegen as cg
from esphome.components import light
import esphome.config_validation as cv
from esphome.const import CONF_OUTPUT_ID

from . import CONF_QUNTIS_0214_ID, Quntis0214, quntis_0214_ns

DEPENDENCIES = ["quntis_0214"]

Quntis0214Light = quntis_0214_ns.class_("Quntis0214Light", light.LightOutput)

CONFIG_SCHEMA = light.light_schema(Quntis0214Light, light.LightType.RGB).extend(
    {
        cv.GenerateID(CONF_QUNTIS_0214_ID): cv.use_id(Quntis0214),
    }
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_OUTPUT_ID])
    await light.register_light(var, config)
    parent = await cg.get_variable(config[CONF_QUNTIS_0214_ID])
    cg.add(var.set_parent(parent))
    cg.add(parent.set_light(var))
