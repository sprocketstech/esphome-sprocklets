import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.automation as auto
from esphome.components import light
from esphome.components.const import CONF_CHANNEL_COLORS
from esphome.const import (
    CONF_ID,
    CONF_OUTPUT_ID,
    CONF_NUM_LEDS
)

from .. import sprocklet #CONF_CONTROLLER_ID, #CONF_POSITION, sprocklet_ns, SprockletController
from .. import sprocklet_switch

sprocklet_ledws_ns = sprocklet.sprocklet_ns.namespace("ledws")

MULTI_CONF = True
AUTO_LOAD = ['light', 'sprocklet_switch', 'sensor']
DEPENDENCIES = ['sprocklet']

SprockletLedWS = sprocklet_ledws_ns.class_("SprockletLEDWS", light.AddressableLight)

CONF_SWITCH = 'switch'
CONF_POWER_LIMIT = 'power_limit'
CONF_SPROCKLET_LED_ACTION_KEY = 'switch_action'

SprockletLedWSActions = cg.global_ns.enum("DLEDWS_SW_ACTION")

LEDWS_ACTIONS = {
    "NONE": SprockletLedWSActions.DLEDWS_ACTION_NONE,
    "TOGGLE": SprockletLedWSActions.DLEDWS_ACTION_TOGGLE_LED,
    "TURNON": SprockletLedWSActions.DLEDWS_ACTION_LED_ON,
    "TURNOFF": SprockletLedWSActions.DLEDWS_ACTION_LED_OFF,
}


# Limits of the cog firmware (sprocklets_spec/hardware/drivers.md)
MAX_LEDS_RGB = 70
MAX_LEDS_RGBW = 50
POWER_LIMIT_OFF = 65535


def validate_power_limit(value):
    """Strip current budget in mA, or "unlimited" for a strip with its own power supply."""
    if isinstance(value, str) and value.lower() == "unlimited":
        return POWER_LIMIT_OFF
    return cv.int_range(min=0, max=1800)(value)


def _validate_num_leds(config):
    most = MAX_LEDS_RGBW if "W" in config[CONF_CHANNEL_COLORS] else MAX_LEDS_RGB
    if config[CONF_NUM_LEDS] > most:
        raise cv.Invalid(
            f"A G-LED-WS drives at most {MAX_LEDS_RGB} RGB or {MAX_LEDS_RGBW} RGBW LEDs",
            path=[CONF_NUM_LEDS],
        )
    return config


## Schema
CONFIG_SCHEMA = cv.All(
    light.ADDRESSABLE_LIGHT_SCHEMA.extend({
        cv.GenerateID(CONF_OUTPUT_ID): cv.declare_id(SprockletLedWS),
        cv.Required(sprocklet.CONF_CONTROLLER_ID): cv.use_id(sprocklet.SprockletController),
        cv.Required(sprocklet.CONF_POSITION): sprocklet.validate_position,
        cv.Required(CONF_NUM_LEDS): cv.positive_not_null_int,
        # Order in which the strip expects the colours; include W for an RGBW strip
        cv.Optional(CONF_CHANNEL_COLORS, default='GRB'): light.validate_channel_colors,
        cv.Optional(CONF_POWER_LIMIT, default=1500): validate_power_limit,
        cv.Optional(CONF_SPROCKLET_LED_ACTION_KEY, default='none'): cv.enum(
            LEDWS_ACTIONS, upper=True, space="_"
        ),
        cv.Optional(CONF_SWITCH): sprocklet_switch.SPROCKLET_SWITCH_SCHEMA,
    }).extend(cv.COMPONENT_SCHEMA),
    _validate_num_leds,
)

async def to_code(config):
    var = cg.new_Pvariable(
        config[CONF_OUTPUT_ID],
        config[CONF_ID].id,
        config[sprocklet.CONF_POSITION],
        config[CONF_NUM_LEDS],
        light.channel_colors_struct(config[CONF_CHANNEL_COLORS]),
    )
    cg.add(var.setPowerLimit(config[CONF_POWER_LIMIT]))
    cg.add(var.setAction(config[CONF_SPROCKLET_LED_ACTION_KEY]))

    await cg.register_component(var, config)
    await light.register_light(var, config)

    if CONF_SWITCH in config:
        switch = cg.new_Pvariable(config[CONF_SWITCH][CONF_ID])
        await sprocklet_switch.configure(switch, config[CONF_SWITCH])
        cg.add(var.setSwitch(switch))

    paren = await cg.get_variable(config[sprocklet.CONF_CONTROLLER_ID])
    cg.add(paren.register_child(var))
