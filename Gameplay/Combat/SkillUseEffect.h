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
#pragma once

#include "../../Character/Char.h"

#include <memory>
#include <string>
#include <vector>

namespace ms
{
	// Interface for skill effects
	class SkillUseEffect
	{
	public:
		virtual ~SkillUseEffect() {}

		virtual void apply(Char& target) const = 0;

	protected:
		class Effect
		{
		public:
			Effect(nl::node src)
			{
				animation = src;
				z = src["z"];
			}

			void apply(Char& target) const
			{
				target.show_attack_effect(animation, z);
			}

		private:
			Animation animation;
			int8_t z;
		};
	};

	// No animation
	class NoUseEffect : public SkillUseEffect
	{
	public:
		void apply(Char&) const override {}
	};

	// An effect which displays an animation over the character's position
	class SingleUseEffect : public SkillUseEffect
	{
	public:
		SingleUseEffect(nl::node src);

		void apply(Char& target) const override;

	private:
		Effect effect;
	};

	// 从 Effect/BasicEff.img 直接按节点名加载施放特效。
	// Angel 原生：TryRegisterTeleport@0x957b74 播 BasicEff.img/Teleport，
	// DoActiveSkill_BoundJump@0x96be38 播 BasicEff.img/Flying —— 两者都不在
	// Skill.img 的 effect 节点里，故不能复用 SingleUseEffect（它取 src["effect"]）。
	// 沿用 Effect 基类：apply 走 Char::show_attack_effect，天然尊重
	// SysOptSkillEffects「技能使用时允许画面效果」画面开关，与原生一致。
	class BasicEffUseEffect : public SkillUseEffect
	{
	public:
		// path: BasicEff.img 下的节点名（如 "Teleport" / "Flying"）
		BasicEffUseEffect(const std::string& path);

		void apply(Char& target) const override;

	private:
		Effect effect;
	};

	// ========================================================================
	// 5/6转技能施放特效（VSkill/Hexa）
	// ------------------------------------------------------------------------
	// 权威依据：
	//   192 Skill_019.wz/40001.img/skill/400011001：summon/summoned 59帧 DXT5 入场动画；
	//   282 _Canvas_005.wz/114.img/skill/1141500：hit/0/0..10 CANVAS 真PNG命中帧。
	// 这两类技能**没有**经典 effect 节点（audit EFFECT-CHAIN 2026-12-01:21），
	// 旧工厂因此落 NoUseEffect（空 apply，静默跳过）。本类从 SkillData 的
	// get_animation(id) 取真实帧，在角色锚点播一次施放可见反馈。
	// 节点由 SkillData 现场查根、不存在返回空 Animation ⇒ 旧技能零回归。
	// 走 Effect 基类 → Char::show_attack_effect，尊重 SysOptSkillEffects 画面开关。
	// ========================================================================
	class VSkillUseEffect : public SkillUseEffect
	{
	public:
		// skillid + 动画节点 id：5转传 "summoned"（召唤入场），6转传 "0"（hit 组号）
		VSkillUseEffect(int32_t skillid, const std::string& anim_id);
		void apply(Char& target) const override;
		// 日志闭环（2026-12-01）：供 Skill.cpp 构造点打印实际加载帧数，
		// 真机抓 "[Skill] VSkill useeffect ... frames=N" 确认 400011004 实走分支。
		size_t frame_count() const { return animation.get_frame_count(); }
	private:
		// 持有 Animation 副本（构造时按权威节点构造一次；技能生命周期内帧不变）。
		// 与 SkillData getter 现场查根不同，这里缓存是因为 useeffect 每次释放都要用，
		// 且 Animation 自含纹理，资源热更新由下一次 Skill 构造刷新。
		Animation animation;
		int8_t z = 0;
		// 2026-12-01（5转技能黑屏确定性修复）：构造期逐帧校验
		//   ① 尺寸异常（>MAX_SAFE_FRAME 或 <=0，含 origin clamp 异常）；
		//   ② DXT5 解码语义层产「RGBA 全黑且 alpha=255」的贴屏异常帧。
		// 任一帧命中即 animation_safe=false，apply 时改播已验证存在的
		// BasicEff/Teleport 兜底特效，保证「不黑屏 + 有基础视觉反馈」。
		bool animation_safe = false;
		// 兜底特效：从 Effect/BasicEff.img 加载的通用施放动画（构造期一次性加载）。
		Effect fallback_effect;
	};

	// An effect which displays an animation over the character's position
	// The effect changes based on whether the character uses a two-handed weapon
	class TwoHandedUseEffect : public SkillUseEffect
	{
	public:
		TwoHandedUseEffect(nl::node src);

		void apply(Char& target) const override;

	private:
		BoolPair<Effect> effects;
	};

	// An effect which displays multiple animations over the character's position
	class MultiUseEffect : public SkillUseEffect
	{
	public:
		MultiUseEffect(nl::node src);

		void apply(Char& target) const override;

	private:
		std::vector<Effect> effects;
	};

	// The animation changes with the character level
	class ByLevelUseEffect : public SkillUseEffect
	{
	public:
		ByLevelUseEffect(nl::node src);

		void apply(Char& target) const override;

	private:
		std::map<uint16_t, Effect> effects;
	};

	// 第二轮补齐：技能 WZ 中除 effect/hit 外还有 prepare/keydown/keydownend/
	// screen/special/tile 六类特效节点（orange-wz 跨 img 实证：1412/1510/000/2211.img
	// 的对应节点是 CANVAS 帧动画，可 Animation(src) 直接播放）。本类把这些节点
	// 作为「角色锚点施放特效」播，复用 Effect 基类 → Char::show_attack_effect，
	// 天然受 SysOptSkillEffects 画面开关约束。receiver/finish 两类全库无源，不接。
	// 注意：MinMS 的 special 雨滴/tile 落点需 EffectLayer delay/粒子系统（本端无），
	// 这里只做「原地逐帧播放」的可见近似，不做位移/延时物理，属诚实降级。
	class ExtraNodeUseEffect : public SkillUseEffect
	{
	public:
		ExtraNodeUseEffect(nl::node src);
		void apply(Char& target) const override;
	private:
		Effect effect;
	};

	// 5/6转技能「screen」节点专用触发类（全屏场地技演出，非角色锚点特效）。
	// ------------------------------------------------------------------------
	// 权威依据见 docs/features/fifth-sixth-job-2026-11-30/FULLSCREEN-FX-PLAN.md：
	//   IDA 192 (CSkillInfo::LoadMobSkillLevelData@0xf7fcf0) / 282 (sub_1433BA3F0
	//   FieldSkill.img/.../screen[/repeat]) 证实 screen 是高版本独立全屏演出，
	//   本端此前经 ExtraNodeUseEffect → Char::show_attack_effect 落角色脚底锚点是降级误接。
	// apply 不碰 target，直接查 SysOptSkillEffects 后把整个 LIST 交给 ScreenFxLayer；
	// 与 ExtraNodeUseEffect 并列，复用 CompositeUseEffect::apply 顺序转发，零回归面。
	class ScreenUseEffect : public SkillUseEffect
	{
	public:
		ScreenUseEffect(nl::node screen_node, bool fit_to_viewport = false);
		void apply(Char& target) const override;
	private:
		nl::node screen_node;
		bool fit;  // 大帧自适应视口（多分辨率全屏），见 ScreenFxLayer::play
	};

	// 一次施放需要同时播多个额外节点（如 14121004 的 prepare+keydown+tile）。
	class CompositeUseEffect : public SkillUseEffect
	{
	public:
		void add(std::unique_ptr<SkillUseEffect> e);
		void apply(Char& target) const override;
	private:
		std::vector<std::unique_ptr<SkillUseEffect>> effects;
	};

	// Use effect for Iron Body
	class IronBodyUseEffect : public SkillUseEffect
	{
	public:
		void apply(Char& target) const override;
	};
}