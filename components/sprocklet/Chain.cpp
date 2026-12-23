#include "Chain.h"

#include <algorithm>

namespace esphome
{
    namespace sprocklet
    {
        // All from sprocklets_spec/protocol/i2c.md
        static const uint8_t PROGRAM_ADDRESS = 0x0A;
        static const uint8_t ADDRESS_OFFSET = 0x10;
        static const uint8_t DEVICE_ID_REGISTER = 0;
        static const uint8_t DEVICE_VERSION_REGISTER = 2;
        static const uint32_t RESET_LOW_MS = 10;
        static const uint32_t RETRY_MS = 5;
        static const uint32_t ASSIGN_TIMEOUT_MS = 200;
        static const uint8_t VERIFY_TRIES = 10;
        static const uint8_t CONFIRM_TRIES = 3;
        static const uint32_t CHECK_MS = 1000;
        static const uint32_t OFFLINE_RETRY_MS = 30000;
        static const uint8_t LOOP_RESETS = 3;
        static const uint32_t LOOP_WINDOW_MS = 60000;
        static const uint32_t HOLD_MS = 600000;
        static const uint32_t HOUR_MS = 3600000;

        static const uint32_t POLL_MS = 500;
        static const size_t MAX_RESETS = 60; // enough for any threshold; the oldest are dropped

        uint8_t Chain::addressOf(uint8_t index) const { return _cogs[index].address; }

        bool Chain::answers(uint8_t index)
        {
            uint8_t value = 0;
            return _port.read8(addressOf(index), SPROCKLET_SET_ADDRESS_REGISTER, value) && value == addressOf(index);
        }

        void Chain::enter(State state, uint32_t now)
        {
            _state = state;
            _entered = _nextTry = now;
            _tries = 0;
        }

        void Chain::start(uint32_t now)
        {
            // In order from ADDRESS_OFFSET, skipping the reserved ones
            uint8_t next = ADDRESS_OFFSET;
            for (Cog &c : _cogs)
            {
                while (std::find(_reserved.begin(), _reserved.end(), next) != _reserved.end())
                {
                    ++next;
                }
                c.address = next++;
            }
            resetChain(now);
        }

        void Chain::resetChain(uint32_t now)
        {
            detachFrom(0);
            _port.cpgm(false);
            enter(RESET, now);
        }

        void Chain::detachFrom(uint8_t index)
        {
            for (size_t i = index; i < _cogs.size(); ++i)
            {
                _cogs[i].status = OFFLINE;
                _cogs[i].cog->detach();
            }
            if (_present > index)
            {
                _present = index;
            }
        }

        void Chain::assign(uint8_t index, uint32_t now)
        {
            if (index >= _cogs.size())
            {
                finish(now);
                return;
            }
            _index = index;
            _reassigned = false;
            enter(ASSIGN, now);
        }

        void Chain::assignFailed(uint32_t now)
        {
            if (_index < _resetBelow)
            {
                _resetBelow = 0;
                resetChain(now);
                return;
            }
            finish(now);
        }

        bool Chain::identify(uint32_t now)
        {
            Cog &c = _cogs[_index];
            uint16_t deviceId = 0;
            uint16_t version = 0;
            if (!_port.read16(addressOf(_index), DEVICE_ID_REGISTER, deviceId) ||
                !_port.read16(addressOf(_index), DEVICE_VERSION_REGISTER, version))
            {
                return false;
            }
            // The next cog is released whatever this one is, so carry on past one we can't use.
            _present = _index + 1;
            if (deviceId != c.cog->deviceId())
            {
                c.status = WRONG_DEVICE;
            }
            else if (!c.cog->useVersion(version))
            {
                c.status = UNKNOWN_VERSION;
            }
            else
            {
                c.status = ONLINE;
                c.cog->attach(addressOf(_index), c.hold);
            }
            assign(_index + 1, now);
            return true;
        }

        void Chain::finish(uint32_t now)
        {
            _settled = true;
            _resetBelow = 0;
            _lastCheck = _lastPoll = _lastRetry = now;
            enter(RUN, now);
            updateFault();
        }

        void Chain::resetDetected(uint8_t index, uint32_t now)
        {
            if (_resets.size() >= MAX_RESETS)
            {
                _resets.erase(_resets.begin());
            }
            _resets.push_back(now);
            Cog &c = _cogs[index];
            _lastResetPosition = c.cog->position();

            if (c.recentResets == 0 || now - c.firstReset > LOOP_WINDOW_MS)
            {
                c.recentResets = 0;
                c.firstReset = now;
            }
            ++c.recentResets;
            c.lastReset = now;
            // The user may have released it already; a new loop holds it again.
            c.hold = c.cog->held() || c.recentResets >= LOOP_RESETS;

            _resetBelow = _present;
            detachFrom(index);
            assign(index, now);
        }

        void Chain::updateFault()
        {
            _fault = false;
            for (const Cog &c : _cogs)
            {
                _fault = _fault || c.status != ONLINE || c.cog->held();
            }
        }

        void Chain::run(uint32_t now)
        {
            for (Cog &c : _cogs)
            {
                if (c.hold && !c.cog->held() && c.status == ONLINE)
                {
                    c.hold = false; // released by the user
                    c.recentResets = 0;
                }
                if (c.hold && now - c.lastReset >= HOLD_MS)
                {
                    c.hold = false;
                    c.recentResets = 0;
                    c.cog->release();
                }
            }
            updateFault();

            for (uint8_t i = 0; i < _present; ++i)
            {
                if (_cogs[i].cog->busFailed())
                {
                    _index = i;
                    enter(CONFIRM, now);
                    return;
                }
            }

            if (_present > 0 && now - _lastCheck >= CHECK_MS)
            {
                _lastCheck = now;
                // Any reset in the chain also resets the last cog.
                _index = _present - 1;
                if (!answers(_index))
                {
                    enter(CONFIRM, now);
                    _nextTry = now + RETRY_MS;
                    return;
                }
            }

            if (_present < _cogs.size() && now - _lastRetry >= OFFLINE_RETRY_MS)
            {
                _lastRetry = now;
                if (_present == 0)
                {
                    resetChain(now);
                }
                else
                {
                    assign(_present, now);
                    if (answers(_present))
                    {
                        enter(VERIFY, now); // it has its address, but we missed the acknowledge
                    }
                }
                return;
            }

            if (now - _lastPoll >= POLL_MS)
            {
                _lastPoll = now;
                for (Cog &c : _cogs)
                {
                    if (c.status == ONLINE && !c.cog->busFailed())
                    {
                        c.cog->poll();
                    }
                }
            }
        }

        void Chain::tick(uint32_t now)
        {
            while (!_resets.empty() && now - _resets.front() >= HOUR_MS)
            {
                _resets.erase(_resets.begin());
            }
            if (_state == RUN)
            {
                run(now);
                return;
            }
            if ((int32_t)(now - _nextTry) < 0)
            {
                return;
            }
            _nextTry = now + RETRY_MS;

            switch (_state)
            {
            case RESET:
                if (now - _entered >= RESET_LOW_MS)
                {
                    _port.cpgm(true);
                    assign(0, now);
                }
                break;

            case ASSIGN:
                if (_port.write8(PROGRAM_ADDRESS, SPROCKLET_SET_ADDRESS_REGISTER, addressOf(_index)))
                {
                    enter(VERIFY, now);
                }
                else if (now - _entered >= ASSIGN_TIMEOUT_MS)
                {
                    assignFailed(now);
                }
                break;

            case VERIFY:
                if (answers(_index) && identify(now))
                {
                    break;
                }
                if (++_tries >= VERIFY_TRIES)
                {
                    if (_reassigned)
                    {
                        assignFailed(now);
                    }
                    else
                    {
                        _reassigned = true;
                        enter(ASSIGN, now);
                    }
                }
                break;

            case CONFIRM:
                if (answers(_index))
                {
                    // A glitch: send again what didn't arrive.
                    Sprocklet *cog = _cogs[_index].cog;
                    enter(RUN, now);
                    if (cog->busFailed())
                    {
                        cog->clearBusFailure();
                        cog->sync();
                    }
                }
                else if (++_tries >= CONFIRM_TRIES)
                {
                    _index = 0;
                    enter(SCAN, now);
                }
                break;

            case SCAN:
                if (answers(_index))
                {
                    if (++_index >= _present)
                    {
                        enter(RUN, now); // everything is back
                    }
                    else
                    {
                        enter(SCAN, now);
                    }
                }
                else if (++_tries > CONFIRM_TRIES)
                {
                    resetDetected(_index, now);
                }
                break;

            case RUN:
                break;
            }
        }

        std::string Chain::detail() const
        {
            for (const Cog &c : _cogs)
            {
                std::string cause;
                if (c.status == OFFLINE)
                {
                    cause = "offline";
                }
                else if (c.status == WRONG_DEVICE)
                {
                    cause = "wrong device";
                }
                else if (c.status == UNKNOWN_VERSION)
                {
                    cause = "unsupported version " + std::to_string(c.cog->version());
                }
                else if (c.cog->held())
                {
                    cause = "reset loop";
                }
                if (_fault && !cause.empty())
                {
                    return "cog " + std::to_string(c.cog->position()) + ": " + cause;
                }
            }
            if (unstable())
            {
                return "cog " + std::to_string(_lastResetPosition) + ": repeated resets";
            }
            return "OK";
        }
    }
}
