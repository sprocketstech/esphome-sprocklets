#include "Registers.h"

#include <stdint.h>

namespace
{
#include "G-LED-WS.v1.h"
}

namespace esphome
{
    namespace sprocklet
    {
        namespace ledws
        {
            const Registers REGISTERS_V1 = {
                DLEDWS_DEVICE_VERSION,
                DLEDWS_NUM_LEDS_REGISTER,
                DLEDWS_LED_TYPE_REGISTER,
                DLEDWS_LED_STATE_REGISTER,
                DLEDWS_POWER_LIMIT_REGISTER,
                DLEDWS_PIXEL_START_REGISTER,
                DLEDWS_SWITCH_ACTION_REGISTER,
                {DLEDWS_SWITCH_TYPE_REGISTER,
                 DLEDWS_SWITCH_AGE_REGISTER,
                 DLEDWS_SWITCH_TOGGLE_STATE_REGISTER,
                 DLEDWS_SWITCH_MOMENTARY_CLICK_COUNT_REGISTER,
                 DLEDWS_SWITCH_MOMENTARY_PRESS_DURATION_REGISTER},
            };
        }
    }
}
