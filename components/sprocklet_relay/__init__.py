import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import button, switch
from esphome.const import CONF_DURATION, CONF_ID, CONF_INTERLOCK, CONF_SWITCH

from .. import sprocklet

sprocklet_relay_ns = sprocklet.sprocklet_ns.namespace("rly01")

MULTI_CONF = True
AUTO_LOAD = ['button', 'switch']
DEPENDENCIES = ['sprocklet']

CONF_RELAY1 = 'relay1'
CONF_RELAY2 = 'relay2'
CONF_PULSE = 'pulse'
CONF_HOST_TIMEOUT = 'host_timeout'

SprockletRelay = sprocklet_relay_ns.class_("SprockletRelay", cg.Component)
RelaySwitch = sprocklet_relay_ns.class_("RelaySwitch", switch.Switch)
PulseButton = sprocklet_relay_ns.class_("PulseButton", button.Button)


def _tenths(value):
    """A time the cog can count: 0.1 s to 25.5 s in steps of 0.1 s."""
    value = cv.positive_time_period_milliseconds(value)
    ms = value.total_milliseconds
    if not 100 <= ms <= 25500 or ms % 100:
        raise cv.Invalid("Must be 100ms to 25.5s, in steps of 100ms")
    return value


def _to_tenths(value):
    return int(value.total_milliseconds) // 100


# What a relay is in Home Assistant; exactly one of these per relay
RELAY_SCHEMA = cv.All(
    cv.Schema({
        cv.Optional(CONF_SWITCH): switch.switch_schema(RelaySwitch, default_restore_mode="ALWAYS_OFF"),
        # A button that switches the relay on for a moment. The cog does the timing.
        cv.Optional(CONF_PULSE): button.button_schema(PulseButton).extend({
            cv.Optional(CONF_DURATION, default="500ms"): _tenths,
        }),
    }),
    cv.has_exactly_one_key(CONF_SWITCH, CONF_PULSE),
)

CONFIG_SCHEMA = cv.All(
    cv.Schema({
        cv.GenerateID(): cv.declare_id(SprockletRelay),
        cv.Required(sprocklet.CONF_CONTROLLER_ID): cv.use_id(sprocklet.SprockletController),
        cv.Required(sprocklet.CONF_POSITION): sprocklet.validate_position,
        # Never both on; the other one waits this long after the first goes off
        cv.Optional(CONF_INTERLOCK): _tenths,
        # The cog switches both off if it hears nothing from the controller for this long
        cv.Optional(CONF_HOST_TIMEOUT): cv.All(
            cv.positive_time_period_seconds,
            cv.Range(min=cv.TimePeriod(seconds=5), max=cv.TimePeriod(seconds=255)),
        ),
        cv.Optional(CONF_RELAY1): RELAY_SCHEMA,
        cv.Optional(CONF_RELAY2): RELAY_SCHEMA,
    }).extend(cv.COMPONENT_SCHEMA),
    cv.has_at_least_one_key(CONF_RELAY1, CONF_RELAY2),
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID], config[CONF_ID].id, config[sprocklet.CONF_POSITION])
    await cg.register_component(var, config)
    if CONF_INTERLOCK in config:
        cg.add(var.setInterlock(_to_tenths(config[CONF_INTERLOCK])))
    if CONF_HOST_TIMEOUT in config:
        cg.add(var.setHostTimeout(int(config[CONF_HOST_TIMEOUT].total_seconds)))
    for index, key in enumerate((CONF_RELAY1, CONF_RELAY2)):
        relay = config.get(key, {})
        if CONF_SWITCH in relay:
            cg.add(var.setSwitch(index, await switch.new_switch(relay[CONF_SWITCH], var, index)))
        if CONF_PULSE in relay:
            await button.new_button(relay[CONF_PULSE], var, index, _to_tenths(relay[CONF_PULSE][CONF_DURATION]))

    paren = await cg.get_variable(config[sprocklet.CONF_CONTROLLER_ID])
    cg.add(paren.register_child(var))
