#include "Registers.h"

#include <stdint.h>

namespace
{
#include "G-DHT-01.v1.h"
}

namespace esphome
{
    namespace sprocklet
    {
        namespace dht01
        {
            const Registers REGISTERS_V1 = {
                GDHT01_DEVICE_VERSION,
                GDHT01_SENSOR_TYPE_REGISTER,
                GDHT01_INTERVAL_REGISTER,
                GDHT01_STATUS_REGISTER,
                GDHT01_READ_COUNT_REGISTER,
                GDHT01_TEMPERATURE_REGISTER,
                GDHT01_HUMIDITY_REGISTER,
            };
        }
    }
}
