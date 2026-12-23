#include "Registers.h"

#include <stdint.h>

namespace
{
#include "G-GPIO-01.v1.h"
}

namespace esphome
{
    namespace sprocklet
    {
        namespace gpio01
        {
            const Registers REGISTERS_V1 = {
                GGPIO01_DEVICE_VERSION,
                {{GGPIO01_IO1_OUTPUT_REGISTER,
                  GGPIO01_IO1_MODE_REGISTER,
                  GGPIO01_IO1_STATE_REGISTER,
                  GGPIO01_IO1_COUNT_REGISTER,
                  GGPIO01_IO1_ANALOG_REGISTER},
                 {GGPIO01_IO2_OUTPUT_REGISTER,
                  GGPIO01_IO2_MODE_REGISTER,
                  GGPIO01_IO2_STATE_REGISTER,
                  GGPIO01_IO2_COUNT_REGISTER,
                  GGPIO01_IO2_ANALOG_REGISTER}},
            };
        }
    }
}
