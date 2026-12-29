#pragma once

#include "esphome/core/component.h"
#include "esphome/components/button/button.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/sprocklet/DirtyValue.h"
#include "esphome/components/sprocklet/Sprocklet.h"

#include "Registers.h"
// Newest version known here, for the device ID
#include "G-RLY-01.v1.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace rly01
        {
            class SprockletRelay : public Component, public Sprocklet
            {
            public:
                SprockletRelay(const char *id, int position) : Sprocklet(id, position) {}

                uint16_t deviceId() override { return GRLY01_DEVICE_ID; }
                void setup() override;
                void poll() override;
                void sync() override;

                // Unit: 0.1 s; 0 = no interlock
                void setInterlock(uint8_t deadTime) { _interlock = deadTime; }
                // Seconds; 0 = never
                void setHostTimeout(uint8_t seconds) { _hostTimeout = seconds; }

                // relay: 0 = relay 1, 1 = relay 2
                void setSwitch(uint8_t relay, switch_::Switch *sw) { _relays[relay].sw = sw; }
                void write(uint8_t relay, bool on);
                // Unit: 0.1 s. Sent once, or not at all.
                void pulse(uint8_t relay, uint8_t duration);

            protected:
                bool selectRegisters(uint16_t version) override;
                void onRestore() override;
                void onLoadOff() override;

            private:
                struct Relay
                {
                    DirtyValue<uint8_t> on{0};
                    switch_::Switch *sw{nullptr};
                };
                bool publish(DirtyValue<uint8_t> &value, uint8_t registerNum);

                const Registers *_registers{&REGISTERS_V1};
                DirtyValue<uint8_t> _interlock{0};
                DirtyValue<uint8_t> _hostTimeout{0};
                Relay _relays[2];
            };

            class RelaySwitch : public switch_::Switch
            {
            public:
                RelaySwitch(SprockletRelay *cog, uint8_t relay) : _cog(cog), _relay(relay) {}

            protected:
                void write_state(bool state) override { _cog->write(_relay, state); }

            private:
                SprockletRelay *_cog;
                uint8_t _relay;
            };

            class PulseButton : public button::Button
            {
            public:
                PulseButton(SprockletRelay *cog, uint8_t relay, uint8_t duration)
                    : _cog(cog), _relay(relay), _duration(duration) {}

            protected:
                void press_action() override { _cog->pulse(_relay, _duration); }

            private:
                SprockletRelay *_cog;
                uint8_t _relay;
                uint8_t _duration;
            };
        }
    }
}
