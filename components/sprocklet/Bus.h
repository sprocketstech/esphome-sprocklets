#pragma once
#include <stdint.h>
#include <stddef.h>

#include "sprocklets.h"

namespace esphome
{
    namespace sprocklet
    {
        // Streams consecutive registers, split into transactions the cog's buffer can hold.
        class BusWriter
        {
        public:
            BusWriter(uint8_t address, uint8_t registerNum);
            void write(uint8_t value);
            // Sends what is left. False if any transaction failed.
            bool end();
        private:
            void flush();

            uint8_t _address{0};            // address we are writing to
            uint8_t _register{0};           // register number at the start of the buffer
            uint8_t _numWritten{0};         // keeps track of the number written past _register
            bool _ok{true};
            uint8_t _buffer[SPROCKLET_BUS_BUFFER_SIZE]; // register number, then the values
        };

        // All calls return false when the cog doesn't answer. Values are big-endian on the bus.
        class Bus
        {
        public:
            static bool begin(uint8_t sda, uint8_t scl);

            static bool read8(uint8_t address, uint8_t registerNum, uint8_t &value);
            static bool read16(uint8_t address, uint8_t registerNum, uint16_t &value);
            static bool read32(uint8_t address, uint8_t registerNum, uint32_t &value);

            // Writing to NO_REGISTER does nothing and returns true.
            static bool write8(uint8_t address, uint8_t registerNum, uint8_t value);
            static bool write16(uint8_t address, uint8_t registerNum, uint16_t value);

            enum Result : uint8_t
            {
                OK,
                NOT_ACKNOWLEDGED,
                TIMEOUT,
                TOO_LARGE,
                FAILED
            };
            // One transaction with any I2C device: write, then read after a repeated start. Either may be
            // empty; with both empty it only checks that the device answers.
            // One per platform: Wire8266.cpp, WireEsp32.cpp
            static Result transfer(uint8_t address, const uint8_t *writeData, size_t writeCount,
                                   uint8_t *readData, size_t readCount);

        private:
            friend class BusWriter;

            static const uint32_t CLOCK_HZ = 100000;
            // A G-LED-WS cog holds SCL for about 2.5 ms while it sends a frame. Much longer is a fault, and
            // the ESP8266 default (150 ms) would stall everything else.
            static const uint32_t CLOCK_STRETCH_LIMIT_US = 10000;

            static bool send(uint8_t address, const uint8_t *data, size_t count);
            static bool read(uint8_t address, uint8_t registerNum, uint8_t *data, size_t count);
        };
    }
}
