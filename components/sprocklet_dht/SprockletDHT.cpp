#include "SprockletDHT.h"

#include "esphome/components/sprocklet/Bus.h"
#include "esphome/core/log.h"

#include <cmath>

namespace esphome
{
    namespace sprocklet
    {
        namespace dht01
        {
            static const char *const TAG = "sprocklet.dht";

            // Every device_version this component can drive.
            static const Registers *const REGISTER_MAPS[] = {&REGISTERS_V1};

            bool SprockletDHT::selectRegisters(uint16_t version)
            {
                const Registers *map = findRegisters(REGISTER_MAPS, version);
                if (map != nullptr)
                {
                    _registers = map;
                }
                return map != nullptr;
            }

            void SprockletDHT::publish(DirtyValue<uint8_t> &value, uint8_t registerNum)
            {
                if (writable() && value.dirty() && check(Bus::write8(address(), registerNum, value.value())))
                {
                    value.clean();
                }
            }

            void SprockletDHT::sync()
            {
                publish(_model, _registers->sensorType);
                publish(_interval, _registers->interval);
            }

            void SprockletDHT::poll()
            {
                if (!writable() || _model.dirty())
                {
                    return;
                }
                uint8_t status, count;
                if (!check(Bus::read8(address(), _registers->status, status)) ||
                    !check(Bus::read8(address(), _registers->readCount, count)))
                {
                    return;
                }
                const bool failed = status == GDHT01_STATUS_NO_RESPONSE || status == GDHT01_STATUS_BAD_DATA;
                switch (_tracker.update(status == GDHT01_STATUS_OK, failed, count))
                {
                case ReadingTracker::LOST:
                    ESP_LOGW(TAG, "Cog %u: %s", position(),
                             status == GDHT01_STATUS_NO_RESPONSE ? "the sensor doesn't answer"
                                                                 : "bad data from the sensor; check 'model'");
                    publishValues(NAN, NAN);
                    break;
                case ReadingTracker::READ:
                {
                    uint16_t temperature, humidity;
                    if (check(Bus::read16(address(), _registers->temperature, temperature)) &&
                        check(Bus::read16(address(), _registers->humidity, humidity)) &&
                        check(Bus::read8(address(), _registers->readCount, count)) && _tracker.accept(count))
                    {
                        publishValues(static_cast<int16_t>(temperature) / 10.0f, humidity / 10.0f);
                    }
                    break;
                }
                case ReadingTracker::NOTHING:
                    break;
                }
            }

            void SprockletDHT::publishValues(float temperature, float humidity)
            {
                if (_temperature != nullptr)
                {
                    _temperature->publish_state(temperature);
                }
                if (_humidity != nullptr)
                {
                    _humidity->publish_state(humidity);
                }
            }

            void SprockletDHT::onRestore()
            {
                _tracker.reset();
                _model.touch();
                _interval.touch();
                sync();
            }

            void SprockletDHT::onDetach()
            {
                publishValues(NAN, NAN);
            }
        }
    }
}
