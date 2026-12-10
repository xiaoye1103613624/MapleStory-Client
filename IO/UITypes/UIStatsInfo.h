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

#include "../UIDragElement.h"

#include "../../Character/CharStats.h"
#include "../../Template/BoolPair.h"

#include <chrono>

namespace ms
{
	class UIStatsInfo : public UIDragElement<PosSTATS>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::STATSINFO;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIStatsInfo(const CharStats& stats);

		void draw(float alpha) const override;
		void update() override;

		void send_key(int32_t keycode, bool pressed, bool escape) override;
		bool is_in_range(Point<int16_t> cursorpos) const override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void remove_cursor() override;

		UIElement::Type get_type() const override;

		void update_all_stats();
		void update_stat(MapleStat::Id stat);

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		// 参考截图上量不到墨迹的行（底纹混色 / 被浮层盖住）用这个哨兵标记，
		// 绘制时退回 statoffsets 里的原始 y。见 statinktops。
		static constexpr int16_t INK_TOP_NONE = -1;

		enum StatLabel
		{
			// Normal
			NAME,
			JOB,
			// v83 经典「角色能力」窗（Stat/backgrnd）八行专用：
			// 名字/职业/等级/家族/HP/MP/经验值/人气度（行带实测见
			// docs/features/ui-v83-window-restore/evidence/w6-stats/coords.md）。
			LEVEL,
			EXP,
			GUILD,
			FAME,
			MIN_DAMAGE,
			MAX_DAMAGE,
			HP,
			MP,
			AP,
			STR,
			DEX,
			INT,
			LUK,
			NUM_NORMAL,
			// Detailed
			MIN_DAMAGE_DETAILED,
			MAX_DAMAGE_DETAILED,
			DAMAGE_BONUS,
			BOSS_DAMAGE,
			FINAL_DAMAGE,
			BUFF_DURATION,
			IGNORE_DEFENSE,
			ITEM_DROP_RATE,
			CRITICAL_RATE,
			MESOS_OBTAINED,
			CRITICAL_DAMAGE,
			STATUS_RESISTANCE,
			KNOCKBACK_RESISTANCE,
			DEFENSE,
			SPEED,
			JUMP,
			HONOR,
			// 2026-11-29 移植：物理/魔法攻击力%（服务端 CombatStatProfile.padR/madR 有真值、
			// 0x175 已下发、CombatPanelStats 有字段，此前客户端无显示位）。放详情 row10（底图有标签位）。
			PAD_RATE,
			MAD_RATE,
			// 2026-11-29：0x175 尾部扩展 13 字段（元素抗4/格挡1/逐病种8），顺序与服务端强一致
			FIRE_RESIST, ICE_RESIST, LIGHTNING_RESIST, HOLY_RESIST,
			BLOCK_RATE,
			POISON_RESIST, BLIND_RESIST, STUN_RESIST, CURSE_RESIST,
			BLEED_RESIST, IGNITE_RESIST, SLOW_RESIST, SHOCK_RESIST,
			// 2026-12-10：主栏左栏 3×2 抗性格（物理减伤/火/冰/电/毒素/神圣）。
			// 放在 LUK 之后、NUM_LABELS 之前但不进 NUM_NORMAL 主栏遍历：
			// v4 走 classic 分支由显式 draw 绘制；非 classic 遍历上界 NUM_NORMAL 不覆盖它们。
			MAIN_DAMAGE_REDUCE, MAIN_FIRE_RESIST, MAIN_ICE_RESIST,
			MAIN_LIGHTNING_RESIST, MAIN_TOXIN_RESIST, MAIN_HOLY_RESIST,
			// 2026-11-29：攻击速度（CharStats.get_attackspeed，与移动速度 SPEED 区分）
			ATTACK_SPEED,
			// 2026-11-29：施法速度（本端=手技 HANDS 手速，与 row5 手技同源不同标签位）
			CAST_SPEED,
			// 2026-11-29：额外伤害（0x175 extra_damage 固定值）
			EXTRA_DAMAGE,
			// 底图 19 行标签位中无数据源的位置用此哨兵留空（Text 恒为空串）。
			BLANK,
			// v83 classic 详情板（Stat/backgrnd2）烘焙标签行专用：
			// 魔法力/魔法防御/命中率/回避率/手技
			MAGIC_D,
			MDEF_D,
			ACC_D,
			AVOID_D,
			HANDS_D,
			// Total
			NUM_LABELS
		};

		void update_ap();
		void update_exp_label();
		void update_simple(StatLabel label, MapleStat::Id stat);
		void update_basevstotal(StatLabel label, MapleStat::Id bstat, EquipStat::Id tstat);
		void update_buffed(StatLabel label, EquipStat::Id stat);
		void send_apup(MapleStat::Id stat, bool hold = false) const;
		void update_ap_hold();
		void clear_apup_pressed();
		void set_detail(bool enabled);

		enum Buttons
		{
			BT_CLOSE,
			BT_HP,
			BT_MP,
			BT_STR,
			BT_DEX,
			BT_INT,
			BT_LUK,
			BT_AUTO,
			BT_HYPERSTATOPEN,
			BT_HYPERSTATCLOSE,
			BT_DETAILOPEN,
			BT_DETAILCLOSE,
			BT_ABILITY,
			BT_DETAIL_DETAILCLOSE
		};

		const CharStats& stats;

		enum Ability
		{
			RARE,
			EPIC,
			UNIQUE,
			LEGENDARY,
			NONE,
			NUM_ABILITIES
		};

		std::array<Texture, Ability::NUM_ABILITIES> abilities;
		BoolPair<Texture> inner_ability;

		std::vector<Texture> textures_detail;
		bool showdetail;

		// v83 经典布局（Stat 无 main 子节点）：backgrnd2 为「详细」属性板，
		// 仅详细模式绘于窗口右下侧 (208,144)；basicStat 为窗内「基本属性点」
		// 蓝头信息板，始终绘于窗内 (8,195)；Disabled{STR..LUK} 48x16 灰标签，
		// AP=0 不可加点时盖住烘焙绿格。坐标依据见
		// docs/features/ui-v83-window-restore/evidence/w6-stats/coords.md。
		bool classic;
		/// char-stats-ui-ps v4：主栏 300×392 + 详情 352×392，底对齐（DETAIL_OY=0）。
		/// 与原生 208×347 classic 互斥；检测 backgrnd 宽高 ≥290×380。
		bool custom_v4 = false;
		Texture classic_detail;
		Texture classic_help;
		Texture disabled_labels[4];

		bool hasap;
		uint16_t jobId;

		Text statlabels[StatLabel::NUM_LABELS];
		Point<int16_t> statoffsets[StatLabel::NUM_LABELS];
		// 经典「角色能力」窗：每行在参考截图上量到的**墨迹顶** y（不是绘制点）。
		// 绘制点 = 墨迹顶 - Text::ink_offset()，由渲染器按该行文字自己的
		// bitmap_top 现算（R27-B1b 唯一真源；INK_TOP_NONE 行沿用 statoffsets 的 y）。
		int16_t statinktops[StatLabel::NUM_LABELS];

		// L2：083 SendAbilityUpRequest 前 CanSendExclRequest(500,0) 等价本地节流。
		// mutable 因 send_apup 为 const 方法（仅更新节流时间戳，不改逻辑状态）。
		mutable std::chrono::steady_clock::time_point last_ap_send{};
		// 长按连发独立节流（≈70ms / 14 点每秒）：与单击 500ms 分开，互不抬速。
		mutable std::chrono::steady_clock::time_point last_ap_hold_send{};

		// 「+」长按快速加点：按下帧记录 stat/时刻，真松手或窗口移除时清零。
		// 平移自 UISkillBook 的 SP 长按范式（同一套三层数据安全）。
		MapleStat::Id ap_hold_stat = MapleStat::Id::LENGTH;	// LENGTH = 无效哨兵
		std::chrono::steady_clock::time_point ap_hold_start{};
	};
}