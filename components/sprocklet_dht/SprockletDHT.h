#pragma once

#include "esphome/core/component.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/sprocklet/DirtyValue.h"
#include "esphome/components/sprocklet/Sprocklet.h"

#include "ReadingTracker.h"
#include "Registers.h"
// Newest version known here, for the device ID and the enums
#include "G-DHT-01.v1.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace dht01
        {
            class SprockletDHT : public Component, public Sprocklet
            {
            public:
                SprockletDHT(const char *id, int position) : Sprocklet(id, position) {}

                uint16_t deviceId() override { return GDHT01_DEVICE_ID; }
                void poll() override;
                void sync() override;

                void setModel(GDHT01_TYPE model) { _model = model; }
                void setInterval(uint8_t seconds) { _interval = seconds; }
                void setTemperature(sensor::Sensor *sensor) { _temperature = sensor; }
                void setHumidity(sensor::Sensor *sensor) { _humidity = sensor; }

            protected:
                bool selectRegisters(uint16_t version) override;
                void onRestore() override;
                void onLoadOff() override {} // the cog has no load
                void onDetach() override;

            private:
                void publish(DirtyValue<uint8_t> &value, uint8_t registerNum);
                void publishValues(float temperature, float humidity);

                const Registers *_registers{&REGISTERS_V1};
                DirtyValue<uint8_t> _model{GDHT01_TYPE_DHT22};
                DirtyValue<uint8_t> _interval{10};
                ReadingTracker _tracker;
                sensor::Sensor *_temperature{nullptr};
                sensor::Sensor *_humidity{nullptr};
            };
        }
    }
}
