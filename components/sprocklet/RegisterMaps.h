#pragma once
#include <stddef.h>
#include <stdint.h>

namespace esphome
{
    namespace sprocklet
    {
        // A cog component knows one register map per device_version. Each map is a struct with the register
        // numbers and a `version`. Give a register that a version doesn't have the number NO_REGISTER.
        static const uint8_t NO_REGISTER = 0; // register 0 is the device ID, which nobody writes

        // The map for this version, or nullptr.
        template<typename Registers, size_t N>
        const Registers *findRegisters(const Registers *const (&maps)[N], uint16_t version)
        {
            for (const Registers *map : maps)
            {
                if (map->version == version)
                {
                    return map;
                }
            }
            return nullptr;
        }
    }
}
