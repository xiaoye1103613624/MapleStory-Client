//////////////////////////////////////////////////////////////////////////////////
// 主导阵风：数值锚定 weatherwind.cpp（GUST/SPREAD/沙暴与暴雪下限）。
//////////////////////////////////////////////////////////////////////////////////
#include "WeatherWind.h"
#include "WeatherState.h"

#include <cmath>
#include <algorithm>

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
			wind_base_ = 0;
			wind_now_ = 0;
			token_ = 0;
			sky_ = Sky::CLEAR;
			phase_ms_ = 0;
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
			// 2026-12-20：EL_WIND（大风现象强度）可在晴天也起风（原先只按 sky 门禁）。
			const uint8_t el_wind = st.element(EL_WIND);
			if (!sky_blows(sky) && el_wind == 0)
			{
				have_ = false;
				wind_base_ = 0;
				wind_now_ = 0;
				sky_ = sky;
				return;
			}
			// 现象强度也进 token 派生：EL_WIND 变化会重滚风力（否则同 sky 下改强度不生效）。
			const uint32_t tok = st.sky_token() ^ (static_cast<uint32_t>(sky) * 0x9E3779B9u)
				^ (static_cast<uint32_t>(el_wind) * 0x85EBCA6Bu);
			if (have_ && token_ == tok && sky_ == sky)
				return;

			uint32_t u = mix(tok);
			if (sky == Sky::SANDSTORM)
			{
				const int dir = (u & 1u) ? 1 : -1;
				u = mix(u + 0xA511E9B3u);
				wind_base_ = dir * (kSandGustMin
					+ static_cast<int>(u % static_cast<uint32_t>(kSandGustMax - kSandGustMin + 1)));
			}
			else if (sky == Sky::BLIZZARD)
			{
				const int dir = (u & 1u) ? 1 : -1;
				u = mix(u + 0x2545F491u);
				wind_base_ = dir * (kBlizzGustMin
					+ static_cast<int>(u % static_cast<uint32_t>(kWindGustMax - kBlizzGustMin + 1)));
			}
			else
			{
				wind_base_ = static_cast<int>(u % static_cast<uint32_t>(2 * kWindGustMax + 1)) - kWindGustMax;
			}
			// EL_WIND 1..3 直接放大风力（善天也能有大风），上限 3 倍。
			if (el_wind > 0)
			{
				const float boost = 1.0f + 0.7f * static_cast<float>(el_wind);
				wind_base_ = static_cast<int>(wind_base_ * boost);
				if (wind_base_ == 0) wind_base_ = (u & 1u) ? static_cast<int>(100 * boost) : static_cast<int>(-100 * boost);
			}
			token_ = tok;
			sky_ = sky;
			have_ = true;
			// 首次/换天直接到位，避免粒子从 0 渐渐飘起（进图 SNAP 语义）。
			wind_now_ = wind_base_;
		}

		void Wind::update(uint16_t timestep)
		{
			ensure();
			phase_ms_ += timestep;
			if (!have_)
			{
				wind_now_ = 0;
				return;
			}
			// 真实阵风 = 基准风向 + 低频起伏（两个不同周期正弦叠加，避免机械重复）。
			// 2026-12-20：再叠一个 ~90s 的极慢翻转（幅度 0.55）：真实风向会缓慢换向，
			// 不会永远"往左减速往右加速"。翻转幅度 <1 保证主体风向仍在，只是周期性减弱/短时反向。
			const float mag = static_cast<float>(std::abs(wind_base_));
			const float swell = std::sin(phase_ms_ / 2300.0f) * 0.28f
				+ std::sin(phase_ms_ / 900.0f + 1.7f) * 0.12f;
			const float reversal = std::sin(phase_ms_ / 90000.0f + 0.7f) * 0.55f;
			const float target = static_cast<float>(wind_base_) * (1.0f + swell + reversal);
			// 缓变趋近，避免抖动；-300..300 → 每帧最多追 6。
			const float diff = target - static_cast<float>(wind_now_);
			const float step = 6.0f * static_cast<float>(timestep) / 8.0f;
			wind_now_ += diff > step ? static_cast<int>(step)
				: (diff < -step ? -static_cast<int>(step) : static_cast<int>(diff));
			(void)mag;
		}

		int Wind::force_level() const
		{
			ensure();
			const int mag = std::abs(wind_now_);
			if (mag < 60) return 0;       // 微风
			if (mag < 150) return 1;      // 轻风
			if (mag < 320) return 2;      // 强风
			return 3;                     // 狂风（沙暴/暴雪）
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
