#include "Registers.h"

#include <stdint.h>

namespace
{
#include "G-DST-01.v1.h"
}

namespace esphome
{
    namespace sprocklet
    {
        namespace dst01
        {
            const Registers REGISTERS_V1 = {
                GDST01_DEVICE_VERSION,
                GDST01_INTERVAL_REGISTER,
                GDST01_FORGET_REGISTER,
                GDST01_READ_COUNT_REGISTER,
                GDST01_STATUS1_REGISTER,
                GDST01_TEMPERATURE1_REGISTER,
                GDST01_ID_HIGH1_REGISTER,
            };
            static_assert(GDST01_STATUS8_REGISTER == GDST01_STATUS1_REGISTER + 7, "status registers have gaps");
            static_assert(GDST01_TEMPERATURE8_REGISTER == GDST01_TEMPERATURE1_REGISTER + 14, "temperature registers have gaps");
            static_assert(GDST01_ID_LOW1_REGISTER == GDST01_ID_HIGH1_REGISTER + 4 &&
                              GDST01_ID_HIGH8_REGISTER == GDST01_ID_HIGH1_REGISTER + 56, "ID registers have gaps");
        }
    }
}
