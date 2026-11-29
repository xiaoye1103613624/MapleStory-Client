//////////////////////////////////////////////////////////////////////////////////
// 主导阵风：数值锚定 weatherwind.cpp（GUST/SPREAD/沙暴与暴雪下限）。
//////////////////////////////////////////////////////////////////////////////////
#include "WeatherWind.h"
#include "WeatherState.h"

namespace ms
{
	namespace weather
	{
		namespace
		{
			constexpr int kWindGustMax = 300;
			constexpr int kBlizzGustMin = 150;
			constexpr int kSandGustMin = 1200;
			constexpr int kSandGustMax = 1800;
			constexpr int kWindSpread = 150;
			constexpr int kSnowSpread = 90;
			constexpr int kSandSpread = 260;

			bool sky_blows(Sky sky)
			{
				return sky == Sky::LEAVES || sky == Sky::BLOSSOM
					|| sky == Sky::SNOW || sky == Sky::BLIZZARD
					|| sky == Sky::STORM || sky == Sky::OVERCAST
					|| sky == Sky::SANDSTORM || sky == Sky::RAIN;
			}

			uint32_t mix(uint32_t v)
			{
				v ^= v >> 16;
				v *= 0x7FEB352Du;
				v ^= v >> 15;
				v *= 0x846CA68Bu;
				return v ^ (v >> 16);
			}
		}

		Wind& Wind::get()
		{
			static Wind instance;
			return instance;
		}

		void Wind::clear()
		{
			have_ = false;
			wind_now_ = 0;
			token_ = 0;
			sky_ = Sky::CLEAR;
		}

		void Wind::ensure() const
		{
			const State& st = State::get();
			if (!st.has_state())
			{
				have_ = false;
				wind_now_ = 0;
				return;
			}
			const Sky sky = st.sky();
			if (!sky_blows(sky))
			{
				have_ = false;
				wind_now_ = 0;
				sky_ = sky;
				return;
			}
			const uint32_t tok = st.sky_token() ^ (static_cast<uint32_t>(sky) * 0x9E3779B9u);
			if (have_ && token_ == tok && sky_ == sky)
				return;

			uint32_t u = mix(tok);
			if (sky == Sky::SANDSTORM)
			{
				const int dir = (u & 1u) ? 1 : -1;
				u = mix(u + 0xA511E9B3u);
				wind_now_ = dir * (kSandGustMin
					+ static_cast<int>(u % static_cast<uint32_t>(kSandGustMax - kSandGustMin + 1)));
			}
			else if (sky == Sky::BLIZZARD)
			{
				const int dir = (u & 1u) ? 1 : -1;
				u = mix(u + 0x2545F491u);
				wind_now_ = dir * (kBlizzGustMin
					+ static_cast<int>(u % static_cast<uint32_t>(kWindGustMax - kBlizzGustMin + 1)));
			}
			else
			{
				wind_now_ = static_cast<int>(u % static_cast<uint32_t>(2 * kWindGustMax + 1)) - kWindGustMax;
			}
			token_ = tok;
			sky_ = sky;
			have_ = true;
		}

		int Wind::prevailing() const
		{
			ensure();
			return have_ ? wind_now_ : 0;
		}

		int Wind::spread_for(Sky sky) const
		{
			if (sky == Sky::SANDSTORM)
				return kSandSpread;
			if (sky == Sky::SNOW || sky == Sky::BLIZZARD)
				return kSnowSpread;
			if (sky_blows(sky))
				return kWindSpread;
			return 100;
		}
	}
}
