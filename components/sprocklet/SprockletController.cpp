#include "SprockletController.h"
#include "Bus.h"

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#include <algorithm>

namespace esphome
{
	namespace sprocklet
	{
		static const char *const TAG = "sprocklet";

		void SprockletController::setup()
		{
			// sort the vector of sprocklets in the order specified
			std::sort(_sprocklets.begin(), _sprocklets.end(), [](const Sprocklet * a, const Sprocklet * b)
			{
				return a->position() < b->position();
			});
			for (Sprocklet *cog : _sprocklets)
			{
				_chain.add(cog);
			}
			_board.begin();
			_fastLoop.start();
			_chain.start(millis());
		}

#ifdef USE_SPROCKLET_I2C
		i2c::ErrorCode SprockletController::write_readv(uint8_t address, const uint8_t *write_buffer, size_t write_count,
														uint8_t *read_buffer, size_t read_count)
		{
			switch (Bus::transfer(address, write_buffer, write_count, read_buffer, read_count))
			{
			case Bus::OK:
				return i2c::ERROR_OK;
			case Bus::NOT_ACKNOWLEDGED:
				return i2c::ERROR_NOT_ACKNOWLEDGED;
			case Bus::TIMEOUT:
				return i2c::ERROR_TIMEOUT;
			case Bus::TOO_LARGE:
				return i2c::ERROR_TOO_LARGE;
			default:
				return i2c::ERROR_UNKNOWN;
			}
		}
#endif

		void SprockletController::loop()
		{
			_chain.tick(millis());
			if (_chain.busy())
			{
				_fastLoop.start();
			}
			else
			{
				_fastLoop.stop();
				publish();
			}
		}

		void SprockletController::publish()
		{
			if (!_chain.settled())
			{
				return;
			}
			const std::string detail = _chain.detail();
			const size_t resets = _chain.resetsLastHour();
			if (_published && detail == _lastDetail && resets == _lastResets)
			{
				return;
			}
			_published = true;
			_lastDetail = detail;
			_lastResets = resets;

			for (Sprocklet *cog : _sprocklets)
			{
				if (cog->addressed())
				{
					ESP_LOGD(TAG, "  %u: %s at 0x%02x, version %u", cog->position(), cog->id(), cog->address(), cog->version());
				}
			}

			if (_chain.fault() || _chain.unstable())
			{
				ESP_LOGW(TAG, "%s (%u resets in the last hour)", detail.c_str(), (unsigned)resets);
			}
			else
			{
				ESP_LOGI(TAG, "All cogs OK (%u resets in the last hour)", (unsigned)resets);
			}
			if (_faultSensor != nullptr)
			{
				_faultSensor->publish_state(_chain.fault());
			}
			if (_unstableSensor != nullptr)
			{
				_unstableSensor->publish_state(_chain.unstable());
			}
			if (_resetsSensor != nullptr)
			{
				_resetsSensor->publish_state(resets);
			}
			if (_detailSensor != nullptr)
			{
				_detailSensor->publish_state(detail);
			}
		}

		void SprockletController::dump_config()
		{
			ESP_LOGCONFIG(TAG, "Sprocklet chain: %u cogs configured", (unsigned)_sprocklets.size());
			for (Sprocklet *cog : _sprocklets)
			{
				ESP_LOGCONFIG(TAG, "  %u: %s (device 0x%04x)", cog->position(), cog->id(), cog->deviceId());
			}
		}
	}
}
