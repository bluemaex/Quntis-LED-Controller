import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components import spi
from esphome.const import CONF_ADDRESS, CONF_CHANNEL, CONF_ID

DEPENDENCIES = ["spi"]
MULTI_CONF = True

quntis_0214_ns = cg.esphome_ns.namespace("quntis_0214")
Quntis0214 = quntis_0214_ns.class_("Quntis0214", cg.Component, spi.SPIDevice)

CONF_QUNTIS_0214_ID = "quntis_0214_id"
CONF_CE_PIN = "ce_pin"
CONF_REMOTE_ID = "remote_id"
CONF_REPEATS = "repeats"


def _bytes(length):
    return cv.All(cv.ensure_list(cv.hex_uint8_t), cv.Length(min=length, max=length))


CONFIG_SCHEMA = (
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(Quntis0214),
            cv.Required(CONF_CE_PIN): pins.gpio_output_pin_schema,
            cv.Optional(CONF_CHANNEL, default=80): cv.int_range(min=0, max=125),
            # Each remote has its own address and id. Leave both out at first: the
            # component then logs the values of every remote it hears.
            cv.Inclusive(CONF_ADDRESS, "remote"): _bytes(5),
            cv.Inclusive(CONF_REMOTE_ID, "remote"): _bytes(4),
            cv.Optional(CONF_REPEATS, default=20): cv.int_range(min=1, max=100),
        }
    )
    .extend(cv.COMPONENT_SCHEMA)
    .extend(spi.spi_device_schema(cs_pin_required=True))
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await spi.register_spi_device(var, config)
    ce = await cg.gpio_pin_expression(config[CONF_CE_PIN])
    cg.add(var.set_ce_pin(ce))
    cg.add(var.set_channel(config[CONF_CHANNEL]))
    if CONF_ADDRESS in config:
        cg.add(var.set_address(*config[CONF_ADDRESS]))
        cg.add(var.set_remote_id(*config[CONF_REMOTE_ID]))
    cg.add(var.set_repeats(config[CONF_REPEATS]))
