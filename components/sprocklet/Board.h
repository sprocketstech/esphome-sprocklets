#pragma once

#include <stdint.h>
#include "Chain.h"

namespace esphome
{
    namespace sprocklet
    {
        enum SprockletBoardType
        {
            SprockletESP12, // C-ESP-12
            SprockletESPH2  // C-ESP-H2
        };

        // The controller board: where the bus and CPGM are.
        class SprockletBoard : public ChainPort
        {
        public:
            explicit SprockletBoard(SprockletBoardType type);
            void begin();

            void cpgm(bool high) override;
            bool write8(uint8_t address, uint8_t registerNum, uint8_t value) override;
            bool read8(uint8_t address, uint8_t registerNum, uint8_t &value) override;
            bool read16(uint8_t address, uint8_t registerNum, uint16_t &value) override;

        private:
            uint8_t _sda;
            uint8_t _scl;
            uint8_t _cpgm;
        };
    }
}
