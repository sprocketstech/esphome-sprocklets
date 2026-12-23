#pragma once

#include "esphome/core/component.h"
#include "esphome/components/light/light_output.h"
#include "esphome/components/light/light_state.h"
#include "esphome/components/sprocklet/DirtyValue.h"
#include "esphome/components/sprocklet/Sprocklet.h"
#include "esphome/components/sprocklet_switch/SprockletSwitch.h"

#include "Registers.h"
// Newest version known here, for the device ID and the enums
#include "G-LED-5V.v1.h"

namespace esphome
{
	namespace sprocklet
	{
		namespace led5v
		{
			class SprockletLED5V : public light::LightOutput,
								public Component,
								public Sprocklet
			{
			public:
				SprockletLED5V(const char *id, int position);

				uint16_t deviceId() override { return DLED5V_DEVICE_ID; }
				void poll() override;
				void sync() override;

				light::LightTraits get_traits() override;
				void setup_state(light::LightState *state) override;
				void write_state(light::LightState *state) override;

				// Effect to run while no light effect is selected.
				void setDefaultEffect(DLED5V_EFFECTS effect) { _defaultEffect = effect; _effect = effect; }
				void setEffect(DLED5V_EFFECTS effect);
				void clearEffect() { setEffect(_defaultEffect); }
				void setAction(DLED5V_SW_ACTION action) { _switchAction = action; }
				void setSwitch(switches::SprockletSwitch *sw) { _switch = sw; }

			protected:
				bool selectRegisters(uint16_t version) override;
				void onRestore() override;
				void onLoadOff() override;
				void onDetach() override;

			private:
				const Registers *				_registers{&REGISTERS_V1};
				void publish(DirtyValue<uint8_t> &value, uint8_t registerNum);

				light::LightState *				_state{nullptr};
				switches::SprockletSwitch *		_switch{nullptr};

				DirtyValue<uint8_t>				_ledState{1};
				DirtyValue<uint8_t> 			_brightness{255};
				DirtyValue<uint8_t>		 		_effect{DLED5V_EFFECT_STATIC};
				DirtyValue<uint8_t> 			_switchAction{DLED5V_ACTION_NONE};
				DLED5V_EFFECTS					_defaultEffect{DLED5V_EFFECT_STATIC};

				// What the light was set to when the cog was held, to notice that the user changed it.
				light::LightColorValues			_heldValues;
			};
		}
	}
}
