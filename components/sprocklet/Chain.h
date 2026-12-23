#pragma once
#include <stdint.h>
#include <string>
#include <vector>

#include "Sprocklet.h"

namespace esphome
{
    namespace sprocklet
    {
        // The wires the chain needs; a board or a test provides them.
        class ChainPort
        {
        public:
            virtual ~ChainPort() {}
            virtual void cpgm(bool high) = 0;
            virtual bool write8(uint8_t address, uint8_t registerNum, uint8_t value) = 0;
            virtual bool read8(uint8_t address, uint8_t registerNum, uint8_t &value) = 0;
            virtual bool read16(uint8_t address, uint8_t registerNum, uint16_t &value) = 0;
        };

        // Addresses the cogs, watches for cogs that reset, and brings them back.
        // Spec: sprocklets_spec/protocol/i2c.md, "Address programming" and "Monitoring and recovery".
        // tick() never waits; it does at most a few bus transactions per call.
        class Chain
        {
        public:
            explicit Chain(ChainPort &port) : _port(port) {}

            // In chain order. Not after start().
            void add(Sprocklet *cog) { _cogs.push_back({cog}); }
            // Another device on the bus has this address: no cog gets it. Not after start().
            void reserve(uint8_t address) { _reserved.push_back(address); }
            void start(uint32_t now);
            void tick(uint32_t now);

            // Addressing or recovery is running; call tick() as often as possible.
            bool busy() const { return _state != RUN; }
            // False until the first address programming is done.
            bool settled() const { return _settled; }

            void setResetThreshold(uint8_t threshold) { _threshold = threshold; }
            // Valid as of the last time the chain wasn't busy, so a normal recovery doesn't show.
            bool fault() const { return _fault; }
            bool unstable() const { return _resets.size() >= _threshold; }
            size_t resetsLastHour() const { return _resets.size(); }
            std::string detail() const;

        private:
            enum State : uint8_t
            {
                RESET,    // CPGM low
                ASSIGN,   // writing an address to 0x0A until a cog takes it
                VERIFY,   // waiting for the cog to answer at its address
                RUN,
                CONFIRM,  // a check failed; is it real?
                SCAN      // looking for the first cog that is gone
            };
            enum Status : uint8_t
            {
                OFFLINE,
                WRONG_DEVICE,
                UNKNOWN_VERSION,
                ONLINE
            };
            struct Cog
            {
                Sprocklet *cog;
                uint8_t address{0};
                Status status{OFFLINE};
                uint8_t recentResets{0};   // at this position, each within LOOP_WINDOW_MS of the first
                uint32_t firstReset{0};
                uint32_t lastReset{0};
                bool hold{false};
            };

            uint8_t addressOf(uint8_t index) const;
            bool answers(uint8_t index);
            void enter(State state, uint32_t now);
            void resetChain(uint32_t now);
            void assign(uint8_t index, uint32_t now);
            void assignFailed(uint32_t now);
            bool identify(uint32_t now);
            void finish(uint32_t now);
            void resetDetected(uint8_t index, uint32_t now);
            void detachFrom(uint8_t index);
            void updateFault();
            void run(uint32_t now);

            ChainPort &_port;
            std::vector<Cog> _cogs;
            std::vector<uint8_t> _reserved;
            std::vector<uint32_t> _resets;  // times of the reset events in the last hour
            uint8_t _lastResetPosition{0};
            uint8_t _threshold{3};

            State _state{RUN};
            uint32_t _entered{0};
            uint32_t _nextTry{0};
            uint8_t _tries{0};
            uint8_t _index{0};        // cog being worked on
            uint8_t _present{0};      // cogs 0 to _present - 1 have an address
            bool _reassigned{false};
            // Positions below this worked until the current incident; failing to bring one back is worth
            // the one full reset. 0 = used up, or no incident.
            uint8_t _resetBelow{0};
            bool _settled{false};
            bool _fault{false};
            uint32_t _lastCheck{0};
            uint32_t _lastPoll{0};
            uint32_t _lastRetry{0};
        };
    }
}
