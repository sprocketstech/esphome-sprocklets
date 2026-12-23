import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import sensor
from esphome.const import (
    CONF_HUMIDITY,
    CONF_ID,
    CONF_INTERVAL,
    CONF_MODEL,
    CONF_TEMPERATURE,
    DEVICE_CLASS_HUMIDITY,
    DEVICE_CLASS_TEMPERATURE,
    STATE_CLASS_MEASUREMENT,
    UNIT_CELSIUS,
    UNIT_PERCENT,
)

from .. import sprocklet

sprocklet_dht_ns = sprocklet.sprocklet_ns.namespace("dht01")

MULTI_CONF = True
AUTO_LOAD = ['sensor']
DEPENDENCIES = ['sprocklet']

SprockletDHT = sprocklet_dht_ns.class_("SprockletDHT", cg.Component)

Model = cg.global_ns.enum("GDHT01_TYPE")
MODELS = {
    "DHT22": Model.GDHT01_TYPE_DHT22,  # also AM2302
    "DHT11": Model.GDHT01_TYPE_DHT11,
}

CONFIG_SCHEMA = cv.All(
    cv.Schema({
        cv.GenerateID(): cv.declare_id(SprockletDHT),
        cv.Required(sprocklet.CONF_CONTROLLER_ID): cv.use_id(sprocklet.SprockletController),
        cv.Required(sprocklet.CONF_POSITION): sprocklet.validate_position,
        # The two send their data differently, and the cog can't tell which one is fitted
        cv.Required(CONF_MODEL): cv.enum(MODELS, upper=True),
        # How often the cog reads the sensor
        cv.Optional(CONF_INTERVAL, default="10s"): cv.All(
            cv.positive_time_period_seconds,
            cv.Range(min=cv.TimePeriod(seconds=2), max=cv.TimePeriod(seconds=255)),
        ),
        cv.Optional(CONF_TEMPERATURE): sensor.sensor_schema(
            unit_of_measurement=UNIT_CELSIUS,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_TEMPERATURE,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
        cv.Optional(CONF_HUMIDITY): sensor.sensor_schema(
            unit_of_measurement=UNIT_PERCENT,
            accuracy_decimals=1,
            device_class=DEVICE_CLASS_HUMIDITY,
            state_class=STATE_CLASS_MEASUREMENT,
        ),
    }).extend(cv.COMPONENT_SCHEMA),
    cv.has_at_least_one_key(CONF_TEMPERATURE, CONF_HUMIDITY),
)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID], config[CONF_ID].id, config[sprocklet.CONF_POSITION])
    await cg.register_component(var, config)
    cg.add(var.setModel(config[CONF_MODEL]))
    cg.add(var.setInterval(config[CONF_INTERVAL].total_seconds))
    if CONF_TEMPERATURE in config:
        cg.add(var.setTemperature(await sensor.new_sensor(config[CONF_TEMPERATURE])))
    if CONF_HUMIDITY in config:
        cg.add(var.setHumidity(await sensor.new_sensor(config[CONF_HUMIDITY])))

    paren = await cg.get_variable(config[sprocklet.CONF_CONTROLLER_ID])
    cg.add(paren.register_child(var))
