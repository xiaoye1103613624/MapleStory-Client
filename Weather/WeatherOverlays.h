//////////////////////////////////////////////////////////////////////////////////
// 天气氛围层（2026-12-18）：用新增的半透明整屏动画素材（雪幕/雨幕/雾）叠加真实氛围。
// 与 WeatherFx 的程序化粒子互补：粒子管"点"，本层管"面/整体气氛"。
// 素材通过 orange-wz 从 G1/G2/G4 生成到 staging；未入库时本模块零开销、零绘制。
// 加载用 nl::img_file::open_single（与 effect_img 同后端），不依赖 Effect 合并根。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../Graphics/Animation.h"
#include "WeatherTypes.h"

#include <cstdint>
#include <memory>

#ifdef USE_NX
#include <nlnx/wz.hpp>
#endif

namespace ms
{
	namespace weather
	{
		class Overlays
		{
		public:
			static Overlays& get();

			// 每帧推进动画（anim.update）。
			void update(uint16_t timestep);
			// 前景层：角色之后、夜色蒙版之前，全屏 cover 拉伸（雪幕/雨幕/雾）。
			void draw_front(double viewx, double viewy) const;
			// 天空层：地图背景之前，暗乌云(G3)/晴暖光柱(G5)。
			void draw_sky(double viewx, double viewy) const;
			// 换线/断线：释放动画与文件句柄。
			void clear();

		private:
			Overlays() = default;
			void ensure();
			// 单帧或动画层共用：按 target alpha + 加色/普通混合画一张 cover。
			void draw_layer(int idx, float target, bool additive) const;

			enum Index {
				OV_SNOW = 0, OV_RAIN, OV_FOG,        // 前景
				OV_STORMCLOUD, OV_SUNGLOW,           // 天空
				OV_COUNT
			};
#ifdef USE_NX
			std::unique_ptr<nl::img_file> files_[OV_COUNT];
#endif
			Animation anims_[OV_COUNT];
			bool loaded_[OV_COUNT] = {};
			bool tried_ = false;
		};
	}
}
