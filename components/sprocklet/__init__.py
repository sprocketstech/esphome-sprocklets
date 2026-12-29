import esphome.codegen as cg
import esphome.config_validation as cv
import esphome.final_validate as fv
from esphome.components import binary_sensor, esp32, i2c, sensor, text_sensor
from esphome.core import CORE
from esphome.const import (
    CONF_ADDRESS,
    CONF_CHANNELS,
    CONF_I2C_ID,
    CONF_ID,
    CONF_SCL,
    CONF_SDA,
    DEVICE_CLASS_PROBLEM,
    ENTITY_CATEGORY_DIAGNOSTIC,
    STATE_CLASS_MEASUREMENT,
)

AUTO_LOAD = ['binary_sensor', 'sensor', 'text_sensor']
# A controller has one chain, on fixed pins
MULTI_CONF = False

CONF_CONTROLLER_ID = 'controller_id'
CONF_POSITION = 'position'
CONF_BOARD = 'board'
CONF_RESERVED_ADDRESSES = 'reserved_addresses'
CONF_RESET_THRESHOLD = 'reset_threshold'
CONF_FAULT = 'fault'
CONF_UNSTABLE = 'unstable'
CONF_RESETS_LAST_HOUR = 'resets_last_hour'
CONF_FAULT_DETAIL = 'fault_detail'

# Components that declare cogs, and the most cogs a chain can address (0x10 to 0x76)
COG_COMPONENTS = ['sprocklet_led5v', 'sprocklet_ledws', 'sprocklet_gpio', 'sprocklet_dht', 'sprocklet_dst',
                  'sprocklet_relay']
MAX_COGS = 103

# sprocklets_spec/protocol/i2c.md, "Address space"
PROGRAM_ADDRESS = 0x0A
FIRST_COG_ADDRESS = 0x10
LAST_COG_ADDRESS = 0x76
# SDA, SCL and CPGM of each board, as in Board.cpp
CHAIN_PINS = {"esp12": (4, 5, 2), "esp_h2": (10, 11, 12)}

sprocklet_ns = cg.esphome_ns.namespace("sprocklet")
SprockletController = sprocklet_ns.class_("SprockletController", cg.Component, i2c.I2CBus)

SprockletBoardType = sprocklet_ns.enum("SprockletBoardType")
SPROCKLET_BOARD_TYPES = {
    "esp12": SprockletBoardType.SprockletESP12,    # C-ESP-12
    "esp_h2": SprockletBoardType.SprockletESPH2,   # C-ESP-H2
}


def _board_of_target():
    """The controller board made for the chip this is being built for."""
    if CORE.is_esp8266:
        return "esp12"
    if CORE.is_esp32 and esp32.get_esp32_variant() == esp32.VARIANT_ESP32H2:
        return "esp_h2"
    raise cv.Invalid("Sprocklet controllers are C-ESP-12 (esp8266) and C-ESP-H2 (esp32 with variant: esp32h2)")


def _validate_board(value):
    board = _board_of_target()
    value = cv.enum(SPROCKLET_BOARD_TYPES, upper=False)(value)
    if value != board:
        raise cv.Invalid(f"This chip is on the '{board}' controller, not '{value}'")
    return value


def _device_address(value):
    """The address of another I2C device on the chain bus."""
    value = cv.i2c_address(value)
    if value == PROGRAM_ADDRESS:
        raise cv.Invalid(
            f"A device at 0x{PROGRAM_ADDRESS:02X} can't be on the chain bus: cogs get their address there"
        )
    return value


def _addresses_on_bus(full_config, bus):
    """Addresses of the ESPHome devices on this bus, also of those behind a multiplexer on it."""
    buses = {bus.id}
    addresses = set()

    def visit(node):
        if isinstance(node, dict):
            i2c_id = node.get(CONF_I2C_ID)
            if i2c_id is not None and i2c_id.id in buses:
                if isinstance(node.get(CONF_ADDRESS), int):
                    addresses.add(node[CONF_ADDRESS])
                for channel in node.get(CONF_CHANNELS) or []:
                    if isinstance(channel, dict) and "bus_id" in channel:
                        buses.add(channel["bus_id"].id)
            node = node.values()
        elif not isinstance(node, list):
            return
        for child in node:
            visit(child)

    found = 0
    while found != len(buses):  # again when a multiplexer has added buses
        found = len(buses)
        visit(full_config)
    return addresses


def _reserved_addresses(full_config, config):
    """Every address the cogs must not get."""
    return sorted(set(config[CONF_RESERVED_ADDRESSES]) | _addresses_on_bus(full_config, config[CONF_ID]))


# Position in the chain: 0 is the cog plugged into the controller
validate_position = cv.int_range(min=0, max=MAX_COGS - 1)

CONFIG_SCHEMA = cv.All(
    cv.require_esphome_version(2026, 12, 0),
    cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(SprockletController),
        # Follows from the chip
        cv.Optional(CONF_BOARD, default=_board_of_target): _validate_board,
        # Other I2C devices on the chain bus. Those of ESPHome components on this bus are found by themselves.
        cv.Optional(CONF_RESERVED_ADDRESSES, default=[]): cv.ensure_list(_device_address),
        cv.Optional(CONF_RESET_THRESHOLD, default=3): cv.int_range(min=1, max=60),
        cv.Optional(CONF_FAULT): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
        ),
        cv.Optional(CONF_UNSTABLE): binary_sensor.binary_sensor_schema(
            device_class=DEVICE_CLASS_PROBLEM,
        ),
        cv.Optional(CONF_RESETS_LAST_HOUR): sensor.sensor_schema(
            accuracy_decimals=0,
            state_class=STATE_CLASS_MEASUREMENT,
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
        cv.Optional(CONF_FAULT_DETAIL): text_sensor.text_sensor_schema(
            entity_category=ENTITY_CATEGORY_DIAGNOSTIC,
        ),
    }
).extend(cv.COMPONENT_SCHEMA),
)


def _final_validate(config):
    """Positions must be 0, 1, 2... without gaps: a cog behind a missing one can't be addressed."""
    full_config = fv.full_config.get()
    positions = sorted(
        cog[CONF_POSITION]
        for component in COG_COMPONENTS
        for cog in full_config.get(component, [])
        if cog[CONF_CONTROLLER_ID] == config[CONF_ID]
    )
    if positions != list(range(len(positions))):
        raise cv.Invalid(
            "Cog positions must count up from 0 in plug order, without gaps or duplicates. "
            f"Configured: {', '.join(str(p) for p in positions)}"
        )

    reserved = _reserved_addresses(full_config, config)
    for address in reserved:
        _device_address(address)
    taken = sum(FIRST_COG_ADDRESS <= address <= LAST_COG_ADDRESS for address in reserved)
    if len(positions) + taken > MAX_COGS:
        raise cv.Invalid(f"{len(positions)} cogs and {taken} reserved addresses don't fit on one chain")

    board = _board_of_target()
    buses = full_config.get(i2c.DOMAIN, [])
    for bus in buses:
        if {bus.get(CONF_SDA), bus.get(CONF_SCL)} & set(CHAIN_PINS[board]):
            raise cv.Invalid(
                "The i2c: bus uses the pins of the Sprocklet chain. To use devices on the chain, write "
                f"'i2c: []' and set 'i2c_id: {config[CONF_ID]}' on them. For a separate bus, use other pins"
            )
    if CORE.is_esp32 and len(buses) > 1:
        raise cv.Invalid("The ESP32-H2 has two I2C ports and the chain uses one: only one i2c: bus is possible")
    return config


FINAL_VALIDATE_SCHEMA = _final_validate


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID], config[CONF_BOARD])
    await cg.register_component(var, config)
    if CORE.is_esp8266:
        cg.add_library("Wire", None)
    else:
        # Left out of ESPHome builds by default
        esp32.include_builtin_idf_component("esp_driver_i2c")

    if i2c.DOMAIN in CORE.loaded_integrations:
        cg.add_define("USE_SPROCKLET_I2C")
    for address in _reserved_addresses(CORE.config, config):
        cg.add(var.reserve_address(address))

    cg.add(var.set_reset_threshold(config[CONF_RESET_THRESHOLD]))
    if CONF_FAULT in config:
        cg.add(var.set_fault_sensor(await binary_sensor.new_binary_sensor(config[CONF_FAULT])))
    if CONF_UNSTABLE in config:
        cg.add(var.set_unstable_sensor(await binary_sensor.new_binary_sensor(config[CONF_UNSTABLE])))
    if CONF_RESETS_LAST_HOUR in config:
        cg.add(var.set_resets_last_hour_sensor(await sensor.new_sensor(config[CONF_RESETS_LAST_HOUR])))
    if CONF_FAULT_DETAIL in config:
        cg.add(var.set_fault_detail_sensor(await text_sensor.new_text_sensor(config[CONF_FAULT_DETAIL])))
