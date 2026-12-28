#pragma once
#include "esphome/components/sprocklet/RegisterMaps.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace dst01
        {
            // Register numbers of one G-DST-01 device_version. To support another version, add its
            // RegistersV<n>.cpp and list it in REGISTER_MAPS (SprockletDST.cpp).
            struct Registers
            {
                uint16_t version;
                uint8_t interval;
                uint8_t forget;
                uint8_t readCount;
                // Those of probe 1. The other probes follow it, without gaps.
                uint8_t status;
                uint8_t temperature;
                uint8_t probeId;
            };

            extern const Registers REGISTERS_V1;
        }
    }
}
