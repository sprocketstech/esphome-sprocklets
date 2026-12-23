#pragma once
#include <stdint.h>

namespace esphome
{
    namespace sprocklet
    {
        namespace switches
        {
            // Where the switch registers are on the cog.
            struct SwitchRegisters
            {
                uint8_t type;
                uint8_t age;
                uint8_t state;
                uint8_t clickCount;
                uint8_t pressDuration;
            };
        }
    }
}
