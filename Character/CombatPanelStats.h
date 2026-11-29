//////////////////////////////////////////////////////////////////////////////////
//	服务端 SET_ITEM_FINAL_DAMAGE(0x175) 战斗面板缓存（仅显示，不改伤害公式）
//	字段序对齐 BeiDou PacketCreator.setItemFinalDamageBonus / ijl15 SetItemBridge
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstdint>

namespace ms
{
	struct CombatPanelStats
	{
		bool synced = false;

		int32_t final_damage_percent = 0;
		int32_t damage_skin_id = 0;
		int32_t dam_r = 0;
		int32_t boss_dam_r = 0;
		int32_t normal_dam_r = 0;
		int32_t ignore_pdr = 0;
		int32_t ignore_mdr = 0;
		int32_t crit_rate = 0;
		int32_t crit_dam = 0;
		int32_t pad_r = 0;
		int32_t mad_r = 0;
		int32_t item_drop_prop = 0;
		int32_t meso_drop_prop = 0;
		int32_t damage_reduce = 0;
		int32_t asr_r = 0;
		int32_t buff_time_r = 0;
		int32_t stance_prop = 0;
		// 2026-11-29: 0x175 尾部扩展 13 字段（元素抗4/格挡1/逐病种8），顺序与服务端强一致
		int32_t fire_resist = 0, ice_resist = 0, lightning_resist = 0, holy_resist = 0;
		int32_t block_rate = 0;
		int32_t poison_resist = 0, blind_resist = 0, stun_resist = 0, curse_resist = 0;
		int32_t bleed_resist = 0, ignite_resist = 0, slow_resist = 0, shock_resist = 0;
		// 2026-11-29: 额外伤害(固定值,天赋+套装+潜能总和)，0x175尾部第20字段，伤害体系long化
		int64_t extra_damage = 0;

		static CombatPanelStats& get();
		void clear();
		/// 刷新已打开的属性窗数值（若有）
		void notify_ui() const;
	};
}
