#pragma once

#include "esphome/core/component.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/output/binary_output.h"
#include "esphome/components/output/float_output.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/sprocklet/DirtyValue.h"
#include "esphome/components/sprocklet/Sprocklet.h"

#include "InputTracker.h"
#include "Registers.h"
// Newest version known here, for the device ID and the enums
#include "G-GPIO-01.v1.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace gpio01
        {
            class SprockletGPIO : public Component, public Sprocklet
            {
            public:
                SprockletGPIO(const char *id, int position) : Sprocklet(id, position) {}

                uint16_t deviceId() override { return GGPIO01_DEVICE_ID; }
                void poll() override;
                void sync() override;

                // pin: 0 = IO1, 1 = IO2
                void setMode(uint8_t pin, GGPIO01_MODE mode) { _pins[pin].mode = mode; }
                void setInput(uint8_t pin, binary_sensor::BinarySensor *sensor) { _pins[pin].input = sensor; }
                void setAnalog(uint8_t pin, sensor::Sensor *sensor) { _pins[pin].analog = sensor; }
                void write(uint8_t pin, uint8_t value);

            protected:
                bool selectRegisters(uint16_t version) override;
                void onRestore() override;
                void onLoadOff() override;

            private:
                struct Pin
                {
                    DirtyValue<uint8_t> output{0};
                    DirtyValue<uint8_t> mode{GGPIO01_MODE_OFF};
                    binary_sensor::BinarySensor *input{nullptr};
                    InputTracker tracker;
                    sensor::Sensor *analog{nullptr};
                };
                void publish(DirtyValue<uint8_t> &value, uint8_t registerNum);
                void pollInput(Pin &pin, const PinRegisters &registers);
                void pollAnalog(Pin &pin, const PinRegisters &registers);

                const Registers *_registers{&REGISTERS_V1};
                Pin _pins[2];
                uint32_t _restored{0}; // when the modes were sent
            };

            class PwmOutput : public output::FloatOutput
            {
            public:
                PwmOutput(SprockletGPIO *cog, uint8_t pin) : _cog(cog), _pin(pin) {}

            protected:
                void write_state(float state) override;

            private:
                SprockletGPIO *_cog;
                uint8_t _pin;
            };

            class DigitalOutput : public output::BinaryOutput
            {
            public:
                DigitalOutput(SprockletGPIO *cog, uint8_t pin) : _cog(cog), _pin(pin) {}

            protected:
                void write_state(bool state) override { _cog->write(_pin, state ? 1 : 0); }

            private:
                SprockletGPIO *_cog;
                uint8_t _pin;
            };
        }
    }
}
