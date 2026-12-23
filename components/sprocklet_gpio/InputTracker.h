#pragma once
#include <stdint.h>

namespace esphome
{
    namespace sprocklet
    {
        namespace gpio01
        {
            // Follows a digital input from its state and change count, which are polled. The count shows
            // changes that came and went between two polls.
            class InputTracker
            {
            public:
                enum Result : uint8_t
                {
                    NOTHING, // no change, or the pin changed between the two reads: look again next time
                    CHANGED, // state() is new
                    PULSED   // it changed and is back at state()
                };

                // The cog starts counting from 0 again.
                void reset() { _known = false; }
                bool state() const { return _state; }

                Result update(bool state, uint8_t count)
                {
                    const uint8_t changes = count - _count;
                    if (_known && (state != _state) != ((changes & 1) != 0) && !_mismatch)
                    {
                        _mismatch = true;
                        return NOTHING;
                    }
                    // A mismatch that stays is not a badly timed read: start over from what the cog says.
                    const bool resync = !_known || _mismatch;
                    const bool changed = !_known || state != _state;
                    _known = true;
                    _mismatch = false;
                    _state = state;
                    _count = count;
                    if (changed)
                    {
                        return CHANGED;
                    }
                    return changes != 0 && !resync ? PULSED : NOTHING;
                }

            private:
                bool _known{false};
                bool _mismatch{false};
                bool _state{false};
                uint8_t _count{0};
            };
        }
    }
}
