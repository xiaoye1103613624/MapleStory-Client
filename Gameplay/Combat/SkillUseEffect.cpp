//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																				//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.											//
//																				//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of				//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the				//
//	GNU Affero General Public License for more details.							//
//																				//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
//////////////////////////////////////////////////////////////////////////////////
#include "SkillUseEffect.h"

#include "../../Data/SkillData.h"
#include "../../Util/Misc.h"
#include "../../Configuration.h"
#include "../../Graphics/ScreenFxLayer.h"
#include "../../MapleStory.h"   // LOG 宏（Release 下 void(0)，零开销）

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// 第二轮：技能 WZ 额外施放特效节点（prepare/keydown/keydownend/screen/
	// special/tile，D3 跨 img 实证为 CANVAS 帧动画）。走 Effect 基类 =
	// show_attack_effect，尊重 SysOptSkillEffects 画面开关。
	ExtraNodeUseEffect::ExtraNodeUseEffect(nl::node src) : effect(src) {}

	void ExtraNodeUseEffect::apply(Char& target) const
	{
		effect.apply(target);
	}

	// screen 全屏演出触发类（PLAN §5.4）：构造期只缓存节点，apply 期查画面开关
	// 后交 ScreenFxLayer。构造函数不动 Animation（避免技能对象构造期重解码大图），
	// 真正 plays 发生在 apply（施放瞬间），与原生 useeffect 时机一致。
	ScreenUseEffect::ScreenUseEffect(nl::node src, bool fit_to_viewport)
		: screen_node(src), fit(fit_to_viewport) {}

	void ScreenUseEffect::apply(Char&) const
	{
		// 与 Char::show_attack_effect (Char.cpp:258-259) 同语义：
		// 「系统设置 · 画面效果 · 技能使用时允许画面效果」关闭时不播全屏演出。
		if (!Setting<SysOptSkillEffects>::get().load())
			return;

		LOG(LOG_INFO, "[ScreenUseEffect] apply: dispatch full screen clip fit=" << (int)fit);
		ScreenFxLayer::get().play(screen_node, fit);
	}

	void CompositeUseEffect::add(std::unique_ptr<SkillUseEffect> e)
	{
		effects.push_back(std::move(e));
	}

	void CompositeUseEffect::apply(Char& target) const
	{
		for (const auto& e : effects)
			e->apply(target);
	}

	// 按节点名从 Effect/BasicEff.img 加载施放动画。
	// 与 SingleUseEffect 的差别：后者读 Skill.img/<skill>/effect，而瞬移(Flying/Teleport)
	// 与二段跳(Flying) 的动画是原生直接挂在 BasicEff.img 上的，Skill.img 里没有 effect 节点。
	// Effect 基类会读取节点自身的 z 并调用 show_attack_effect，保留画面效果开关语义。
	BasicEffUseEffect::BasicEffUseEffect(const std::string& path)
		: effect(nl::nx::Effect["BasicEff.img"][path])
	{
		// 关键节点日志：确认动画节点是否命中（Release 下 LOG 为 no-op，无额外开销）
		LOG(LOG_DEBUG, "[SkillUseEffect] BasicEffUseEffect load path=" << path
			<< " valid=" << (nl::nx::Effect["BasicEff.img"][path] ? 1 : 0));
	}

	void BasicEffUseEffect::apply(Char& target) const
	{
		effect.apply(target);
	}

	SingleUseEffect::SingleUseEffect(nl::node src) : effect(src["effect"]) {}

	void SingleUseEffect::apply(Char& target) const
	{
		effect.apply(target);
	}

	TwoHandedUseEffect::TwoHandedUseEffect(nl::node src) : effects(src["effect"]["0"], src["effect"]["1"]) {}

	void TwoHandedUseEffect::apply(Char& target) const
	{
		bool twohanded = target.is_twohanded();
		effects[twohanded].apply(target);
	}

	MultiUseEffect::MultiUseEffect(nl::node src)
	{
		int8_t no = -1;
		nl::node sub = src["effect"];

		while (sub)
		{
			effects.push_back(sub);

			no++;
			sub = src["effect" + std::to_string(no)];
		}
	}

	void MultiUseEffect::apply(Char& target) const
	{
		for (auto& effect : effects)
			effect.apply(target);
	}

	ByLevelUseEffect::ByLevelUseEffect(nl::node src)
	{
		for (auto sub : src["CharLevel"])
		{
			auto level = string_conversion::or_zero<uint16_t>(sub.name());
			effects.emplace(level, sub["effect"]);
		}
	}

	void ByLevelUseEffect::apply(Char& target) const
	{
		if (effects.empty())
			return;

		uint16_t level = target.get_level();
		auto iter = effects.begin();
		for (; iter != effects.end() && level > iter->first; ++iter) {}

		if (iter != effects.begin())
			iter--;

		iter->second.apply(target);
	}

	void IronBodyUseEffect::apply(Char& target) const
	{
		target.show_iron_body();
	}

	// 5/6转技能施放特效：从 SkillData 现场权威节点构造 Animation。
	// 节点不存在时 get_animation 返回空 Animation（0帧），apply 静默，旧技能零回归。
	// 完整节点路径与 DXT5 解码依据见 SkillData.cpp get_animation 注释。
	//
	// 2026-12-01（5转技能黑屏确定性修复）：用户图5「使用5转技能屏幕黑了没动画」。
	// vskill-blackout-hunt 调查结论：842 个 DXT5 帧尺寸全健康，黑屏最可能源于
	// DXT5 解码语义层产出「尺寸正常但 RGBA 全黑 + alpha=255」的贴屏异常帧。
	// 原注释误判为「DXT5 解码尺寸错」，且兜底优先 SkillUse——orange-wz probe
	// 实证 BasicEff.img/SkillUse 不存在，实际有效节点是 Teleport/Flying。
	// 修复：构造期逐帧校验尺寸 + 全黑像素；异常帧即走已验证存在的兜底节点。
	// 正常 5转召唤帧 164x212、6转 hit 164x212，远低于阈值，行为不变。
	// 兜底特效单独用 Effect 而非 Animation，因为 Effect 自带 z 读取与 show_attack_effect。
	static constexpr int16_t MAX_SAFE_FRAME = 2048;

	// 兜底节点选择（2026-12-01 修正）：
	// orange-wz 实证（basic-eff.img probe）：BasicEff.img 下**不存在** SkillUse，
	// 确定存在的是 Teleport（瞬移）与 Flying（二段跳），见本文件 BasicEffUseEffect
	// 注释（Gameplay/Combat/SkillUseEffect.cpp:51-52）佐证。旧实现的
	// img["SkillUse"] 优先路径恒为空，退到 Teleport 才生效——注释与事实冲突。
	// 现直接锁定 Teleport，Flying 为次级兜底，确保兜底必定落到有效节点。
	static nl::node select_vskill_fallback_node()
	{
		nl::node img = nl::nx::Effect["BasicEff.img"];
		nl::node node = img["Teleport"];
		if (!node)
			node = img["Flying"];
		return node;
	}

	VSkillUseEffect::VSkillUseEffect(int32_t skillid, const std::string& anim_id)
		: fallback_effect(select_vskill_fallback_node())
	{
		animation = SkillData::get(skillid).get_animation(anim_id);

		const size_t frames = animation.get_frame_count();
		// 2026-12-01 确定性修复：逐帧校验，不再只读首帧。
		// get_dimensions() 内部 get_frame() 直取 frames[frame.get()]（Animation.cpp:598-616），
		// 空帧集会越界；改用新增的按索引只读接口 get_dimensions_at()/get_origin_at()
		// （Animation.h）遍历每一帧，零副作用、不污染当前播放帧状态。
		// 校验维度：
		//   ① 尺寸 > MAX_SAFE_FRAME 或 <=0（贴屏异常）；
		//   ② origin 绝对值 > MAX_SAFE_FRAME（clamp 丢失导致整帧被推出/贴满）；
		//   ③ DXT5 解码语义层产「RGB 全黑 + alpha=255」全不透明异常帧
		//      （is_frame_fully_black → Texture::copy_pixels 采样，调查结论主因）。
		// 任一帧命中即判不安全，apply 走 BasicEff/Teleport 兜底。
		int16_t first_dim_x = 0;
		int16_t first_dim_y = 0;
		bool safe = (frames > 0);
		size_t bad_frame = static_cast<size_t>(-1);
		const char* bad_reason = "";
		if (safe)
		{
			const Point<int16_t> first_dim = animation.get_dimensions_at(0);
			first_dim_x = first_dim.x();
			first_dim_y = first_dim.y();
			for (size_t i = 0; i < frames && safe; ++i)
			{
				const Point<int16_t> dim = animation.get_dimensions_at(i);
				const Point<int16_t> org = animation.get_origin_at(i);
				const int16_t dx = dim.x();
				const int16_t dy = dim.y();
				if (dx <= 0 || dy <= 0 || dx > MAX_SAFE_FRAME || dy > MAX_SAFE_FRAME)
				{
					safe = false;
					bad_reason = "dimension";
				}
				else if (org.x() > MAX_SAFE_FRAME || org.x() < -MAX_SAFE_FRAME ||
					org.y() > MAX_SAFE_FRAME || org.y() < -MAX_SAFE_FRAME)
				{
					safe = false;
					bad_reason = "origin";
				}
				else if (animation.is_frame_fully_black(i))
				{
					safe = false;
					bad_reason = "dxt5-black-opaque";
				}
				if (!safe)
					bad_frame = i;
			}
		}
		animation_safe = safe;

		// 日志闭环（修复4）：构造期打印实际 anim / frames / 首帧尺寸 / 判定，
		// 便于真机抓 "[Skill] VSkill useeffect ..." 确认 400011004 实走分支。
		LOG(LOG_INFO, "[SkillUseEffect] VSkillUseEffect skillid=" << skillid
			<< " anim=" << anim_id << " frames=" << frames
			<< " dim=" << first_dim_x << "x" << first_dim_y
			<< " safe=" << (int)safe);
		if (!safe)
			LOG(LOG_ERROR, "[SkillUseEffect] VSkillUseEffect unsafe for skillid="
				<< skillid << " anim=" << anim_id
				<< " reason=" << bad_reason << " bad_frame=" << bad_frame
				<< " -> fallback BasicEff/Teleport to avoid black screen");
	}

	void VSkillUseEffect::apply(Char& target) const
	{
		// 主动画帧异常（黑屏风险）：回退通用施放特效，绝不留空白/黑屏。
		if (!animation_safe)
		{
			fallback_effect.apply(target);
			return;
		}
		target.show_attack_effect(animation, z);
	}
}