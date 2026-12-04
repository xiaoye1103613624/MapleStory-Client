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

#include <algorithm>

namespace ms
{
	void ScreenFxLayer::play(nl::node screen_node)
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

		const size_t frames = clip.animation.get_frame_count();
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

		// 方案 A（中心锚定 + 等比缩放，PLAN §5.5）：以 design 800×600 为基准。
		// scale 保证整个 design 基准区不越界、保持宽高比（不变形、贴近原生）。
		const float scale = std::min(vw / 800.0f, vh / 600.0f);

		const Point<int16_t> viewport_center(
			static_cast<int16_t>(vw / 2.0f),
			static_cast<int16_t>(vh / 2.0f));

		for (const auto& clip : clips)
		{
			// 只传视口中心 + scale，不自行减 origin：
			// DrawArgument::get_rectangle (DrawArgument.h:134) 内部 rlt = pos - center - origin，
			// 每帧 texture origin (Animation::get_origin_at, Animation.cpp:645-649)
			// 由 Texture::draw → get_rectangle 扣一次；design 中心 (origin.x=341=684/2)
			// 落在 viewport_center，垂直动态 origin.y 逐帧同步，无双重偏移。
			// 1×1 透明帧照常绘制（中心附近 1px，透明，无视觉影响），保持 delay 节奏。
			clip.animation.draw(
				DrawArgument(viewport_center, scale, scale),
				alpha);
		}
	}

	void ScreenFxLayer::clear()
	{
		clips.clear();
		LOG(LOG_INFO, "[ScreenFxLayer] clear: all clips removed");
	}
}
