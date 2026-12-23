#include "SprockletLEDWS.h"

#include "esphome/components/sprocklet/Bus.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace ledws
        {
            static const char *const TAG = "sprocklet_ledws";

            // The cog sends a frame to the strip once the bus has been quiet for 5 ms. Leave it time for
            // that between frames.
            static const uint32_t FRAME_GAP_US = 12000;

            SprockletLEDWS::SprockletLEDWS(const char *id, int position, uint8_t numLeds, light::ChannelColors channels) :
                Sprocklet(id, position),
                _numLeds(numLeds),
                _pixels(nullptr, nullptr, channels, &this->correction_)
            {
            }

            void SprockletLEDWS::setup()
            {
                RAMAllocator<uint8_t> allocator;
                if (!_pixels.allocate(allocator, _numLeds))
                {
                    ESP_LOGE(TAG, "No memory for %u LEDs", _numLeds);
                    this->mark_failed();
                    return;
                }
                this->accessor_ = &_pixels;
            }

            void SprockletLEDWS::write_state(light::LightState *state)
            {
                if (_pixels.color_data == nullptr)
                {
                    return;
                }
                if (held() && (!(state->remote_values == _heldValues) || state->get_current_effect_index() != _heldEffect))
                {
                    release();
                }
                if (!writable())
                {
                    return; // onRestore() sends the frame
                }
                if (this->throttle_show_(micros(), _lastFrame, FRAME_GAP_US))
                {
                    return;
                }

                // Still lit while fading out.
                bool lit = state->remote_values.is_on();
                BusWriter writer(address(), _registers->pixelStart);
                for (uint16_t i = 0; i < pixelBytes(); ++i)
                {
                    lit = lit || _pixels.color_data[i] != 0;
                    writer.write(_pixels.color_data[i]);
                }
                _frameDirty = !check(writer.end());
                _ledState = lit ? 1 : 0;
                sync();
                _lastFrame = micros();
                this->mark_shown_();
            }

            // Every device_version this component can drive.
            static const Registers *const REGISTER_MAPS[] = {&REGISTERS_V1};

            bool SprockletLEDWS::selectRegisters(uint16_t version)
            {
                const Registers *map = findRegisters(REGISTER_MAPS, version);
                if (map != nullptr)
                {
                    _registers = map;
                }
                return map != nullptr;
            }

            void SprockletLEDWS::publish(DirtyValue<uint8_t> &value, uint8_t registerNum)
            {
                if (value.dirty() && check(Bus::write8(address(), registerNum, value.value())))
                {
                    value.clean();
                }
            }

            void SprockletLEDWS::sync()
            {
                if (!writable())
                {
                    return;
                }
                if (_settingsDirty)
                {
                    const uint8_t type = _pixels.channel_colors.has_white() ? DLEDWS_LED_4_CHANNEL : DLEDWS_LED_3_CHANNEL;
                    _settingsDirty = !(check(Bus::write8(address(), _registers->ledType, type)) &&
                                       check(Bus::write8(address(), _registers->numLeds, _numLeds)) &&
                                       check(Bus::write16(address(), _registers->powerLimit, _powerLimit)));
                }
                publish(_switchAction, _registers->switchAction);
                publish(_ledState, _registers->ledState);
                if (_frameDirty && !busFailed() && this->state_parent_ != nullptr)
                {
                    this->schedule_show();
                }
            }

            void SprockletLEDWS::poll()
            {
                // The switch action changes the LEDs on the cog itself.
                uint8_t ledState;
                light::LightState *state = this->state_parent_;
                if (state == nullptr || !writable() || _ledState.dirty() ||
                    !check(Bus::read8(address(), _registers->ledState, ledState)) ||
                    ledState == _ledState.value())
                {
                    return;
                }
                light::LightColorValues values = state->remote_values;
                values.set_state(ledState != 0);
                if (state->set_external_state(values)) // else try again next time
                {
                    _ledState = ledState;
                    _ledState.clean();
                    this->update_state(state); // fills the pixels and sends them
                }
            }

            void SprockletLEDWS::onRestore()
            {
                _settingsDirty = true;
                _frameDirty = true;
                _ledState.touch();
                _switchAction.touch();
                sync();
                if (_switch != nullptr)
                {
                    _switch->attach(this, _registers->switchInput);
                }
            }

            void SprockletLEDWS::onLoadOff()
            {
                if (this->state_parent_ != nullptr)
                {
                    _heldValues = this->state_parent_->remote_values;
                    _heldEffect = this->state_parent_->get_current_effect_index();
                }
                check(Bus::write8(address(), _registers->ledState, 0));
            }

            void SprockletLEDWS::onDetach()
            {
                if (_switch != nullptr)
                {
                    _switch->detach();
                }
            }
        }
    }
}
