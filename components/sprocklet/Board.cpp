#include "Board.h"
#include "Bus.h"

#ifdef USE_ESP32
#include <driver/gpio.h>
#else
#include <Arduino.h>
#endif

namespace esphome
{
    namespace sprocklet
    {
        // Pins from sprocklets_spec/hardware/controllers.md
        SprockletBoard::SprockletBoard(SprockletBoardType type)
        {
            switch (type)
            {
            case SprockletESPH2:
                _sda = 10;
                _scl = 11;
                _cpgm = 12;
                break;
            case SprockletESP12:
            default:
                _sda = 4;
                _scl = 5;
                _cpgm = 2;
                break;
            }
        }

        void SprockletBoard::begin()
        {
            cpgm(false); // before it becomes an output
#ifdef USE_ESP32
            gpio_set_direction((gpio_num_t)_cpgm, GPIO_MODE_OUTPUT);
#else
            pinMode(_cpgm, OUTPUT);
#endif
            Bus::begin(_sda, _scl);
        }

        void SprockletBoard::cpgm(bool high)
        {
#ifdef USE_ESP32
            gpio_set_level((gpio_num_t)_cpgm, high ? 1 : 0);
#else
            digitalWrite(_cpgm, high ? HIGH : LOW);
#endif
        }

        bool SprockletBoard::write8(uint8_t address, uint8_t registerNum, uint8_t value)
        {
            return Bus::write8(address, registerNum, value);
        }

        bool SprockletBoard::read8(uint8_t address, uint8_t registerNum, uint8_t &value)
        {
            return Bus::read8(address, registerNum, value);
        }

        bool SprockletBoard::read16(uint8_t address, uint8_t registerNum, uint16_t &value)
        {
            return Bus::read16(address, registerNum, value);
        }
    }
}
