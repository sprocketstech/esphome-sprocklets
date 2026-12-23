#include "Registers.h"

#include <stdint.h>

namespace
{
#include "G-LED-5V.v1.h"
}

namespace esphome
{
    namespace sprocklet
    {
        namespace led5v
        {
            const Registers REGISTERS_V1 = {
                DLED5V_DEVICE_VERSION,
                DLED5V_LED_STATE_REGISTER,
                DLED5V_LED_EFFECT_REGISTER,
                DLED5V_LED_BRIGHTNESS_REGISTER,
                DLED5V_SWITCH_ACTION_REGISTER,
                {DLED5V_SWITCH_TYPE_REGISTER,
                 DLED5V_SWITCH_AGE_REGISTER,
                 DLED5V_SWITCH_TOGGLE_STATE_REGISTER,
                 DLED5V_SWITCH_MOMENTARY_CLICK_COUNT_REGISTER,
                 DLED5V_SWITCH_MOMENTARY_PRESS_DURATION_REGISTER},
            };
        }
    }
}
