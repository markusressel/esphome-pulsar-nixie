import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.components.esp32 import add_idf_sdkconfig_option, include_builtin_idf_component
from esphome.const import CONF_CLOCK_PIN, CONF_DATA_PIN, CONF_ID, CONF_INVERTED, CONF_MODE, CONF_NUMBER, CONF_OUTPUT
from esphome.core import CoroPriority, coroutine_with_priority

DEPENDENCIES = ["esp32"]

CONF_LATCH_PIN = "latch_pin"
CONF_LOW_PINS = "low_pins"

nixie_tubes_ns = cg.esphome_ns.namespace("nixie_tubes")
NixieTubes = nixie_tubes_ns.class_("NixieTubes", cg.Component)


def _plain_output_pin(value):
    """The driver only uses the number of the pin. Refuse the options that it would ignore."""
    pin = pins.internal_gpio_output_pin_schema(value)
    if pin[CONF_INVERTED]:
        raise cv.Invalid("The pins of the tubes can't be inverted", path=[CONF_INVERTED])
    for mode, enabled in pin[CONF_MODE].items():
        if enabled != (mode == CONF_OUTPUT):
            raise cv.Invalid("The pins of the tubes are plain outputs", path=[CONF_MODE, mode])
    return pin


CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(NixieTubes),
        cv.Required(CONF_DATA_PIN): _plain_output_pin,
        cv.Required(CONF_CLOCK_PIN): _plain_output_pin,
        cv.Required(CONF_LATCH_PIN): _plain_output_pin,
        cv.Optional(CONF_LOW_PINS, default=[]): cv.ensure_list(_plain_output_pin),
    }
).extend(cv.COMPONENT_SCHEMA)


# Before the safe mode (APPLICATION), which skips every later component: the tubes must be cleared there as well
@coroutine_with_priority(CoroPriority.STATUS)
async def to_code(config):
    include_builtin_idf_component("esp_driver_gptimer")
    # The interrupt goes on while the flash is written, e.g. for a setting. Otherwise one tube would stay lit meanwhile.
    for option in ("GPTIMER_ISR_CACHE_SAFE", "GPTIMER_CTRL_FUNC_IN_IRAM", "GPIO_CTRL_FUNC_IN_IRAM"):
        add_idf_sdkconfig_option(f"CONFIG_{option}", True)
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
