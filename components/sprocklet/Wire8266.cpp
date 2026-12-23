// The bus on an ESP8266, with the Arduino Wire library
#ifdef USE_ESP8266
#include "Bus.h"
#include "esphome/core/defines.h"
#include <Arduino.h>
#include <Wire.h>

namespace esphome
{
    namespace sprocklet
    {
#if defined(I2C_BUFFER_LENGTH)
        static const size_t WIRE_BUFFER_BYTES = I2C_BUFFER_LENGTH;
#else
        static const size_t WIRE_BUFFER_BYTES = BUFFER_LENGTH;
#endif
        static uint8_t sdaPin;
        static uint8_t sclPin;

        bool Bus::begin(uint8_t sda, uint8_t scl)
        {
            sdaPin = sda;
            sclPin = scl;
            Wire.begin(sda, scl);
            Wire.setClock(CLOCK_HZ);
            Wire.setClockStretchLimit(CLOCK_STRETCH_LIMIT_US);
            return true;
        }

        Bus::Result Bus::transfer(uint8_t address, const uint8_t *writeData, size_t writeCount,
                                  uint8_t *readData, size_t readCount)
        {
            if (writeCount > WIRE_BUFFER_BYTES || readCount > WIRE_BUFFER_BYTES)
            {
                return TOO_LARGE;
            }
#ifdef USE_I2C
            // There is also an ESPHome i2c: bus. Wire's pins and speed are global, so take them back.
            begin(sdaPin, sclPin);
#endif
            Result result = OK;
            if (writeCount != 0 || readCount == 0)
            {
                Wire.beginTransmission(address);
                if (writeCount != 0)
                {
                    Wire.write(writeData, writeCount);
                }
                const uint8_t status = Wire.endTransmission(readCount == 0);
                if (status != 0)
                {
                    result = status == 2 || status == 3 ? NOT_ACKNOWLEDGED : FAILED;
                }
            }
            if (result == OK && readCount != 0)
            {
                if (Wire.requestFrom(address, readCount, true) == readCount)
                {
                    for (size_t i = 0; i < readCount; ++i)
                    {
                        readData[i] = Wire.read();
                    }
                }
                else
                {
                    result = TIMEOUT;
                }
            }
            if (result != OK && readCount != 0)
            {
                // The write may have kept the bus; make sure it is released.
                Wire.beginTransmission(address);
                Wire.endTransmission(true);
            }
            return result;
        }
    }
}
#endif
