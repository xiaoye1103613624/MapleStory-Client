//////////////////////////////////////////////////////////////////////////////////
// 天气主导阵风（对齐 bundle weatherwind.cpp）：按 sky+token 滚一次风向，
// 供粒子斜落与草木摇摆共用。sky/token 变化时重滚；同区客户端一致。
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

			// 当前主导阵风水平分量（像素/整段下落）。静天/非吹风天空为 0。
			int prevailing() const;

			// 粒子横向扰动半幅（不含主导阵风）。
			int spread_for(Sky sky) const;

			// 2026-12-18：每帧推进阵风缓变（真实阵风有起伏，不是恒定值）。
			// 用 skyToken + 时间相位生成确定性的低频起伏，全客户端一致。
			void update(uint16_t timestep);

			// 风力等级 0..3（微/轻/强/狂），供 HUD、草木、迎风减速共用。
			int force_level() const;

			void clear();

		private:
			Wind() = default;
			void ensure() const;

			mutable bool have_ = false;
			mutable int wind_base_ = 0;      // 目标阵风（sky/token 决定）
			mutable int wind_now_ = 0;       // 当前阵风（缓变趋近 base + 正弦起伏）
			mutable uint32_t token_ = 0;
			mutable Sky sky_ = Sky::CLEAR;
			uint32_t phase_ms_ = 0;          // 本地相位（阵风起伏）
		};
		};
	}
}
