#pragma once
#include "esphome/components/sprocklet/RegisterMaps.h"
#include "esphome/components/sprocklet_switch/SwitchRegisters.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace led5v
        {
            // Register numbers of one G-LED-5V device_version. To support another version, add its
            // RegistersV<n>.cpp and list it in REGISTER_MAPS (SprockletLED5V.cpp).
            struct Registers
            {
                uint16_t version;
                uint8_t ledState;
                uint8_t ledEffect;
                uint8_t ledBrightness;
                uint8_t switchAction;
                switches::SwitchRegisters switchInput;
            };

            extern const Registers REGISTERS_V1;
        }
    }
}
