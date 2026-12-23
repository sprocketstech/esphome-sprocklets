import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import binary_sensor, output, sensor
from esphome.const import (
    CONF_ANALOG,
    CONF_ID,
    CONF_INPUT,
    CONF_OUTPUT,
    CONF_PULLUP,
    DEVICE_CLASS_VOLTAGE,
    STATE_CLASS_MEASUREMENT,
    UNIT_VOLT,
)

from .. import sprocklet

sprocklet_gpio_ns = sprocklet.sprocklet_ns.namespace("gpio01")

MULTI_CONF = True
AUTO_LOAD = ['binary_sensor', 'output', 'sensor']
DEPENDENCIES = ['sprocklet']

CONF_IO1 = 'io1'
CONF_IO2 = 'io2'
CONF_PWM = 'pwm'

SprockletGPIO = sprocklet_gpio_ns.class_("SprockletGPIO", cg.Component)
PwmOutput = sprocklet_gpio_ns.class_("PwmOutput", output.FloatOutput)
DigitalOutput = sprocklet_gpio_ns.class_("DigitalOutput", output.BinaryOutput)

Mode = cg.global_ns.enum("GGPIO01_MODE")

# What a pin can be; exactly one of these per pin
PIN_FUNCTIONS = {
    # A binary sensor, on = high. For a switch to GND, add the filter `invert:`
    cv.Optional(CONF_INPUT): binary_sensor.binary_sensor_schema().extend({
        cv.Optional(CONF_PULLUP, default=True): cv.boolean,
    }),
    # An ESPHome output, on or off
    cv.Optional(CONF_OUTPUT): output.BINARY_OUTPUT_SCHEMA.extend({
        cv.Required(CONF_ID): cv.declare_id(DigitalOutput),
    }),
    # A sensor, in volts
    cv.Optional(CONF_ANALOG): sensor.sensor_schema(
        unit_of_measurement=UNIT_VOLT,
        accuracy_decimals=2,
        device_class=DEVICE_CLASS_VOLTAGE,
        state_class=STATE_CLASS_MEASUREMENT,
    ),
}
# An ESPHome output, 0 to 100 %. The timer of the cog reaches IO1 only.
PWM_FUNCTION = {
    cv.Optional(CONF_PWM): output.FLOAT_OUTPUT_SCHEMA.extend({
        cv.Required(CONF_ID): cv.declare_id(PwmOutput),
    }),
}


def _no_pwm(value):
    if isinstance(value, dict) and CONF_PWM in value:
        raise cv.Invalid("Only io1 has PWM", path=[CONF_PWM])
    return value


CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(SprockletGPIO),
    cv.Required(sprocklet.CONF_CONTROLLER_ID): cv.use_id(sprocklet.SprockletController),
    cv.Required(sprocklet.CONF_POSITION): sprocklet.validate_position,
    cv.Optional(CONF_IO1): cv.All(
        cv.Schema({**PIN_FUNCTIONS, **PWM_FUNCTION}),
        cv.has_exactly_one_key(CONF_INPUT, CONF_OUTPUT, CONF_ANALOG, CONF_PWM),
    ),
    cv.Optional(CONF_IO2): cv.All(
        _no_pwm,
        cv.Schema(PIN_FUNCTIONS),
        cv.has_exactly_one_key(CONF_INPUT, CONF_OUTPUT, CONF_ANALOG),
    ),
}).extend(cv.COMPONENT_SCHEMA)


async def _configure_pin(var, pin, config):
    if CONF_INPUT in config:
        conf = config[CONF_INPUT]
        mode = Mode.GGPIO01_MODE_INPUT_PULLUP if conf[CONF_PULLUP] else Mode.GGPIO01_MODE_INPUT
        cg.add(var.setInput(pin, await binary_sensor.new_binary_sensor(conf)))
    elif CONF_OUTPUT in config:
        mode = Mode.GGPIO01_MODE_OUTPUT
        await output.register_output(cg.new_Pvariable(config[CONF_OUTPUT][CONF_ID], var, pin), config[CONF_OUTPUT])
    elif CONF_PWM in config:
        mode = Mode.GGPIO01_MODE_PWM
        await output.register_output(cg.new_Pvariable(config[CONF_PWM][CONF_ID], var, pin), config[CONF_PWM])
    else:
        mode = Mode.GGPIO01_MODE_ANALOG
        cg.add(var.setAnalog(pin, await sensor.new_sensor(config[CONF_ANALOG])))
    cg.add(var.setMode(pin, mode))


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID], config[CONF_ID].id, config[sprocklet.CONF_POSITION])
    await cg.register_component(var, config)
    for pin, key in enumerate((CONF_IO1, CONF_IO2)):
        if key in config:
            await _configure_pin(var, pin, config[key])

    paren = await cg.get_variable(config[sprocklet.CONF_CONTROLLER_ID])
    cg.add(paren.register_child(var))
