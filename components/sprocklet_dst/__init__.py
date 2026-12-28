import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import button, sensor
from esphome.const import (
    CONF_ADDRESS,
    CONF_ID,
    CONF_INTERVAL,
    CONF_NUMBER,
    DEVICE_CLASS_TEMPERATURE,
    ENTITY_CATEGORY_CONFIG,
    STATE_CLASS_MEASUREMENT,
    UNIT_CELSIUS,
)

from .. import sprocklet

sprocklet_dst_ns = sprocklet.sprocklet_ns.namespace("dst01")

MULTI_CONF = True
AUTO_LOAD = ['button', 'sensor']
DEPENDENCIES = ['sprocklet']

CONF_PROBES = 'probes'
CONF_FORGET = 'forget'
CONF_FORGET_ALL = 'forget_all'

MAX_PROBES = 8
# DS18S20, DS1822, DS18B20: the last byte of the ID
FAMILIES = (0x10, 0x22, 0x28)

SprockletDST = sprocklet_dst_ns.class_("SprockletDST", cg.Component)
ForgetProbeButton = sprocklet_dst_ns.class_("ForgetProbeButton", button.Button)
ForgetAllButton = sprocklet_dst_ns.class_("ForgetAllButton", button.Button)


def _crc8(data):
    crc = 0
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = crc >> 1 ^ (0x8C if crc & 1 else 0)
    return crc


def _probe_id(value):
    """A 1-Wire ID as the log shows it. Its first byte is a checksum over the others."""
    value = cv.hex_uint64_t(value)
    data = int(value).to_bytes(8, "little")
    if _crc8(data[:7]) != data[7]:
        raise cv.Invalid("This is not a valid probe ID: the checksum is wrong. Copy it from the log")
    if data[0] not in FAMILIES:
        raise cv.Invalid("This is not the ID of a DS18B20, DS1822 or DS18S20")
    return value


def _forget_schema(button_class):
    return button.button_schema(
        button_class,
        icon="mdi:thermometer-off",
        entity_category=ENTITY_CATEGORY_CONFIG,
    )


PROBE_SCHEMA = cv.All(
    sensor.sensor_schema(
        unit_of_measurement=UNIT_CELSIUS,
        accuracy_decimals=1,
        device_class=DEVICE_CLASS_TEMPERATURE,
        state_class=STATE_CLASS_MEASUREMENT,
    ).extend({
        # The number the cog gave the probe, in the order they were connected
        cv.Optional(CONF_NUMBER): cv.int_range(min=1, max=MAX_PROBES),
        # Or this very probe, whatever its number
        cv.Optional(CONF_ADDRESS): _probe_id,
        # A button that makes the cog forget the probe, so that its number is free for another one
        cv.Optional(CONF_FORGET): _forget_schema(ForgetProbeButton),
    }),
    cv.has_exactly_one_key(CONF_NUMBER, CONF_ADDRESS),
)


def _no_duplicates(probes):
    for key in (CONF_NUMBER, CONF_ADDRESS):
        seen = set()
        for i, probe in enumerate(probes):
            if key not in probe:
                continue
            if probe[key] in seen:
                raise cv.Invalid(f"Another probe has the same {key}", path=[i, key])
            seen.add(probe[key])
    return probes


CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(SprockletDST),
    cv.Required(sprocklet.CONF_CONTROLLER_ID): cv.use_id(sprocklet.SprockletController),
    cv.Required(sprocklet.CONF_POSITION): sprocklet.validate_position,
    # How often the cog reads the probes
    cv.Optional(CONF_INTERVAL, default="10s"): cv.All(
        cv.positive_time_period_seconds,
        cv.Range(min=cv.TimePeriod(seconds=2), max=cv.TimePeriod(seconds=255)),
    ),
    cv.Required(CONF_PROBES): cv.All(
        cv.ensure_list(PROBE_SCHEMA),
        cv.Length(min=1, max=MAX_PROBES),
        _no_duplicates,
    ),
    # A button that makes the cog forget all probes and number them again
    cv.Optional(CONF_FORGET_ALL): _forget_schema(ForgetAllButton),
}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID], config[CONF_ID].id, config[sprocklet.CONF_POSITION])
    await cg.register_component(var, config)
    cg.add(var.setInterval(config[CONF_INTERVAL].total_seconds))
    for index, probe in enumerate(config[CONF_PROBES]):
        cg.add(var.addProbe(probe.get(CONF_NUMBER, 0), probe.get(CONF_ADDRESS, 0), await sensor.new_sensor(probe)))
        if CONF_FORGET in probe:
            await button.new_button(probe[CONF_FORGET], var, index)
    if CONF_FORGET_ALL in config:
        await button.new_button(config[CONF_FORGET_ALL], var)

    paren = await cg.get_variable(config[sprocklet.CONF_CONTROLLER_ID])
    cg.add(paren.register_child(var))
