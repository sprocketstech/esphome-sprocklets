#include "SprockletDST.h"

#include "esphome/components/sprocklet/Bus.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#include <cmath>

// An ID as ESPHome writes 1-Wire addresses: 0x and 16 digits
#define ID_FORMAT "0x%08x%08x"
#define ID_ARGS(id) (unsigned) ((id) >> 32), (unsigned) ((id) & 0xffffffff)

namespace esphome
{
    namespace sprocklet
    {
        namespace dst01
        {
            static const char *const TAG = "sprocklet.dst";

            static_assert(PROBE_EMPTY == (int) GDST01_STATUS_EMPTY && PROBE_OK == (int) GDST01_STATUS_OK,
                          "ProbeStatus must match GDST01_STATUS");

            // Every device_version this component can drive.
            static const Registers *const REGISTER_MAPS[] = {&REGISTERS_V1};

            bool SprockletDST::selectRegisters(uint16_t version)
            {
                const Registers *map = findRegisters(REGISTER_MAPS, version);
                if (map != nullptr)
                {
                    _registers = map;
                }
                return map != nullptr;
            }

            void SprockletDST::sync()
            {
                if (writable() && _interval.dirty() &&
                    check(Bus::write8(address(), _registers->interval, _interval.value())))
                {
                    _interval.clean();
                }
            }

            void SprockletDST::poll()
            {
                if (!writable())
                {
                    return;
                }
                sendForget();
                if (!busFailed())
                {
                    _tracker.poll(*this);
                }
            }

            bool SprockletDST::readState(ProbeState &state)
            {
                uint32_t low, high;
                if (!check(Bus::read8(address(), _registers->readCount, state.readCount)) ||
                    !check(Bus::read32(address(), _registers->status, low)) ||
                    !check(Bus::read32(address(), _registers->status + 4, high)))
                {
                    return false;
                }
                for (uint8_t i = 0; i < 4; ++i)
                {
                    state.status[i] = low >> (24 - 8 * i);
                    state.status[i + 4] = high >> (24 - 8 * i);
                }
                return true;
            }

            bool SprockletDST::readProbe(uint8_t slot, uint64_t &id, int16_t &temperature)
            {
                uint32_t high, low;
                uint16_t value;
                if (!check(Bus::read32(address(), _registers->probeId + 8 * slot, high)) ||
                    !check(Bus::read32(address(), _registers->probeId + 8 * slot + 4, low)) ||
                    !check(Bus::read16(address(), _registers->temperature + 2 * slot, value)))
                {
                    return false;
                }
                id = (uint64_t) high << 32 | low;
                temperature = (int16_t) value;
                return true;
            }

            void SprockletDST::publish(uint8_t slot, uint64_t id, float temperature)
            {
                for (const Probe &probe : _probes)
                {
                    if (probe.matches(slot, id))
                    {
                        probe.sensor->publish_state(temperature);
                    }
                }
            }

            void SprockletDST::onProbeFound(uint8_t slot, uint64_t id)
            {
                ESP_LOGI(TAG, "Cog %u: probe %u is " ID_FORMAT, position(), slot + 1, ID_ARGS(id));
            }

            void SprockletDST::onReading(uint8_t slot, uint64_t id, int16_t temperature)
            {
                publish(slot, id, temperature / 100.0f);
            }

            void SprockletDST::onProbeFailed(uint8_t slot, uint64_t id, uint8_t status)
            {
                ESP_LOGW(TAG, "Cog %u: %s probe %u (" ID_FORMAT ")", position(),
                         status == GDST01_STATUS_NO_RESPONSE ? "no answer from" : "bad data from",
                         slot + 1, ID_ARGS(id));
                publish(slot, id, NAN);
            }

            void SprockletDST::onProbeGone(uint8_t slot, uint64_t id)
            {
                ESP_LOGI(TAG, "Cog %u: probe %u (" ID_FORMAT ") is forgotten", position(), slot + 1, ID_ARGS(id));
                publish(slot, id, NAN);
            }

            bool SprockletDST::canForget()
            {
                if (!writable())
                {
                    ESP_LOGW(TAG, "Cog %u: offline, nothing is forgotten", position());
                    return false;
                }
                return true;
            }

            void SprockletDST::forgetProbe(uint8_t index)
            {
                if (!canForget())
                {
                    return;
                }
                const Probe &probe = _probes[index];
                if (probe.number != 0)
                {
                    _forget.add(probe.number - 1);
                    return;
                }
                for (uint8_t i = 0; i < PROBES; ++i)
                {
                    if (_tracker.id(i) == probe.id)
                    {
                        _forget.add(i);
                        return;
                    }
                }
                ESP_LOGW(TAG, "Cog %u: doesn't know probe " ID_FORMAT, position(), ID_ARGS(probe.id));
            }

            void SprockletDST::forgetAll()
            {
                if (canForget())
                {
                    _forget.addAll();
                }
            }

            // One per poll, which leaves the cog time to carry out the one before.
            void SprockletDST::sendForget()
            {
                const uint8_t value = _forget.next(millis());
                if (value != 0 && check(Bus::write8(address(), _registers->forget, value)))
                {
                    _forget.sent(value);
                }
            }

            void SprockletDST::onRestore()
            {
                _tracker.reset();
                _forget.restart(millis());
                _interval.touch();
                sync();
            }

            void SprockletDST::onDetach()
            {
                if (_forget.restart(millis()))
                {
                    ESP_LOGW(TAG, "Cog %u: went offline before it could forget a probe; press the button again", position());
                }
                _tracker.reset();
                for (const Probe &probe : _probes)
                {
                    probe.sensor->publish_state(NAN);
                }
            }

            // Also shown each time someone opens the log, which makes it the place to look up IDs.
            void SprockletDST::dump_config()
            {
                ESP_LOGCONFIG(TAG, "Sprocklet G-DST-01 at position %u:", position());
                for (uint8_t i = 0; i < PROBES; ++i)
                {
                    if (_tracker.id(i) != 0)
                    {
                        ESP_LOGCONFIG(TAG, "  Probe %u: " ID_FORMAT, i + 1, ID_ARGS(_tracker.id(i)));
                    }
                }
            }
        }
    }
}
