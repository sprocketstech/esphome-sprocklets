#pragma once
#include "esphome/components/sprocklet/RegisterMaps.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace gpio01
        {
            // Register numbers of one G-GPIO-01 device_version. To support another version, add its
            // RegistersV<n>.cpp and list it in REGISTER_MAPS (SprockletGPIO.cpp).
            struct PinRegisters
            {
                uint8_t output;
                uint8_t mode;
                uint8_t state;
                uint8_t count;
                uint8_t analog;
            };
            struct Registers
            {
                uint16_t version;
                PinRegisters pins[2]; // IO1, IO2
            };

            extern const Registers REGISTERS_V1;
        }
    }
}
