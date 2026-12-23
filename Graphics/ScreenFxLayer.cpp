//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																				//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.										//
//																				//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of				//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the				//
//	GNU Affero General Public License for more details.							//
//																				//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
//////////////////////////////////////////////////////////////////////////////////
#include "ScreenFxLayer.h"

#include "../Constants.h"
#include "../MapleStory.h"   // LOG 宏（Release 下 void(0)，零开销）
#ifdef USE_NX
#include <nlnx/nx.hpp>       // fit 模式直接读 bitmap 帧宽高
#endif

#include <algorithm>

namespace ms
{
	void ScreenFxLayer::play(nl::node screen_node, bool fit_to_viewport)
	{
		// 防御一：screen 节点缺失/非法 → 静默 no-op（PLAN §5.6 异常防护）。
		if (!screen_node || screen_node.size() == 0)
		{
			LOG(LOG_WARN, "[ScreenFxLayer] play: empty screen node, ignored");
			return;
		}

		// 防御二：并发上限（PLAN §5.6）。只挡新增，已在播的 clip 照常播完，
		// 避免连发技能时旧演出被新演出打断（与 EffectLayer::add 的密度语义一致）。
		if (clips.size() >= MAX_CLIPS)
		{
			LOG(LOG_WARN, "[ScreenFxLayer] play: clip cap " << MAX_CLIPS << " reached, drop new");
			return;
		}

		// 关键：传整个 LIST 给 Animation，不取 extra["0"]。
		// Animation 构造 (Graphics/Animation.cpp:192-251) 按子节点名排序装载所有 bitmap 帧；
		// screen 的 48 帧中 21 个 1×1 是透明占位帧，构成 60ms delay 节奏，
		// 过滤它们会让帧序错乱（PLAN §2.4 推论 3 / §5.6 异常防护）。
		// VSkillUseEffect 的 MAX_SAFE_FRAME 校验 (SkillUseEffect.cpp:143/192) 不适用于 screen。
		ScreenClip clip;
		clip.animation = Animation(screen_node);
		clip.z = static_cast<int8_t>(screen_node["z"]);
		clip.fit = fit_to_viewport;
		clip.max_w = 0;
		clip.max_h = 0;
		clip.ref_origin = Point<int16_t>(0, 0);
		clip.ref_w = 0;
		clip.ref_h = 0;
		clip.ref_set = false;

		const size_t frames = clip.animation.get_frame_count();
		// fit 模式：预扫描段内最大帧尺寸作为多分辨率缩放基准。
		// [2026-12-16 卡死修复] 必须用已构造的 clip.animation 的只读接口读 dim/origin，
		// 绝不可再为每帧临时构造 Texture——Texture 构造会 addbitmap 上传纹理
		// (Texture.cpp:81)，技能每次施放都 play→逐帧重复上传大帧→图集/内存暴涨
		// (真机多次转技能后 Responding=false / 内存15GB 卡死)。
		// Animation 构造时已为每帧建 Texture 并 addbitmap 一次；get_dimensions_at/
		// get_origin_at(Animation.cpp:658-670) 直接读现成 frames，零副作用。
		if (fit_to_viewport)
		{
			for (size_t i = 0; i < frames; ++i)
			{
				Point<int16_t> dim = clip.animation.get_dimensions_at(i);
				if (dim.x() > clip.max_w) clip.max_w = dim.x();
				if (dim.y() > clip.max_h) clip.max_h = dim.y();
				// 取第一个有效帧(非1×1占位)的 origin/dim，draw 时精确定位帧中心到视口中心。
				if (!clip.ref_set && dim.x() > 1 && dim.y() > 1)
				{
					clip.ref_set = true;
					clip.ref_w = dim.x();
					clip.ref_h = dim.y();
					clip.ref_origin = clip.animation.get_origin_at(i);
				}
			}
		}
		clips.push_back(std::move(clip));

		LOG(LOG_INFO, "[ScreenFxLayer] play: queued clip frames=" << frames
			<< " clips=" << clips.size());
	}

	void ScreenFxLayer::update()
	{
		// 仿 EffectLayer.cpp:81-100：animation.update() 返回 true = 播完 → remove_if 移除。
		// loop=false 语义（Animation::update(timestep, false), Animation.cpp:354-457）：
		// 单向前播到末帧即冻结并返回 true，不会循环重播，符合「一次施放一次演出」。
		clips.erase(
			std::remove_if(clips.begin(), clips.end(),
				[](ScreenClip& clip)
				{
					return clip.animation.update(Constants::TIMESTEP, false);
				}),
			clips.end());
	}

	void ScreenFxLayer::draw(float alpha) const
	{
		if (clips.empty())
			return;

		// 视口尺寸实时取自 Constants（UIStateGame.cpp:125 写入 / 切档即生效）。
		const float vw = static_cast<float>(Constants::Constants::get().get_viewwidth());
		const float vh = static_cast<float>(Constants::Constants::get().get_viewheight());

		const Point<int16_t> viewport_center(
			static_cast<int16_t>(vw / 2.0f),
			static_cast<int16_t>(vh / 2.0f));

		for (const auto& clip : clips)
		{
			// 两种缩放基准（都保持宽高比 + 视口中心锚定，支持多分辨率）：
			//   - fit（高版本全屏大帧，如 1341502 effect3 1168×808、screen 1532×1100）：
			//     [2026-12-16 修正] 按视口等比放大到"恰好铺满一轴、另一轴居中"，
			//     即 scale = min(vw/max_w, vh/max_h)，不再封顶 1.0。
			//     原 min(1.0,...) 让 1920×1080 下的 1168×808 保持原尺寸只在中间一小块，
			//     违背全屏技能语义；去掉上限后各分辨率都完整铺满(高版本多分辨率适配)。
			//   - 普通（screen 既有 684 帧，如 400011027）：design 800×600 等比基准，零回归。
			float scale;
			if (clip.fit && clip.max_w > 0 && clip.max_h > 0)
			{
				scale = std::min(vw / static_cast<float>(clip.max_w), vh / static_cast<float>(clip.max_h));
			}
			else
				scale = std::min(vw / 800.0f, vh / 600.0f);

			// 只传视口中心 + scale，不自行减 origin：
			// DrawArgument::get_rectangle (DrawArgument.h:134) 内部 rlt = pos - center - origin，
			// 每帧 texture origin (Animation::get_origin_at, Animation.cpp:645-649)
			// 由 Texture::draw → get_rectangle 扣一次；design 中心 (origin.x=341=684/2)
			// 落在 viewport_center，垂直动态 origin.y 逐帧同步，无双重偏移。
			// 1×1 透明帧照常绘制（中心附近 1px，透明，无视觉影响），保持 delay 节奏。
			// [2026-12-15 中心点精确修正] get_rectangle 绘制矩形 =
			//   [scale*(pos-origin), scale*(pos-origin+dim)]，其中心 = scale*(pos-origin+dim/2)。
			// 令中心 = viewport(=vw/2,vh/2) 得：pos = origin - dim/2 + viewport/(2*scale)。
			// 该式对有 origin(如 400011027 origin=342) 与无 origin(1341502 effect3=0) 帧
			// 统一精确居中；数学验证见 _xy_test_temp/verify_center_math2.py（多分辨率全 OK）。
			// 仅 fit 模式启用（普通 screen 保持原 design 基准，零回归）。
			Point<int16_t> draw_pos = viewport_center;
			if (clip.fit && clip.ref_set && clip.ref_w > 0 && clip.ref_h > 0)
			{
				draw_pos = Point<int16_t>(
					static_cast<int16_t>(clip.ref_origin.x() - clip.ref_w / 2.0f + vw / (2.0f * scale)),
					static_cast<int16_t>(clip.ref_origin.y() - clip.ref_h / 2.0f + vh / (2.0f * scale)));
			}
			clip.animation.draw(
				DrawArgument(draw_pos, scale, scale),
				alpha);
		}
	}

	void ScreenFxLayer::clear()
	{
		clips.clear();
		LOG(LOG_INFO, "[ScreenFxLayer] clear: all clips removed");
	}
}
