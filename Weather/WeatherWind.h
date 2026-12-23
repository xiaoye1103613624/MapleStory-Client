//////////////////////////////////////////////////////////////////////////////////
// Weather prevailing gust. Per sky+token, roll a wind direction; shared by
// particles and vegetation sway. Deterministic so all clients agree.
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "WeatherTypes.h"

#include <cstdint>

namespace ms
{
	namespace weather
	{
		class Wind
		{
		public:
			static Wind& get();

			// Prevailing gust horizontal component (pixels over a full fall). 0 in calm sky.
			int prevailing() const;

			// Per-particle lateral spread half-width (excludes prevailing wind).
			int spread_for(Sky sky) const;

			// Advance smooth gust variation each frame (real wind ebbs and flows).
			void update(uint16_t timestep);

			// Wind force level 0..3 (breeze/light/strong/gale).
			int force_level() const;

			void clear();

		private:
			Wind() = default;
			void ensure() const;

			mutable bool have_ = false;
			mutable int wind_base_ = 0;
			mutable int wind_now_ = 0;
			mutable uint32_t token_ = 0;
			mutable Sky sky_ = Sky::CLEAR;
			uint32_t phase_ms_ = 0;
		};
	}
}
