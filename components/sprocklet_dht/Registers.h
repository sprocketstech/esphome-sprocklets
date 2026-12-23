#pragma once
#include "esphome/components/sprocklet/RegisterMaps.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace dht01
        {
            // Register numbers of one G-DHT-01 device_version. To support another version, add its
            // RegistersV<n>.cpp and list it in REGISTER_MAPS (SprockletDHT.cpp).
            struct Registers
            {
                uint16_t version;
                uint8_t sensorType;
                uint8_t interval;
                uint8_t status;
                uint8_t readCount;
                uint8_t temperature;
                uint8_t humidity;
            };

            extern const Registers REGISTERS_V1;
        }
    }
}
