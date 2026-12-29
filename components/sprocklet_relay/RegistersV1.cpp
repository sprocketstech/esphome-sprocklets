#include "Registers.h"

#include <stdint.h>

namespace
{
#include "G-RLY-01.v1.h"
}

namespace esphome
{
    namespace sprocklet
    {
        namespace rly01
        {
            const Registers REGISTERS_V1 = {
                GRLY01_DEVICE_VERSION,
                GRLY01_INTERLOCK_REGISTER,
                GRLY01_HOST_TIMEOUT_REGISTER,
                {GRLY01_RELAY1_REGISTER, GRLY01_RELAY2_REGISTER},
                {GRLY01_PULSE1_REGISTER, GRLY01_PULSE2_REGISTER},
            };
        }
    }
}
