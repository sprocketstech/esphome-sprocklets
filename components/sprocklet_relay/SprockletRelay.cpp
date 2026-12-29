#include "SprockletRelay.h"

#include "esphome/components/sprocklet/Bus.h"
#include "esphome/core/log.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace rly01
        {
            static const char *const TAG = "sprocklet.relay";

            // Every device_version this component can drive.
            static const Registers *const REGISTER_MAPS[] = {&REGISTERS_V1};

            bool SprockletRelay::selectRegisters(uint16_t version)
            {
                const Registers *map = findRegisters(REGISTER_MAPS, version);
                if (map != nullptr)
                {
                    _registers = map;
                }
                return map != nullptr;
            }

            void SprockletRelay::setup()
            {
                for (Relay &relay : _relays)
                {
                    if (relay.sw == nullptr)
                    {
                        continue;
                    }
                    if (relay.sw->get_initial_state_with_restore_mode().value_or(false))
                    {
                        relay.sw->turn_on();
                    }
                    else
                    {
                        relay.sw->turn_off();
                    }
                }
            }

            void SprockletRelay::write(uint8_t relay, bool on)
            {
                Relay &other = _relays[1 - relay];
                if (on && _interlock.value() != 0 && other.on.value() != 0)
                {
                    // The cog does this too. Doing it here keeps both from being restored after a reset.
                    other.on = 0;
                    if (other.sw != nullptr)
                    {
                        other.sw->publish_state(false);
                    }
                }
                _relays[relay].on = on ? 1 : 0;
                _relays[relay].on.touch(); // also ends a pulse
                if (_relays[relay].sw != nullptr)
                {
                    _relays[relay].sw->publish_state(on);
                }
                if (held())
                {
                    release();
                }
                sync();
            }

            void SprockletRelay::pulse(uint8_t relay, uint8_t duration)
            {
                if (held())
                {
                    release();
                }
                // Never later: a garage door that opens by itself once the cog is back is worse than one that
                // doesn't open.
                sync();
                if (!writable() || _interlock.dirty() || _hostTimeout.dirty() ||
                    !check(Bus::write8(address(), _registers->pulse[relay], duration)))
                {
                    ESP_LOGW(TAG, "Cog %u: offline, relay %u was not pulsed", position(), relay + 1);
                }
            }

            bool SprockletRelay::publish(DirtyValue<uint8_t> &value, uint8_t registerNum)
            {
                if (writable() && value.dirty() && check(Bus::write8(address(), registerNum, value.value())))
                {
                    value.clean();
                }
                return !value.dirty();
            }

            void SprockletRelay::sync()
            {
                // No relay before the interlock and the timeout are in place.
                if (!publish(_interlock, _registers->interlock) || !publish(_hostTimeout, _registers->hostTimeout))
                {
                    return;
                }
                for (uint8_t on = 0; on < 2; ++on) // off before on
                {
                    for (uint8_t i = 0; i < 2; ++i)
                    {
                        if (_relays[i].on.value() == on)
                        {
                            publish(_relays[i].on, _registers->relay[i]);
                        }
                    }
                }
            }

            void SprockletRelay::poll()
            {
                if (!writable())
                {
                    return;
                }
                // The cog clears a relay register when the interlock, the timeout or a pulse switches the relay off.
                for (uint8_t i = 0; i < 2; ++i)
                {
                    uint8_t on;
                    if (_relays[i].on.value() == 0 || _relays[i].on.dirty())
                    {
                        continue;
                    }
                    if (!check(Bus::read8(address(), _registers->relay[i], on)))
                    {
                        return;
                    }
                    if (on == 0)
                    {
                        _relays[i].on = 0;
                        _relays[i].on.clean();
                        if (_relays[i].sw != nullptr)
                        {
                            _relays[i].sw->publish_state(false);
                        }
                    }
                }
                if (_hostTimeout.value() != 0)
                {
                    // Any write tells the cog that we're still here.
                    check(Bus::write8(address(), _registers->hostTimeout, _hostTimeout.value()));
                }
            }

            void SprockletRelay::onRestore()
            {
                _interlock.touch();
                _hostTimeout.touch();
                for (Relay &relay : _relays)
                {
                    relay.on.touch();
                }
                sync();
            }

            void SprockletRelay::onLoadOff()
            {
                for (uint8_t reg : _registers->relay)
                {
                    check(Bus::write8(address(), reg, 0));
                }
            }
        }
    }
}
