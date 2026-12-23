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
#pragma once

#include "Animation.h"

#include "../Template/Singleton.h"

#include <vector>

namespace ms
{
	// 5/6转技能「screen」节点专用全屏演出层（屏幕空间，单例，与角色锚点 EffectLayer 隔离）。
	//
	// 【为什么需要独立层】——取证见 docs/features/fifth-sixth-job-2026-11-30/FULLSCREEN-FX-PLAN.md：
	//   - 根因：screen 大图此前经 Skill.cpp ExtraNodeUseEffect → SkillUseEffect::Effect::apply
	//     (Gameplay/Combat/SkillUseEffect.h:46-49) → Char::show_attack_effect (Char.cpp:252-268)
	//     → effects.add(...) 落角色脚底 absp 锚点 (Char.cpp:74/140)，684 宽大图随角色移动溢出遮挡。
	//   - IDA 192 (0xf7fcf0 CSkillInfo::LoadMobSkillLevelData) / 282 (sub_1433BA3F0
	//     FieldSkill.img/.../screen[/repeat]) 证实：screen 是高版本独立的全屏场地技演出，
	//     不是角色锚点特效。本端照搬「独立播放器」思想，但不照搬 282 的 FieldSkill 路径
	//     （本端资源在 skill/<id>/screen，见 PLAN §2.2）。
	//   - orange-wz 逐帧实测 live skill/400011027/screen = 48 帧 LIST：
	//     21 个 1×1 透明占位帧 (0-18,21,22) + 27 个 684×(264~384) DXT5 大图 (19,20,23-47)；
	//     origin.x 恒 = 341 = 684/2（design 水平中心锚点），origin.y 动态 182→238，z=0，delay=60。
	//
	// 【绘制语义】Stage::draw() 在 GraphicsGL::flush_scene() 之后、UI 之前调 draw()：
	//   屏幕坐标、盖场景但不被夜色 tint、HUD 可见（PLAN §5.3）。
	// 【定位公式】以 design 800×600 为基准等比缩放（方案 A，用户默认）：
	//   scale = min(VWIDTH/800.0, VHEIGHT/600.0);
	//   DrawArgument(视口中心, scale, scale) —— 不要自行减 origin：
	//   DrawArgument::get_rectangle (Graphics/DrawArgument.h:134) 内部已做 pos - center - origin，
	//   每帧 texture origin (Animation::get_origin_at, Animation.cpp:645-649) 会被扣一次，
	//   design 中心锚点自然落在视口中央。若外层再减 origin 会双重偏移。
	class ScreenFxLayer : public Singleton<ScreenFxLayer>
	{
	public:
		// 从 screen LIST 节点构造整段 Animation（48 帧，含 1×1 透明占位帧，不过滤）。
		// 节点为空/非法时入队 no-op；并发上限 MAX_CLIPS 个，超出丢弃新增，老 clip 播完不打断。
		// fit_to_viewport=true（高版本大帧如 1341502 effect3 1168×808）：按该段最大帧尺寸
		// 自适应缩放到视口，保证任意分辨率下整段演出居中且不溢出（多分辨率全屏技能）。
		// 默认 false = 旧 design 800×600 等比基准（400011027 等既有 screen，零回归）。
		void play(nl::node screen_node, bool fit_to_viewport = false);

		// 逐帧推进（TIMESTEP 粒度），播完自动移除（仿 EffectLayer.cpp:81-100）。
		void update();

		// 屏幕空间绘制：VWIDTH/VHEIGHT 实时取自 Constants（分辨率切档即生效）。
		void draw(float alpha) const;

		// 换图/退出清空，防跨图残留（Stage::clear 调用）。
		void clear();

		// 只读查询：当前排队 clip 数（测试/日志用）。
		size_t size() const { return clips.size(); }

	private:
		struct ScreenClip
		{
			Animation animation;
			int8_t z = 0;
			bool fit = false;            // 大帧自适应视口（多分辨率全屏）
			int16_t max_w = 0;           // 段内最大帧宽（fit 模式下算 scale 用）
			int16_t max_h = 0;           // 段内最大帧高
			// [2026-12-15 右下角根因] 部分高版本大帧(如1341502 effect3)无 origin(0,0)，
			// DrawArgument(get_rectangle)=pos-origin 会把帧左上角放视口中心→向右下铺满。
			// 对这类帧补偿 (max_w/2,max_h/2)，使帧中心对齐视口中心；有 origin 的帧保持 0。
			// [2026-12-15 中心点修正] 首有效帧的 origin/dim：draw 时按
			// pos = origin - dim/2 + viewport/(2*scale) 精确定位帧中心到视口中心。
			// 有origin帧(如400011027 origin=342)与无origin帧(1341502 effect3)统一适用。
			Point<int16_t> ref_origin;
			int16_t ref_w = 0;
			int16_t ref_h = 0;
			bool ref_set = false;
		};

		// 并发上限：PLAN §5.6 建议 ≤4，独立于 EffectLayer::effect_cap()（不被画质滑条误杀）。
		static constexpr size_t MAX_CLIPS = 4;
		std::vector<ScreenClip> clips;
	};
}
