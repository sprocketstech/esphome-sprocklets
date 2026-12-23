#pragma once
#include <stdint.h>
#include <string>

#include "sprocklets.h"

namespace esphome
{
    namespace sprocklet
    {
        // Controller side of one cog.
        class Sprocklet
        {
        public:
            Sprocklet(const char *id, int position) : _id(id), _position(position)
            {
            }
            virtual ~Sprocklet() {}

            uint8_t address() const { return _address; }
            bool addressed() const { return _address != SPROCKET_UNADDRESSED; }
            uint8_t position() const { return _position; }
            const char *id() const { return _id.c_str(); }

            // The cog answers at this address and has its default settings: send all of ours.
            // With held, send only what turns its load off (it was stuck in a reset loop).
            void attach(uint8_t address, bool held)
            {
                _address = address;
                _held = held;
                _busFailed = false;
                if (held)
                {
                    onLoadOff();
                }
                else
                {
                    onRestore();
                }
            }

            // The cog stopped answering.
            void detach()
            {
                _address = SPROCKET_UNADDRESSED;
                _busFailed = false;
                onDetach();
            }

            bool held() const { return _held; }
            void release()
            {
                if (_held)
                {
                    _held = false;
                    if (addressed())
                    {
                        onRestore();
                    }
                }
            }

            // A transaction with this cog failed since the last call to clearBusFailure().
            bool busFailed() const { return _busFailed; }
            void clearBusFailure() { _busFailed = false; }

            // Pass every bus result through here, so the controller checks the chain after a failure.
            bool check(bool ok)
            {
                _busFailed = _busFailed || !ok;
                return ok;
            }

            virtual uint16_t deviceId() = 0;

            // The cog runs firmware with this device_version. Use its registers from now on.
            // False if we don't know them: the cog is then left alone.
            bool useVersion(uint16_t version)
            {
                _version = version;
                return selectRegisters(version);
            }
            // Last version read from the cog; 0 = none yet.
            uint16_t version() const { return _version; }

            // Called about twice a second while the cog is addressed.
            virtual void poll() {}
            // Send whatever is still waiting to be sent.
            virtual void sync() {}

        protected:
            // Pick the register map for this device_version; false if there is none.
            virtual bool selectRegisters(uint16_t version) = 0;
            virtual void onRestore() = 0;
            virtual void onLoadOff() = 0;
            virtual void onDetach() {}

            // Settings may be written now.
            bool writable() const { return addressed() && !_held; }
        private:
            std::string _id;
            uint8_t _address{SPROCKET_UNADDRESSED};
            uint8_t _position;
            uint16_t _version{0};
            bool _held{false};
            bool _busFailed{false};
        };
    }
}
