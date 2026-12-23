#include "SprockletGPIO.h"

#include "esphome/components/sprocklet/Bus.h"
#include "esphome/core/hal.h"

#include <cmath>

namespace esphome
{
    namespace sprocklet
    {
        namespace gpio01
        {
            // Every device_version this component can drive.
            static const Registers *const REGISTER_MAPS[] = {&REGISTERS_V1};

            // After a mode is set, state is valid after 20 ms and analog after 50 ms (spec: hardware/drivers.md).
            static const uint32_t SETTLE_MS = 100;

            void PwmOutput::write_state(float state)
            {
                _cog->write(_pin, lroundf(state * 255.0f));
            }

            void SprockletGPIO::write(uint8_t pin, uint8_t value)
            {
                const bool changed = _pins[pin].output.value() != value;
                _pins[pin].output = value;
                if (changed && held())
                {
                    release();
                }
                sync();
            }

            bool SprockletGPIO::selectRegisters(uint16_t version)
            {
                const Registers *map = findRegisters(REGISTER_MAPS, version);
                if (map != nullptr)
                {
                    _registers = map;
                }
                return map != nullptr;
            }

            void SprockletGPIO::publish(DirtyValue<uint8_t> &value, uint8_t registerNum)
            {
                if (writable() && value.dirty() && check(Bus::write8(address(), registerNum, value.value())))
                {
                    value.clean();
                }
            }

            void SprockletGPIO::sync()
            {
                for (uint8_t i = 0; i < 2; ++i)
                {
                    // The output first, so the pin starts at the right level. If that fails, the mode waits.
                    publish(_pins[i].output, _registers->pins[i].output);
                    if (!_pins[i].output.dirty() && _pins[i].mode.dirty())
                    {
                        publish(_pins[i].mode, _registers->pins[i].mode);
                        _pins[i].tracker.reset();
                        _restored = millis();
                    }
                }
            }

            void SprockletGPIO::poll()
            {
                if (!writable() || millis() - _restored < SETTLE_MS)
                {
                    return;
                }
                for (uint8_t i = 0; i < 2; ++i)
                {
                    if (_pins[i].mode.dirty() || busFailed())
                    {
                        continue;
                    }
                    if (_pins[i].input != nullptr)
                    {
                        pollInput(_pins[i], _registers->pins[i]);
                    }
                    if (_pins[i].analog != nullptr)
                    {
                        pollAnalog(_pins[i], _registers->pins[i]);
                    }
                }
            }

            void SprockletGPIO::pollInput(Pin &pin, const PinRegisters &registers)
            {
                uint8_t state, count;
                if (!check(Bus::read8(address(), registers.state, state)) ||
                    !check(Bus::read8(address(), registers.count, count)))
                {
                    return;
                }
                switch (pin.tracker.update(state != 0, count))
                {
                case InputTracker::PULSED:
                    pin.input->publish_state(!pin.tracker.state());
                    pin.input->publish_state(pin.tracker.state());
                    break;
                case InputTracker::CHANGED:
                    pin.input->publish_state(pin.tracker.state());
                    break;
                case InputTracker::NOTHING:
                    break;
                }
            }

            void SprockletGPIO::pollAnalog(Pin &pin, const PinRegisters &registers)
            {
                // The bytes come in separate transactions, and the cog may change the value in between, at
                // most once in 50 ms. The high byte read again shows that.
                uint8_t high, low, again;
                for (uint8_t tries = 0; tries < 3; ++tries)
                {
                    if (!check(Bus::read8(address(), registers.analog, high)) ||
                        !check(Bus::read8(address(), registers.analog + 1, low)) ||
                        !check(Bus::read8(address(), registers.analog, again)))
                    {
                        return;
                    }
                    if (high == again)
                    {
                        pin.analog->publish_state((high << 8 | low) * 3.3f / 1023.0f);
                        return;
                    }
                }
            }

            void SprockletGPIO::onRestore()
            {
                for (Pin &pin : _pins)
                {
                    pin.output.touch();
                    pin.mode.touch();
                }
                sync();
            }

            void SprockletGPIO::onLoadOff()
            {
                for (const PinRegisters &registers : _registers->pins)
                {
                    check(Bus::write8(address(), registers.mode, GGPIO01_MODE_OFF));
                }
            }
        }
    }
}
