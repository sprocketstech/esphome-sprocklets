#pragma once
#include <string>
#include <vector>

#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/core/helpers.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"

#ifdef USE_SPROCKLET_I2C
#include "esphome/components/i2c/i2c_bus.h"
#endif

#include "Board.h"
#include "Chain.h"
#include "Sprocklet.h"

namespace esphome
{
	namespace sprocklet
	{
		// With `i2c:` in the YAML it is also an ESPHome I2C bus, so other components can use devices on the chain.
		class SprockletController : public Component
#ifdef USE_SPROCKLET_I2C
			, public i2c::I2CBus
#endif
		{
		public:
			explicit SprockletController(SprockletBoardType board) : _board(board) {}
			void setup() override;
			void loop() override;
			void dump_config() override;
			// Before anything that uses the bus, but after ESPHome's own I2C buses, which take the ESP32's
			// I2C ports in a fixed order. This one uses what is left.
			float get_setup_priority() const override { return setup_priority::BUS - 1.0f; }

#ifdef USE_SPROCKLET_I2C
			i2c::ErrorCode write_readv(uint8_t address, const uint8_t *write_buffer, size_t write_count,
									   uint8_t *read_buffer, size_t read_count) override;
#endif

			void register_child(Sprocklet *obj) { _sprocklets.push_back(obj); }

			void reserve_address(uint8_t address) { _chain.reserve(address); }
			void set_reset_threshold(uint8_t threshold) { _chain.setResetThreshold(threshold); }
			void set_fault_sensor(binary_sensor::BinarySensor *s) { _faultSensor = s; }
			void set_unstable_sensor(binary_sensor::BinarySensor *s) { _unstableSensor = s; }
			void set_resets_last_hour_sensor(sensor::Sensor *s) { _resetsSensor = s; }
			void set_fault_detail_sensor(text_sensor::TextSensor *s) { _detailSensor = s; }

		private:
			void publish();

			SprockletBoard _board;
			Chain _chain{_board};
			std::vector<Sprocklet *> _sprocklets;
			HighFrequencyLoopRequester _fastLoop;

			binary_sensor::BinarySensor *_faultSensor{nullptr};
			binary_sensor::BinarySensor *_unstableSensor{nullptr};
			sensor::Sensor *_resetsSensor{nullptr};
			text_sensor::TextSensor *_detailSensor{nullptr};

			bool _published{false};
			size_t _lastResets{0};
			std::string _lastDetail;
		};
	}
}
