#include "SprockletLED5V.h"
#include "esphome/components/sprocklet/Bus.h"

#include <algorithm>
#include <cmath>

namespace esphome
{
    namespace sprocklet
    {
        namespace led5v
        {
            SprockletLED5V::SprockletLED5V(const char *id, int position) :
                Sprocklet(id, position)
            {
            }

            void SprockletLED5V::setup_state(light::LightState *state)
            {
                _state = state;
            }

            light::LightTraits SprockletLED5V::get_traits()
            {
                auto traits = light::LightTraits();
                traits.set_supported_color_modes({light::ColorMode::BRIGHTNESS});
                return traits;
            }

            void SprockletLED5V::write_state(light::LightState *state)
            {
                float level;
                state->current_values_as_brightness(&level);
                uint8_t brightness = lroundf(level * 255.0f);
                if (brightness > 0)
                {
                    _brightness = brightness;
                    _ledState = 1;
                }
                else
                {
                    // Off. Leave the cog the brightness to use when its switch turns the LED on again.
                    level = state->gamma_correct_lut(state->remote_values.get_brightness());
                    _brightness = std::max<uint8_t>(lroundf(level * 255.0f), 1);
                    _ledState = 0;
                }

                if (held() && !(state->remote_values == _heldValues))
                {
                    release();
                }
                sync();
            }

            void SprockletLED5V::setEffect(DLED5V_EFFECTS effect)
            {
                const bool changed = _effect.value() != effect;
                _effect = effect;
                if (changed && held())
                {
                    release();
                }
                sync();
            }

            // Every device_version this component can drive.
            static const Registers *const REGISTER_MAPS[] = {&REGISTERS_V1};

            bool SprockletLED5V::selectRegisters(uint16_t version)
            {
                const Registers *map = findRegisters(REGISTER_MAPS, version);
                if (map != nullptr)
                {
                    _registers = map;
                }
                return map != nullptr;
            }

            void SprockletLED5V::publish(DirtyValue<uint8_t> &value, uint8_t registerNum)
            {
                if (writable() && value.dirty() && check(Bus::write8(address(), registerNum, value.value())))
                {
                    value.clean();
                }
            }

            void SprockletLED5V::sync()
            {
                publish(_effect, _registers->ledEffect);
                // Turn off before changing the brightness, so the LED doesn't flash.
                if (_ledState.value() == 0)
                {
                    publish(_ledState, _registers->ledState);
                }
                publish(_brightness, _registers->ledBrightness);
                publish(_ledState, _registers->ledState);
                publish(_switchAction, _registers->switchAction);
            }

            void SprockletLED5V::poll()
            {
                // The switch action changes the LED on the cog itself.
                uint8_t ledState;
                if (_state == nullptr || !writable() || _ledState.dirty() ||
                    !check(Bus::read8(address(), _registers->ledState, ledState)) ||
                    ledState == _ledState.value())
                {
                    return;
                }
                light::LightColorValues values = _state->remote_values;
                values.set_state(ledState != 0);
                if (_state->set_external_state(values)) // else try again next time
                {
                    _ledState = ledState;
                    _ledState.clean();
                }
            }

            void SprockletLED5V::onRestore()
            {
                _ledState.touch();
                _brightness.touch();
                _effect.touch();
                _switchAction.touch();
                sync();
                if (_switch != nullptr)
                {
                    _switch->attach(this, _registers->switchInput);
                }
            }

            void SprockletLED5V::onLoadOff()
            {
                if (_state != nullptr)
                {
                    _heldValues = _state->remote_values;
                }
                check(Bus::write8(address(), _registers->ledState, 0));
            }

            void SprockletLED5V::onDetach()
            {
                if (_switch != nullptr)
                {
                    _switch->detach();
                }
            }
        }
    }
}
