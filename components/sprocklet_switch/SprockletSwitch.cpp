#include "SprockletSwitch.h"
#include "esphome/core/log.h"

#include "esphome/components/sprocklet/Bus.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace switches
        {
            void SprockletSwitch::attach(Sprocklet *cog, const SwitchRegisters &registers)
            {
                _cog = cog;
                _registers = registers;
                _switchType.touch();
                _switchAge.touch();
                update();
            }

            void SprockletSwitch::update()
            {
                // After a failed transaction, wait until the controller has checked the chain.
                if (_cog != nullptr && !_cog->held() && !_cog->busFailed())
                {
                    publishType();
                    publishAge();
                    // read the states
                    processState();
                    processClickCount();
                    processPressDuration();
                }
            }

            void SprockletSwitch::publishType()
            {
                if (_switchType.dirty() &&
                    _cog->check(Bus::write8(_cog->address(), _registers.type, _switchType.value())))
                {
                    _switchType.clean();
                }
            }

            void SprockletSwitch::publishAge()
            {
                if (_switchAge.dirty() &&
                    _cog->check(Bus::write16(_cog->address(), _registers.age, _switchAge.value())))
                {
                    _switchAge.clean();
                }
            }

            void SprockletSwitch::processState()
            {
                uint8_t state;
                if (_cog->check(Bus::read8(_cog->address(), _registers.state, state)))
                {
                    _lastState = state == 1;
                    publish_state(_lastState.value());
                    if (_lastState.dirty())
                    {
                        ESP_LOGD("SprockletSwitch", "Got state %d from address %d", _lastState.value(), _cog->address());
                        if (_lastState.value())
                        {
                            _whenOnCallbacks.call();
                        }
                        else
                        {
                            _whenOffCallbacks.call();
                        }
                        _lastState.clean();
                    }
                }
            }

            void SprockletSwitch::processClickCount()
            {
                uint8_t clickCount;
                if (_cog->check(Bus::read8(_cog->address(), _registers.clickCount, clickCount)))
                {
                    _lastClickCount = clickCount;
                    if (_lastClickCount.dirty())
                    {
                        if (this->_clickCountSensor != nullptr)
                        {
                            this->_clickCountSensor->publish_state(_lastClickCount.value());
                        }

                        ESP_LOGD("SprockletSwitch", "Got click count %d from address %d", _lastClickCount.value(), _cog->address());
                        
                        if (_lastClickCount.value() == 1)
                        {
                            _onPressCallbacks.call();
                        }
                        if (_lastClickCount.value() == 2)
                        {
                            _onDoublePressCallbacks.call();
                        }
                        if (_lastClickCount.value() >= 3)
                        {
                            _onTriplePressCallbacks.call();
                        }
                        _lastClickCount.clean();
                    }
                }
            }

            void SprockletSwitch::processPressDuration()
            {
                uint32_t pressDuration;
                if (_cog->check(Bus::read32(_cog->address(), _registers.pressDuration, pressDuration)))
                {
                    _lastPressDuration = pressDuration;

                    if (_lastPressDuration.dirty())
                    {   
                        if (this->_pressDurationSensor != nullptr)
                        {
                            this->_pressDurationSensor->publish_state(_lastPressDuration.value());
                        }

                        ESP_LOGD("SprockletSwitch", "Got press duration %u from address %d", (unsigned)_lastPressDuration.value(), _cog->address());
                        
                        if (_lastPressDuration.value() >= _longPressThreshold)
                        {
                            _onLongPressCallbacks.call();
                        }
                        if (_lastPressDuration.value() >= _veryLongPressThreshold)
                        {
                            _onVeryLongPressCallbacks.call();
                        }
                        _lastPressDuration.clean();
                    }
                }
            }
        }
    }
}