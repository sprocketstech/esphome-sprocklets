#pragma once
#include <stdint.h>
#include <string.h>

namespace esphome
{
    namespace sprocklet
    {
        namespace dst01
        {
            static const uint8_t PROBES = 8;

            // Same values as GDST01_STATUS
            enum ProbeStatus : uint8_t
            {
                PROBE_EMPTY = 0, // no probe, or no reading yet
                PROBE_OK = 1
                // Anything else is an error
            };

            struct ProbeState
            {
                uint8_t readCount;
                uint8_t status[PROBES];

                bool operator==(const ProbeState &other) const
                {
                    return readCount == other.readCount && memcmp(status, other.status, PROBES) == 0;
                }
            };

            // The cog's registers, and what to do with the news. The component or a test provides them.
            // Slots count from 0. The read functions return false if the cog didn't answer.
            class ProbePort
            {
            public:
                virtual ~ProbePort() {}
                virtual bool readState(ProbeState &state) = 0;
                virtual bool readProbe(uint8_t slot, uint64_t &id, int16_t &temperature) = 0;

                virtual void onProbeFound(uint8_t slot, uint64_t id) = 0;
                virtual void onReading(uint8_t slot, uint64_t id, int16_t temperature) = 0;
                virtual void onProbeFailed(uint8_t slot, uint64_t id, uint8_t status) = 0;
                // Forgotten by the cog
                virtual void onProbeGone(uint8_t slot, uint64_t id) = 0;
            };

            // Follows the probes of the cog from its status registers and read count, which are polled.
            class ProbeTracker
            {
            public:
                // The most probes to read in one poll, to keep each poll short
                static const uint8_t PER_POLL = 3;

                // The cog starts from the beginning. Reports nothing.
                void reset() { *this = ProbeTracker(); }

                // ID of the probe in this slot; 0 = none known
                uint64_t id(uint8_t slot) const { return _ids[slot]; }

                void poll(ProbePort &port)
                {
                    ProbeState state;
                    if (!port.readState(state))
                    {
                        return;
                    }
                    const bool newReadings = !_known || state.readCount != _count;
                    _known = true;
                    _count = state.readCount;
                    for (uint8_t i = 0; i < PROBES; ++i)
                    {
                        if (state.status[i] == PROBE_EMPTY)
                        {
                            _pending[i] = false;
                            forget(port, i);
                        }
                        // The count doesn't tell whose reading is new, so read every probe that works.
                        else if (state.status[i] != _status[i] || (newReadings && state.status[i] == PROBE_OK))
                        {
                            _pending[i] = true;
                        }
                    }

                    uint8_t slots[PER_POLL];
                    uint64_t ids[PER_POLL];
                    int16_t temperatures[PER_POLL];
                    uint8_t count = 0;
                    uint8_t next = _next;
                    for (uint8_t n = 0; n < PROBES && count < PER_POLL; ++n)
                    {
                        const uint8_t slot = (_next + n) % PROBES;
                        if (!_pending[slot])
                        {
                            continue;
                        }
                        if (!port.readProbe(slot, ids[count], temperatures[count]))
                        {
                            return;
                        }
                        slots[count++] = slot;
                        next = (slot + 1) % PROBES;
                    }
                    if (count == 0)
                    {
                        return;
                    }
                    // If the cog changed anything while it was read, leave it all for the next poll.
                    ProbeState after;
                    if (!port.readState(after) || !(after == state))
                    {
                        return;
                    }
                    _next = next;
                    for (uint8_t i = 0; i < count; ++i)
                    {
                        accept(port, slots[i], ids[i], temperatures[i], state.status[slots[i]]);
                    }
                }

            private:
                void forget(ProbePort &port, uint8_t slot)
                {
                    const uint64_t old = _ids[slot];
                    _ids[slot] = 0;
                    _status[slot] = PROBE_EMPTY;
                    if (old != 0)
                    {
                        port.onProbeGone(slot, old);
                    }
                }

                void accept(ProbePort &port, uint8_t slot, uint64_t id, int16_t temperature, uint8_t status)
                {
                    if (id != _ids[slot])
                    {
                        forget(port, slot);
                        _ids[slot] = id;
                        port.onProbeFound(slot, id);
                    }
                    _pending[slot] = false;
                    _status[slot] = status;
                    if (status == PROBE_OK)
                    {
                        port.onReading(slot, id, temperature);
                    }
                    else
                    {
                        port.onProbeFailed(slot, id, status);
                    }
                }

                bool _known{false};
                uint8_t _count{0};
                uint8_t _next{0};
                bool _pending[PROBES]{};
                uint8_t _status[PROBES]{}; // last one reported
                uint64_t _ids[PROBES]{};
            };

            // Forget commands that wait to be sent. Spec: sprocklets_spec/protocol/i2c.md, "Command registers":
            // they are sent once each, and never again after a reset of the cog.
            class ForgetQueue
            {
            public:
                static const uint8_t ALL = 255;
                // The cog ignores the command for 5 s after it gets its address.
                static const uint32_t GUARD_MS = 6000;

                // The cog has just got its address. Drops what is waiting; true if there was anything.
                bool restart(uint32_t now)
                {
                    const bool dropped = waiting();
                    _all = false;
                    _slots = 0;
                    _start = now;
                    _guard = true;
                    return dropped;
                }

                void add(uint8_t slot) { _slots |= 1 << slot; }
                void addAll() { _all = true; }
                bool waiting() const { return _all || _slots != 0; }

                // The value to write now; 0 = nothing. Call sent() when the cog has acknowledged it.
                uint8_t next(uint32_t now)
                {
                    if (_guard && now - _start < GUARD_MS)
                    {
                        return 0;
                    }
                    _guard = false;
                    if (_all)
                    {
                        return ALL;
                    }
                    for (uint8_t i = 0; i < PROBES; ++i)
                    {
                        if (_slots & (1 << i))
                        {
                            return i + 1;
                        }
                    }
                    return 0;
                }

                void sent(uint8_t value)
                {
                    if (value == ALL)
                    {
                        _all = false;
                        _slots = 0;
                    }
                    else
                    {
                        _slots &= ~(1 << (value - 1));
                    }
                }

            private:
                bool _all{false};
                bool _guard{true};
                uint8_t _slots{0};
                uint32_t _start{0};
            };
        }
    }
}
