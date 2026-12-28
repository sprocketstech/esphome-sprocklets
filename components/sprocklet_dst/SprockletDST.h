#pragma once

#include <vector>

#include "esphome/core/component.h"
#include "esphome/components/button/button.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/sprocklet/DirtyValue.h"
#include "esphome/components/sprocklet/Sprocklet.h"

#include "ProbeTracker.h"
#include "Registers.h"
// Newest version known here, for the device ID and the enums
#include "G-DST-01.v1.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace dst01
        {
            class SprockletDST : public Component, public Sprocklet, private ProbePort
            {
            public:
                SprockletDST(const char *id, int position) : Sprocklet(id, position) {}

                uint16_t deviceId() override { return GDST01_DEVICE_ID; }
                void poll() override;
                void sync() override;
                void dump_config() override;

                void setInterval(uint8_t seconds) { _interval = seconds; }
                // By number (1 to 8), or by ID with number 0.
                void addProbe(uint8_t number, uint64_t id, sensor::Sensor *sensor)
                {
                    _probes.push_back({number, id, sensor});
                }

                // Index into the probes of the YAML
                void forgetProbe(uint8_t index);
                void forgetAll();

            protected:
                bool selectRegisters(uint16_t version) override;
                void onRestore() override;
                void onLoadOff() override {} // the cog has no load
                void onDetach() override;

            private:
                struct Probe
                {
                    uint8_t number;
                    uint64_t id;
                    sensor::Sensor *sensor;

                    bool matches(uint8_t slot, uint64_t probeId) const
                    {
                        return number != 0 ? number == slot + 1 : id == probeId;
                    }
                };

                bool readState(ProbeState &state) override;
                bool readProbe(uint8_t slot, uint64_t &id, int16_t &temperature) override;
                void onProbeFound(uint8_t slot, uint64_t id) override;
                void onReading(uint8_t slot, uint64_t id, int16_t temperature) override;
                void onProbeFailed(uint8_t slot, uint64_t id, uint8_t status) override;
                void onProbeGone(uint8_t slot, uint64_t id) override;

                void publish(uint8_t slot, uint64_t id, float temperature);
                void sendForget();
                bool canForget();

                const Registers *_registers{&REGISTERS_V1};
                DirtyValue<uint8_t> _interval{10};
                ProbeTracker _tracker;
                ForgetQueue _forget;
                std::vector<Probe> _probes;
            };

            class ForgetProbeButton : public button::Button
            {
            public:
                ForgetProbeButton(SprockletDST *cog, uint8_t index) : _cog(cog), _index(index) {}

            protected:
                void press_action() override { _cog->forgetProbe(_index); }

            private:
                SprockletDST *_cog;
                uint8_t _index;
            };

            class ForgetAllButton : public button::Button
            {
            public:
                explicit ForgetAllButton(SprockletDST *cog) : _cog(cog) {}

            protected:
                void press_action() override { _cog->forgetAll(); }

            private:
                SprockletDST *_cog;
            };
        }
    }
}
