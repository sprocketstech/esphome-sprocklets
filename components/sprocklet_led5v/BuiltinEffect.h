#pragma once
#include "SprockletLED5V.h"
#include "esphome/components/light/light_effect.h"
#include "esphome/core/automation.h"
#include "esphome/core/helpers.h"

namespace esphome
{
    namespace sprocklet
    {
        namespace led5v
        {
            // An effect that runs on the cog.
            class BuiltinEffect : public light::LightEffect
            {
            public:
                BuiltinEffect(const char *name, DLED5V_EFFECTS effect) : light::LightEffect(name), _effect(effect)
                {
                }

                void start() override { cog()->setEffect(_effect); }
                void stop() override { cog()->clearEffect(); }
                void apply() override {}
            private:
                SprockletLED5V *cog() { return static_cast<SprockletLED5V *>(state_->get_output()); }

                DLED5V_EFFECTS _effect;
            };

            template<typename... Ts> class SprockletLed5VSetEffectAction : public Action<Ts...>, public Parented<SprockletLED5V>
            {
            public:
                explicit SprockletLed5VSetEffectAction(DLED5V_EFFECTS effect) : _effect(effect) {}
            protected:
                void play(const Ts &...x) override { this->parent_->setEffect(_effect); }
            private:
                DLED5V_EFFECTS _effect;
            };
        }
    }
}
