#pragma once
#include "esphome/components/sprocklet/RegisterMaps.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace rly01
        {
            // Register numbers of one G-RLY-01 device_version. To support another version, add its
            // RegistersV<n>.cpp and list it in REGISTER_MAPS (SprockletRelay.cpp).
            struct Registers
            {
                uint16_t version;
                uint8_t interlock;
                uint8_t hostTimeout;
                uint8_t relay[2];
                uint8_t pulse[2];
            };

            extern const Registers REGISTERS_V1;
        }
    }
}
