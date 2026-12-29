# esphome-sprocklets

ESPHome external components for a chain of Sprocklets on a `C-ESP-12` or `C-ESP-12P` (ESP8266, `d1_mini`) or `C-ESP-H2` (ESP32-H2) controller.
Needs ESPHome 2026.12.0 or later; tested with 2026.12.1.

| Component | Cog |
|-----------|-----|
| `sprocklet` | The controller: addresses the cogs, watches them, brings them back after a reset, reports faults |
| `sprocklet_led5v` | `G-LED-5V` |
| `sprocklet_ledws` | `G-LED-WS` |
| `sprocklet_gpio` | `G-GPIO-01`: each pin an input (binary sensor), analog input (sensor) or ESPHome output; PWM on `io1` |
| `sprocklet_dht` | `G-DHT-01`: temperature and humidity from a DHT22 or DHT11. Both become unavailable when the sensor or the cog fails |
| `sprocklet_dst` | `G-DST-01`: up to 8 DS18B20 temperature probes, by number or by ID, and buttons to forget them |
| `sprocklet_relay` | `G-RLY-01`: two isolated relay board inputs, each a switch or a timed pulse, with optional interlock and host timeout |
| `sprocklet_switch` | The switch input on both LED cogs (`switch:` option) |

See the `*-example.yaml` files for the options. `position` is the cog's place in the chain: 0 for the one
plugged into the controller, then 1, 2, ... without gaps.

## Networks on the C-ESP-H2

The ESP32-H2 has no Wi-Fi. Use any network ESPHome supports on it:

| Network | Example | Notes |
|---------|---------|-------|
| Zigbee | `esp-h2-example.yaml` | ESPHome 2026.12 doesn't expose lights or text sensors over Zigbee. The example controls the light through a switch and a brightness number |
| Thread | `esp-h2-thread-example.yaml` | Everything works as over Wi-Fi. Needs a Thread border router |

## Cog versions

Each cog reports a `device_version`, which changes when its registers do. The components pick the register map for
the version they find, so cogs with different versions can share a chain. A version without a map is left alone and
`fault_detail` shows, for example, `cog 2: unsupported version 4`.

| Cog | Versions supported |
|-----|--------------------|
| `G-LED-5V` | 1 |
| `G-LED-WS` | 1 |
| `G-GPIO-01` | 1 |
| `G-DHT-01` | 1 |
| `G-DST-01` | 1 |
| `G-RLY-01` | 1 |

Nothing is released yet, so every cog is at version 1.

## Temperature probes

`G-DST-01` numbers its probes 1 to 8 in the order they are connected, and keeps the numbers when the power goes off or
a probe is unplugged. In `dst-example.yaml`, each entry under `probes:` has either:

- `number`: the probe with that number. After a replacement, the new probe takes over the name.
- `address`: one particular probe, whatever its number. The log shows the number and ID of every probe when it is
  found, and again each time you open the log.

A probe that fails becomes unavailable after 3 bad readings in a row. The cog can't tell a replaced probe from one with
a loose wire, so it only frees a number when you tell it to:

| To | Do this |
|----|---------|
| Replace a probe | Unplug it, press its `forget` button, connect the new one |
| Number all probes again | Unplug them all, press `forget_all`, connect them one at a time, at least one `interval` apart |

- A probe that is still connected when it is forgotten gets a number again at the next reading.
- In the first seconds after the cog starts, a button press waits: the cog ignores the command for 5 s. If the cog
  goes offline before it gets the command, the command is dropped; press the button again.

## Relays

`G-RLY-01` drives the inputs of a separate relay board. **Low voltage only: switching mains voltage
with it is neither supported nor recommended.** See `relay-example.yaml`.

- **Both relays go off when the controller restarts**, also for an update, because it resets every cog. Set `restore_mode:` on
  the switch if a relay should come back on after that. The default is off.
- After a reset of the cog alone, the controller switches the relays back to what they were. A pulse is never repeated,
  and a pulse for a cog that is offline is dropped.
- `interlock`: one relay at a time, with a pause in between. The cog enforces it, so an automation can't get around it.
- `host_timeout`: the cog switches both relays off when the controller goes silent, for example because it hangs. They stay
  off until you switch them on again.

None of this replaces a limit switch, a fuse or an emergency stop.

## Other I2C devices on the chain

`sprocklet` is also an ESPHome I2C bus, so any ESPHome I2C component can use a device on the chain, for example a
sensor on a `G-I2C-01`. See `sensor-example.yaml`.

1. Add `i2c: []`. It loads ESPHome's I2C support without creating a second bus.
2. Set `i2c_id` of the component to the `id` of `sprocklet`.

Cogs never get the address of such a device: the controller skips it and gives the cog the next one. For a device
that ESPHome has no component for, or a component that uses more addresses than its `address:`, add them yourself:

```yaml
sprocklet:
  id: mainboard
  reserved_addresses: [0x23, 0x5C]
```

- `0x0A` can't be used: cogs get their address there.
- The bus runs at 100 kHz and allows 10 ms of clock stretching. Neither can be changed.
- A device that needs something else can go on a separate `i2c:` bus on the controller's GPIO header. The C-ESP-H2
  has room for one.

## Fault sensors

All are optional, under `sprocklet:`.

| Key | Reports |
|-----|---------|
| `fault` | A cog is offline, is the wrong type, has an unsupported version, or is held off after a reset loop |
| `unstable` | Resets in the last hour reached `reset_threshold` (default 3) |
| `resets_last_hour` | Number of resets in the last hour |
| `fault_detail` | Which cog and why, e.g. `cog 2: offline`, or `OK` |

## Development

`sprocklets.h`, `switch.h` and `G-*.v<version>.h` are generated. Don't edit them: run `scripts/generate-sdk` in
the `sprocklets` repo, which updates them here. CI checks them against the `sprocklets` commit named in
`.github/workflows/ci.yml` (`SPROCKLETS_REF`, now `main`).

To support a new version of a cog:

1. Run `generate-sdk`. It adds, for example, `G-LED-WS.v2.h` and keeps `G-LED-WS.v1.h`.
2. Copy `RegistersV1.cpp` to `RegistersV2.cpp` and adapt it. Give a register that a version lacks `NO_REGISTER`;
   writes to it are skipped. New registers also need a field in `Registers.h`.
3. List it in `REGISTER_MAPS` in the component's `.cpp`, and in the table above.

Test the chain logic against simulated cogs:

```bash
g++ -std=c++17 -Icomponents/sprocklet tests/chain_test.cpp components/sprocklet/Chain.cpp -o chain_test
./chain_test
g++ -std=c++17 -Icomponents/sprocklet_gpio tests/gpio_input_test.cpp -o gpio_input_test
./gpio_input_test
g++ -std=c++17 -Icomponents/sprocklet_dht tests/dht_reading_test.cpp -o dht_reading_test
./dht_reading_test
g++ -std=c++17 -Icomponents/sprocklet_dst tests/dst_probe_test.cpp -o dst_probe_test
./dst_probe_test
```
