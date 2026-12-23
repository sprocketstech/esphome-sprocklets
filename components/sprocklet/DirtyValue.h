#pragma once
#include <stdint.h>

namespace esphome
{
    namespace sprocklet
    {
        // A value that has to reach a cog. It stays dirty until clean() confirms it got there.
        template<typename T>
        class DirtyValue
        {
        public:
            DirtyValue(const T & initial, bool dirty = true) : _value(initial), _isDirty(dirty)
            {
            }

            T value() const { return _value; }
            bool dirty() const { return _isDirty; }
            void clean() { _isDirty = false; }
            void touch() { _isDirty = true; }

            DirtyValue& operator =(const T& v)
            {
                // Setting the same value again must not drop an earlier change that wasn't sent yet.
                _isDirty = _isDirty || _value != v;
                _value = v;
                return *this;
            }

        private:
            T _value;
            bool _isDirty;
        };
    }
}
