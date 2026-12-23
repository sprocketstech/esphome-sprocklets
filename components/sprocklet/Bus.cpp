#include "Bus.h"
#include "RegisterMaps.h"
#include "esphome/core/hal.h"

namespace esphome
{
    namespace sprocklet
    {
        BusWriter::BusWriter(uint8_t address, uint8_t registerNum) : _address(address), _register(registerNum)
        {
        }

        void BusWriter::write(uint8_t value)
        {
            _buffer[1 + _numWritten++] = value;
            if (_numWritten == SPROCKLET_BUS_BUFFER_SIZE - 1)
            {
                flush();
            }
        }

        void BusWriter::flush()
        {
            if (_numWritten == 0)
            {
                return;
            }
            _buffer[0] = _register;
            _ok = Bus::send(_address, _buffer, 1 + _numWritten) && _ok;
            delay(1);
            _register += _numWritten;
            _numWritten = 0;
        }

        bool BusWriter::end()
        {
            flush();
            return _ok;
        }

        bool Bus::send(uint8_t address, const uint8_t *data, size_t count)
        {
            return transfer(address, data, count, nullptr, 0) == OK;
        }

        bool Bus::read(uint8_t address, uint8_t registerNum, uint8_t *data, size_t count)
        {
            // One byte per read transaction: the cog prepares only one, then moves to the next register.
            bool ok = transfer(address, &registerNum, 1, data, 1) == OK;
            for (size_t i = 1; ok && i < count; ++i)
            {
                ok = transfer(address, nullptr, 0, data + i, 1) == OK;
            }
            delay(1);
            return ok;
        }

        bool Bus::read8(uint8_t address, uint8_t registerNum, uint8_t &value)
        {
            return read(address, registerNum, &value, 1);
        }

        bool Bus::read16(uint8_t address, uint8_t registerNum, uint16_t &value)
        {
            uint8_t b[2];
            if (!read(address, registerNum, b, 2))
            {
                return false;
            }
            value = (uint16_t)b[0] << 8 | b[1];
            return true;
        }

        bool Bus::read32(uint8_t address, uint8_t registerNum, uint32_t &value)
        {
            uint8_t b[4];
            if (!read(address, registerNum, b, 4))
            {
                return false;
            }
            value = (uint32_t)b[0] << 24 | (uint32_t)b[1] << 16 | (uint32_t)b[2] << 8 | b[3];
            return true;
        }

        bool Bus::write8(uint8_t address, uint8_t registerNum, uint8_t value)
        {
            if (registerNum == NO_REGISTER)
            {
                return true;
            }
            BusWriter writer(address, registerNum);
            writer.write(value);
            return writer.end();
        }

        bool Bus::write16(uint8_t address, uint8_t registerNum, uint16_t value)
        {
            if (registerNum == NO_REGISTER)
            {
                return true;
            }
            BusWriter writer(address, registerNum);
            writer.write(value >> 8);
            writer.write(value & 0xff);
            return writer.end();
        }
    }
}
