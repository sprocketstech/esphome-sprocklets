#pragma once
#include <stdint.h>

namespace esphome
{
    namespace sprocklet
    {
        namespace dht01
        {
            // Follows the readings of the cog from its status and read count, which are polled.
            class ReadingTracker
            {
            public:
                enum Result : uint8_t
                {
                    NOTHING, // nothing new
                    READ,    // a new reading: read the values and the count again, then call accept()
                    LOST     // the sensor stopped working
                };

                // The cog starts from the beginning: nothing read, count 0.
                void reset()
                {
                    _known = false;
                    _lost = false;
                }

                Result update(bool ok, bool failed, uint8_t count)
                {
                    if (failed)
                    {
                        const bool report = !_lost;
                        _known = false;
                        _lost = true;
                        return report ? LOST : NOTHING;
                    }
                    if (!ok || (_known && count == _count))
                    {
                        return NOTHING;
                    }
                    _pending = count;
                    return READ;
                }

                // False if the cog changed the values while they were read: leave them for the next poll.
                bool accept(uint8_t count)
                {
                    if (count != _pending)
                    {
                        return false;
                    }
                    _count = count;
                    _known = true;
                    _lost = false;
                    return true;
                }

            private:
                bool _known{false};
                bool _lost{false};
                uint8_t _count{0};
                uint8_t _pending{0};
            };
        }
    }
}
