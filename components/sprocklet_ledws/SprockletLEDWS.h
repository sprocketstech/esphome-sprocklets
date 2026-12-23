#pragma once

#include "esphome/core/component.h"
#include "esphome/components/light/addressable_light.h"
#include "esphome/components/sprocklet/DirtyValue.h"
#include "esphome/components/sprocklet/Sprocklet.h"
#include "esphome/components/sprocklet_switch/SprockletSwitch.h"

#include "Registers.h"
// Newest version known here, for the device ID and the enums
#include "G-LED-WS.v1.h"

namespace esphome
{
	namespace sprocklet
	{
		namespace ledws
		{
			class SprockletLEDWS : public light::AddressableLight,
								public Sprocklet
			{
			public:
				// channels: the order in which the strip expects the colours
				SprockletLEDWS(const char *id, int position, uint8_t numLeds, light::ChannelColors channels);

				int32_t size() const override { return _numLeds; }
				uint16_t deviceId() override { return DLEDWS_DEVICE_ID; }
				void poll() override;
				void sync() override;

				light::LightTraits get_traits() override { return _pixels.channel_colors.traits(); }
				void setup() override;
				void write_state(light::LightState *state) override;
				void clear_effect_data() override { _pixels.clear_effect_data(_numLeds); }

				void setAction(DLEDWS_SW_ACTION action) { _switchAction = action; }
				void setPowerLimit(uint16_t mA) { _powerLimit = mA; }
				void setSwitch(switches::SprockletSwitch *sw) { _switch = sw; }

			protected:
				bool selectRegisters(uint16_t version) override;
				void onRestore() override;
				void onLoadOff() override;
				void onDetach() override;

			private:
				const Registers *				_registers{&REGISTERS_V1};
				void publish(DirtyValue<uint8_t> &value, uint8_t registerNum);
				uint16_t pixelBytes() const { return _numLeds * _pixels.channel_colors.bytes_per_led(); }

				const uint8_t					_numLeds;
				light::CorrectedBufferColorAccessor	_pixels;
				bool							_settingsDirty{true};	// ledType, numLeds, powerLimit
				bool							_frameDirty{false};
				uint32_t						_lastFrame{0};

				switches::SprockletSwitch *		_switch{nullptr};
				DirtyValue<uint8_t>				_ledState{1};
				DirtyValue<uint8_t>				_switchAction{DLEDWS_ACTION_NONE};
				uint16_t						_powerLimit{1500};

				// What the light was set to when the cog was held, to notice that the user changed it.
				light::LightColorValues			_heldValues;
				uint32_t						_heldEffect{0};
			};
		}
	}
}
