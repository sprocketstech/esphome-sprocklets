#pragma once
#include "esphome/components/sprocklet/RegisterMaps.h"
#include "esphome/components/sprocklet_switch/SwitchRegisters.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace ledws
        {
            // Register numbers of one G-LED-WS device_version. To support another version, add its
            // RegistersV<n>.cpp and list it in REGISTER_MAPS (SprockletLEDWS.cpp).
            struct Registers
            {
                uint16_t version;
                uint8_t numLeds;
                uint8_t ledType;
                uint8_t ledState;
                uint8_t powerLimit;
                uint8_t pixelStart;
                uint8_t switchAction;
                switches::SwitchRegisters switchInput;
            };

            extern const Registers REGISTERS_V1;
        }
    }
}
