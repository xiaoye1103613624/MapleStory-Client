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

			void clear();

		private:
			Wind() = default;
			void ensure() const;

			mutable bool have_ = false;
			mutable int wind_now_ = 0;
			mutable uint32_t token_ = 0;
			mutable Sky sky_ = Sky::CLEAR;
		};
	}
}
