import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components.esp32 import include_builtin_idf_component
from esphome.const import CONF_CLOCK_PIN, CONF_DATA_PIN, CONF_ID, CONF_NUMBER
from esphome.core import CoroPriority, coroutine_with_priority

DEPENDENCIES = ["esp32"]

CONF_LATCH_PIN = "latch_pin"
CONF_LOW_PINS = "low_pins"

nixie_tubes_ns = cg.esphome_ns.namespace("nixie_tubes")
NixieTubes = nixie_tubes_ns.class_("NixieTubes", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(NixieTubes),
        cv.Required(CONF_DATA_PIN): pins.internal_gpio_output_pin_schema,
        cv.Required(CONF_CLOCK_PIN): pins.internal_gpio_output_pin_schema,
        cv.Required(CONF_LATCH_PIN): pins.internal_gpio_output_pin_schema,
        cv.Optional(CONF_LOW_PINS, default=[]): cv.ensure_list(pins.internal_gpio_output_pin_schema),
    }
).extend(cv.COMPONENT_SCHEMA)


# Before the safe mode (APPLICATION), which skips every later component: the tubes must be cleared there as well
@coroutine_with_priority(CoroPriority.STATUS)
async def to_code(config):
    include_builtin_idf_component("esp_driver_gptimer")
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(
        var.set_pins(
            config[CONF_DATA_PIN][CONF_NUMBER],
            config[CONF_CLOCK_PIN][CONF_NUMBER],
            config[CONF_LATCH_PIN][CONF_NUMBER],
        )
    )
    for pin in config[CONF_LOW_PINS]:
        cg.add(var.add_low_pin(pin[CONF_NUMBER]))
