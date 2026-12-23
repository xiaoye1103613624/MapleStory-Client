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
#include "Player.h"

#include <nlnx/nx.hpp>
#include <chrono>

#include "CombatPanelStats.h"
#include "PlayerStates.h"
#include "SkillId.h"

#include "../Data/SkillData.h"
#include "../Data/WeaponData.h"
#include "../Data/SetItemData.h"
#include "../Util/CombatPower.h"
#include "../Data/SkillData.h"
#include "../IO/UI.h"
#include "../IO/UITypes/VCoreState.h"
#include "../Gameplay/Stage.h"

#include "../IO/UITypes/UIStatsInfo.h"
#include "../Net/Packets/CommonPackets.h"
#include "../Net/Packets/GameplayPackets.h"
#include "../Net/Packets/InventoryPackets.h"
#include "../Net/Packets/PetPackets.h"
#include "../Configuration.h"
#include "../Constants.h"
#include "../MapleStory.h"
// 2026-12-18 天气物理联动：雪地打滑 / 迎风减速（仅玩家）
#include "../Weather/WeatherState.h"
#include "../Weather/WeatherGround.h"
#include "../Weather/WeatherWind.h"

#include <algorithm>
#include <vector>

namespace ms
{
	namespace
	{
		// ⑤ 套装 statKey → EquipStat::Id（Data/SetItem.txt 的 TIER 行）。
		EquipStat::Id set_stat_id(const std::string& key)
		{
			if (key == "STR") return EquipStat::Id::STR;
			if (key == "DEX") return EquipStat::Id::DEX;
			if (key == "INT") return EquipStat::Id::INT;
			if (key == "LUK") return EquipStat::Id::LUK;
			if (key == "HP") return EquipStat::Id::HP;
			if (key == "MP") return EquipStat::Id::MP;
			if (key == "WATK") return EquipStat::Id::WATK;
			if (key == "MAGIC") return EquipStat::Id::MAGIC;
			if (key == "WDEF") return EquipStat::Id::WDEF;
			if (key == "MDEF") return EquipStat::Id::MDEF;
			if (key == "ACC") return EquipStat::Id::ACC;
			if (key == "AVOID") return EquipStat::Id::AVOID;
			if (key == "HANDS") return EquipStat::Id::HANDS;
			if (key == "SPEED") return EquipStat::Id::SPEED;
			if (key == "JUMP") return EquipStat::Id::JUMP;
			return EquipStat::Id::LENGTH;
		}

		// ⑦ 095 强化加成（Round 15）：星之力 / 火花 / 宝珠。
		// 口径说明（避免臆造数值）：
		//   · 星之力：官方是「每星 +固定四维/攻击」的阶梯表，本端无 StarForce.img
		//     数据源，因此采用**线性保守模型**：每星 STR/DEX/INT/LUK +1、
		//     WATK/MAGIC +1（25 星上限，与 get_starforce 的 0..25 一致）。
		//     数值可由后续接入真实表替换，不改结构。
		//   · 火花 / 宝珠：值是词条 id，本端无 AdditionalOption/SoulOption 表，
		//     故**只做展示不做数值加成**（在 tooltip 出行），避免凭空造属性。
		//     这与「潜能」同口径 —— 潜能也只展示，数值待词条表落地。
		void apply_enchant_bonuses(CharStats& stats, const Inventory& inventory)
		{
			// 官方穿戴位（枚举值即 BodyPart 绝对值，见 EquipSlot.h 不变量）
			static const EquipSlot::Id wear_slots[] = {
				EquipSlot::Id::HAT, EquipSlot::Id::FACE, EquipSlot::Id::EYEACC,
				EquipSlot::Id::EARACC, EquipSlot::Id::TOP, EquipSlot::Id::BOTTOM,
				EquipSlot::Id::SHOES, EquipSlot::Id::GLOVES, EquipSlot::Id::CAPE,
				EquipSlot::Id::SHIELD, EquipSlot::Id::WEAPON,
				EquipSlot::Id::RING1, EquipSlot::Id::RING2,
				EquipSlot::Id::RING3, EquipSlot::Id::RING4,
				EquipSlot::Id::RING5, EquipSlot::Id::RING6,
				EquipSlot::Id::PENDANT1, EquipSlot::Id::PENDANT2,
				EquipSlot::Id::SHOULDER, EquipSlot::Id::POCKET,
				EquipSlot::Id::MEDAL, EquipSlot::Id::BELT,
				EquipSlot::Id::BADGE, EquipSlot::Id::TOTEM1, EquipSlot::Id::TOTEM2,
				EquipSlot::Id::TOTEM3, EquipSlot::Id::TOTEM4,
				EquipSlot::Id::EMBLEM, EquipSlot::Id::ANDROID_SLOT, EquipSlot::Id::HEART
			};

			for (EquipSlot::Id slot : wear_slots)
			{
				auto oequip = inventory.get_equip(InventoryType::Id::EQUIPPED, slot);

				if (!oequip)
					continue;

				const Equip& equip = *oequip;

				uint8_t sf = equip.get_starforce();
				if (sf > 25)
					sf = 25;

				// [2026-12-15] 涅槃火焰 19 维权衡：此前只进 Equip/tooltip、从不计入 CharStats，
				// 导致玩家面板伤害不含火焰加成（与服务端权威伤害脱节）。本轮补齐可映射维度。
				// 单位：固定值维度直接加；百分比维度（boss/ignore/total）火焰点是整数(如 30=30%)，
				// CharStats 内部是小数比例(0.3)，故 /100。allStat 加四维。
				// 放在循环内、与星力同件处理（原 sf==0 continue 会漏掉无星但有火的正装）。
				if (equip.get_flame_marker() != 0)
				{
					const int16_t all = equip.get_nallstat();
					stats.add_value(EquipStat::Id::STR, equip.get_nstr() + all);
					stats.add_value(EquipStat::Id::DEX, equip.get_ndex() + all);
					stats.add_value(EquipStat::Id::INT, equip.get_nint() + all);
					stats.add_value(EquipStat::Id::LUK, equip.get_nluk() + all);
					stats.add_value(EquipStat::Id::HP, equip.get_nhp());
					stats.add_value(EquipStat::Id::MP, equip.get_nmp());
					stats.add_value(EquipStat::Id::WATK, equip.get_nwatk());
					stats.add_value(EquipStat::Id::MAGIC, equip.get_nmatk());
					stats.add_value(EquipStat::Id::WDEF, equip.get_nwdef());
					stats.add_value(EquipStat::Id::MDEF, equip.get_nmdef());
					stats.add_value(EquipStat::Id::ACC, equip.get_nacc());
					stats.add_value(EquipStat::Id::AVOID, equip.get_navoid());
					stats.add_value(EquipStat::Id::HANDS, equip.get_nhands());
					stats.add_value(EquipStat::Id::SPEED, equip.get_nspeed());
					stats.add_value(EquipStat::Id::JUMP, equip.get_njump());
					stats.add_bossdmg(equip.get_nbossDamage() / 100.0f);
					stats.add_ignoredef(equip.get_nignorePDR() / 100.0f);
					stats.add_damagepercent(equip.get_ntotalDamage() / 100.0f);
				}
			}
		}

		void apply_set_item_bonuses(CharStats& stats, const std::vector<int32_t>& equipped_item_ids)
		{
			// 按套装分组，避免同一件装备属于多套时重复计数。
			std::vector<int32_t> seen_sets;

			for (int32_t item_id : equipped_item_ids)
			{
				int32_t set_id = SetItemData::set_of(item_id);

				if (set_id <= 0)
					continue;

				if (std::find(seen_sets.begin(), seen_sets.end(), set_id) != seen_sets.end())
					continue;

				seen_sets.push_back(set_id);

				int16_t count = SetItemData::count_equipped(set_id, equipped_item_ids);

				if (count <= 0)
					continue;

				for (const SetItemData::Tier& tier : SetItemData::active_tiers(set_id, count))
				{
					const std::string& key = tier.stat_key;

					if (key == "ALLSTAT")
					{
						stats.add_value(EquipStat::Id::STR, tier.value);
						stats.add_value(EquipStat::Id::DEX, tier.value);
						stats.add_value(EquipStat::Id::INT, tier.value);
						stats.add_value(EquipStat::Id::LUK, tier.value);
					}
					else if (key == "DAMAGE")
					{
						// 服务端 0x175 synced 后 damR/fdR 以 CombatPanelStats 为准，避免双计。
						if (!CombatPanelStats::get().synced)
							stats.add_damagepercent(tier.value / 100.0f);
					}
					else if (key == "BOSS")
					{
						if (!CombatPanelStats::get().synced)
							stats.add_bossdmg(tier.value / 100.0f);
					}
					else if (key == "IGNOREDEF")
					{
						if (!CombatPanelStats::get().synced)
							stats.add_ignoredef(tier.value / 100.0f);
					}
					// 基础百分比（按裸属性，服务端 0x176 tier 下发）：走 add_percent。
					else if (key == "HP_RATE")
					{
						stats.add_percent(EquipStat::Id::HP, tier.value / 100.0f);
					}
					else if (key == "MP_RATE")
					{
						stats.add_percent(EquipStat::Id::MP, tier.value / 100.0f);
					}
					else if (key == "STR_RATE")
					{
						stats.add_percent(EquipStat::Id::STR, tier.value / 100.0f);
					}
					else if (key == "DEX_RATE")
					{
						stats.add_percent(EquipStat::Id::DEX, tier.value / 100.0f);
					}
					else if (key == "INT_RATE")
					{
						stats.add_percent(EquipStat::Id::INT, tier.value / 100.0f);
					}
					else if (key == "LUK_RATE")
					{
						stats.add_percent(EquipStat::Id::LUK, tier.value / 100.0f);
					}
					else if (EquipStat::Id id = set_stat_id(key); id != EquipStat::Id::LENGTH)
					{
						stats.add_value(id, tier.value);
					}
				}
			}
		}
	}

	const PlayerNullState nullstate;

	const PlayerState* get_state(Char::State state)
	{
		static PlayerStandState standing;
		static PlayerWalkState walking;
		static PlayerFallState falling;
		static PlayerProneState lying;
		static PlayerClimbState climbing;
		static PlayerSitState sitting;
		static PlayerFlyState flying;

		switch (state)
		{
			case Char::State::STAND:
				return &standing;
			case Char::State::WALK:
				return &walking;
			case Char::State::FALL:
				return &falling;
			case Char::State::PRONE:
				return &lying;
			case Char::State::LADDER:
			case Char::State::ROPE:
				return &climbing;
			case Char::State::SIT:
				return &sitting;
			case Char::State::SWIM:
				return &flying;
			default:
				return nullptr;
		}
	}

	Player::Player(const CharEntry& entry) : Char(entry.id, entry.look, entry.stats.name), stats(entry.stats)
	{
		attacking = false;
		underwater = false;

		set_state(Char::State::STAND);
		set_direction(true);
	}

	Player::Player() : Char(0, {}, "") {}

	void Player::use_sandbox_fht(const FootholdTree* tree)
	{
		sandbox_fht = tree;
	}

	void Player::respawn(Point<int16_t> pos, bool uw)
	{
		set_position(pos.x(), pos.y());
		underwater = uw;
		keysdown.clear();
		attacking = false;
		ladder = nullptr;
		nullstate.update_state(*this);
	}

	void Player::send_action(KeyAction::Id action, bool down)
	{
		const PlayerState* pst = get_state(state);

		if (pst)
			pst->send_action(*this, action, down);

		keysdown[action] = down;
	}

	void Player::recalc_stats(bool equipchanged)
	{
		Weapon::Type weapontype = get_weapontype();

		stats.set_weapontype(weapontype);
		stats.init_totalstats();

		if (equipchanged)
			inventory.recalc_stats(weapontype);

		for (auto stat : EquipStat::values)
		{
			int32_t inventory_total = inventory.get_stat(stat);
			stats.add_value(stat, inventory_total);
		}

		// ⑤ 套装加成注入（2026-11-12）：
		// 数据源 Data/SetItem.txt，按已穿戴 itemid 统计件数 → 达标档位累加。
		// 权威口径 E:\project\BeiDou-Server\...\SetItemManager.java 与
		// E:\MXD\扩展改动\套装系统\README.md；本端不移植 xy 的 combat.stat 框架
		//（s9 无 CombatStatProfile/SetBonusStatProvider），改为本地结算。
		// 唯一注入点：所有 recalc_stats 调用方（InventoryHandlers/SetField/PlayerHandlers/
		// CashShopParser/Player.cpp）自动继承，不在 Combat.cpp 里绕圈（伤害由服务端回包）。
		apply_set_item_bonuses(stats, inventory.equipped_item_ids());

		// ⑦ 095 强化加成（Round 15）：星之力 / 火花 / 宝珠。
		// 与套装同一注入点（close_totalstats 之前），6 个 recalc_stats 调用方自动继承。
		apply_enchant_bonuses(stats, inventory);

		auto passive_skills = skillbook.collect_passives();

		for (auto& passive : passive_skills)
		{
			int32_t skill_id = passive.first;
			int32_t skill_level = passive.second;

			passive_buffs.apply_buff(stats, skill_id, skill_level);
		}

		for (const Buff& buff : buffs.values())
			active_buffs.apply_buff(stats, buff.stat, buff.value);

		stats.close_totalstats();

		// Q1 本地玩家战力：用与服务端 CombatPowerCalculator 对齐的官方完整版公式，
		// 从本地 CharStats 计算，脚下名牌与远端玩家同源展示。
		set_combat_power(CombatPower::calculate(stats, stats.get_job(), weapontype));

		if (auto statsinfo = UI::get().get_element<UIStatsInfo>())
			statsinfo->update_all_stats();
	}

	void Player::change_equip(int16_t slot)
	{
		// 2026-12-13 卸下 cash 装外观不还原修复：现金装穿在镜像 key=100+BP（如帽子 cash=HAT+100=101），
		// 但卸下包 wire 发的是负镜像 -101 → change_equip(101)。原代码 cash 分支只认 slot<100，
		// 101 落到 remove_equip(by_id(101))；而 by_id(101)=static_cast<Id>(101)（枚举无 101），
		// 清的是 clothes[101]（空），真正挂在 clothes[HAT=1] 的 cash 装没被清 → 外观残留。
		// 修复：入口处把 cash 镜像槽 [100,200) 归一化为 [0,100)，穿戴/卸下走同一套基础槽逻辑。
		// 注意：pet_bp 判断必须在归一化后做——133(=33+100 宠拾取袋) 归一化成 33，仍落在 21..48 被排除。
		if (slot >= 100 && slot < 200)
			slot -= 100;

		// 2026-11-30 现金层（对齐 MinMS）：现金装穿在镜像 key=100+BP。
		// 普通位变动时，若同 BP 有现金装，外观应保持/显示现金装（现金覆盖普通）。
		// P0 修正：排除宠物 BP 范围 21..48（含 POCKET=33 slot 重叠）——
		// 这些是宠物装备/拾取袋（cash 镜像 133 = 2号宠拾取袋），不得塞进角色外观。
		const bool pet_bp = (slot >= 21 && slot <= 48);
		// 融合外观（契约 fusionanvil-contract.md:195-202）：渲染用视觉 id =
		// anvil_item_id ? anvil_item_id : item_id。真实 item_id / 强化 / 属性全部不动，
		// 只把「用哪个 itemId 建 Clothing/动作帧」调包。无 anvil 时行为与改前完全一致。
		auto visual_item_id = [this](int16_t eq_slot, int32_t real_id) -> int32_t {
			if (auto oequip = inventory.get_equip(InventoryType::Id::EQUIPPED, eq_slot))
			{
				int32_t anvil = oequip->get_anvil_item_id();
				if (anvil != 0)
					return anvil;
			}
			return real_id;
		};

		// 2026-12-13：六戒按 wire 槽号落位。RING1..6 非连续(12/13/15/16/52/53)，
		// 用 is_ring 白名单，不用连续区间（否则误伤 PENDANT/MEDAL/BELT 17..51）。
		const EquipSlot::Id eslot = EquipSlot::by_id(slot);
		const bool is_ring = EquipSlot::is_ring(eslot);

		if (!pet_bp && slot > 0 && slot < 100)
		{
			if (int32_t cash_itemid = inventory.get_item_id(InventoryType::Id::EQUIPPED, slot + 100))
			{
				const int32_t visual = visual_item_id(static_cast<int16_t>(slot + 100), cash_itemid);
				// 2026-12-06: cash戒指按slot落位（与普通戒指对称），避免多枚塌进RING1。
				if (is_ring)
					look.add_equip_at(visual, eslot);
				else
					look.add_equip(visual);
				// 2026-12-13：名片戒穿/卸动态刷新名牌。
				refresh_ring_name_tag();
				return;
			}
		}
		if (int32_t itemid = inventory.get_item_id(InventoryType::Id::EQUIPPED, slot))
		{
			// 2026-12-13 #2：普通戒指也按 wire 槽号落位，与 cash 分支对齐
			// （旧 walk add_equip → EquipData 把所有 Ri 映射 RING1，多戒互相覆盖）。
			if (is_ring)
				look.add_equip_at(visual_item_id(slot, itemid), eslot);
			else
				look.add_equip(visual_item_id(slot, itemid));
		}
		else
			look.remove_equip(eslot);

		// 2026-12-13：任何装备变动后按当前戒指槽重算名牌样式。
		refresh_ring_name_tag();
	}

	void Player::use_item(int32_t itemid)
	{
		InventoryType::Id type = InventoryType::by_item_id(itemid);

		if (int16_t slot = inventory.find_item(type, itemid))
			if (type == InventoryType::Id::USE)
				UseItemPacket(slot, itemid).dispatch();
	}

	void Player::sync_mount_look() const
	{
		// 骑乘 buff + 已装备坐骑 → 加载 TamingMob 帧；否则清空。
		if (has_buff(Buffstat::Id::MONSTER_RIDING))
		{
			int32_t mid = inventory.get_item_id(InventoryType::Id::EQUIPPED,
				static_cast<int16_t>(EquipSlot::Id::TAMEDMOB));
			if (mid > 0)
			{
				mount_look.set_itemid(mid);
				const bool moving = (state == Char::State::WALK || state == Char::State::FALL
					|| state == Char::State::SWIM);
				mount_look.set_moving(moving);
				return;
			}
		}
		mount_look.clear();
	}

	void Player::draw(Layer::Id layer, double viewx, double viewy, float alpha) const
	{
		if (layer != get_layer())
			return;

		sync_mount_look();
		if (mount_look.is_valid())
		{
			Point<int16_t> absp = phobj.get_absolute(viewx, viewy, alpha);
			mount_look.draw(absp, !facing_right, alpha);
		}
		Char::draw(viewx, viewy, alpha);
	}

	int8_t Player::update(const Physics& physics)
	{
		const PlayerState* pst = get_state(state);

		if (pst)
		{
			pst->update(*this);
			physics.move_object(phobj);

			bool aniend = Char::update(physics, get_stancespeed());

			sync_mount_look();
			if (mount_look.is_valid())
				mount_look.update();

			if (aniend && attacking)
			{
				attacking = false;
				nullstate.update_state(*this);
			}
			else
			{
				pst->update_state(*this);
			}
		}

		// 商城预览沙盒：本地井内位移，禁止上报 Move*（MinMS sandbox_fht）。
		if (!sandbox_fht)
		{
			uint8_t stancebyte = facing_right ? state : state + 1;
			Movement newmove(phobj, stancebyte);
			bool needupdate = lastmove.hasmoved(newmove);

			if (needupdate)
			{
				MovePlayerPacket(newmove).dispatch();
				lastmove = newmove;
			}

			// W1：宠物跟随位移上报（对账 MovePetHandler）
			for (uint8_t i = 0; i < 3; ++i)
			{
				const PetLook& pet = get_pet(i);
				if (pet.get_itemid() <= 0 || pet.get_uniqueid() <= 0)
					continue;
				// 用 PetLook 的 wire 编码（与原生 stancebyvalue 互逆），
				// 不再用 ordinal*2（那会让其他客户端解析出错误状态/朝向）。
				uint8_t petstance = pet.stance_to_wire();
				Movement petmove(pet.get_phobj(), petstance);
				if (lastpetmove[i].hasmoved(petmove))
				{
					MovePetPacket(pet.get_uniqueid(), petmove).dispatch();
					lastpetmove[i] = petmove;
				}
			}
		}

		climb_cooldown.update();

		// 技能 CD 毫秒递减（供 has_cooldown / UICooldownList）。
		for (auto it = cooldowns.begin(); it != cooldowns.end();)
		{
			it->second -= Constants::TIMESTEP;
			if (it->second <= 0)
			{
				int32_t sid = it->first;
				it = cooldowns.erase(it);
				cooldown_totals.erase(sid);
			}
			else
				++it;
		}

		// 瞬移本地节流递减（与技能 CD 同一时基，按 TIMESTEP=8ms/帧）。
		// 不依赖服务端 add_cooldown（use_move 路径从不下发），纯本地守门。
		if (teleport_throttle > 0)
		{
			teleport_throttle -= Constants::TIMESTEP;
			if (teleport_throttle < 0)
				teleport_throttle = 0;
		}

		// CANCEL_DEBUFF(99)：疾病类临时状态本地倒计时到期后发空包。
		// s9 RecvOpcode.CANCEL_DEBUFF(99) 协议对齐；083 IDB 该临时状态到期检查符号 0 命中，
		// 相关 083 真符号 OnTemporaryStatSet @0xa202be / OnTemporaryStatReset @0xa2071f 仅作对照；
		// s9 CancelDebuffHandler 当前为空实现，发了无副作用，仅协议对齐。
		static constexpr Buffstat::Id k_diseases[] = {
			Buffstat::Id::STUN,
			Buffstat::Id::POISON,
			Buffstat::Id::SEAL,
			Buffstat::Id::DARKNESS,
			Buffstat::Id::WEAKEN
		};
		bool expired_disease = false;
		for (Buffstat::Id id : k_diseases)
		{
			Buff& b = buffs[id];
			if (b.value <= 0 || b.duration <= 0)
				continue;
			b.duration -= Constants::TIMESTEP;
			if (b.duration <= 0)
			{
				b = {};
				expired_disease = true;
				LOG(LOG_DEBUG, "[Player] disease expired stat=" << static_cast<int>(id));
			}
		}
		if (expired_disease)
			CancelDebuffPacket().dispatch();

		return get_layer();
	}

	int8_t Player::get_integer_attackspeed() const
	{
		int32_t weapon_id = look.get_equips().get_weapon();

		if (weapon_id <= 0)
			return 0;

		const WeaponData& weapon = WeaponData::get(weapon_id);

		int8_t base_speed = stats.get_attackspeed();
		int8_t weapon_speed = weapon.get_speed();
		// 2026-11-29：手技(HANDS)=手速，原生参与攻击速度加成。
		// 上限按 StatCaps(HANDS)=999，但攻速段值 capped 到 [0,100] 避免溢出 int8_t。
		int32_t hands = stats.get_total(EquipStat::Id::HANDS);
		int32_t total = base_speed + weapon_speed + hands;
		if (total > 100) total = 100;
		if (total < 0) total = 0;
		return static_cast<int8_t>(total);
	}

	void Player::set_direction(bool flipped)
	{
		if (!attacking)
			Char::set_direction(flipped);
	}

	void Player::set_state(State st)
	{
		if (!attacking)
		{
			Char::set_state(st);

			const PlayerState* pst = get_state(st);

			if (pst)
				pst->initialize(*this);
		}
	}

	void Player::die()
	{
		// HP 归零强制死亡：attacking 时不阻碍，先清攻击态再切 DIED。
		// 走 Char::set_state 直接落状态 + dead stance（Stance.cpp names[DIED]="dead"），
		// 不经过 Player::set_state 的 attacking 门禁，避免血0还站着放完攻击。
		if (state == Char::State::DIED)
			return;

		attacking = false;
		Char::set_state(Char::State::DIED);
	}

	bool Player::is_attacking() const
	{
		return attacking;
	}

	bool Player::can_cast_attack() const
	{
		return !attacking && state != Char::State::DIED && !is_sitting()
			&& look.get_equips().has_weapon();
	}

	bool Player::can_attack() const
	{
		return can_cast_attack() && !is_climbing();
	}

	SpecialMove::ForbidReason Player::can_use(const SpecialMove& move) const
	{
		// 死亡态禁止一切技能/攻击（含龙咆哮）：此前只拦 PRONE，血0死亡后仍能放技能。
		if (state == Char::State::DIED)
			return SpecialMove::ForbidReason::FBR_OTHER;

		if (move.is_skill() && state == Char::State::PRONE)
			return SpecialMove::ForbidReason::FBR_OTHER;

		if (move.is_attack() && (state == Char::State::LADDER || state == Char::State::ROPE))
			return SpecialMove::ForbidReason::FBR_OTHER;

		if (has_cooldown(move.get_id()))
			return SpecialMove::ForbidReason::FBR_COOLDOWN;

		// 2026-12-07: 瞬移属地面位移技——空中(跳起/ladder/rope)禁放。
		// 原生技能入口 sub_94DAC6@0x94dd98/sub_94DF9B@0x94e00f 先过状态门。
		if (SkillId::is_teleport(move.get_id())
			&& (!phobj.onground
				|| state == Char::State::LADDER
				|| state == Char::State::ROPE))
			return SpecialMove::ForbidReason::FBR_OTHER;

		// MinMS Player::can_use：二段跳仅空中且本段离地未用过；地上按键直接拒，
		// 避免仍发 USE_SKILL(91) 扣 MP / 被服务端拒包却本地零位移。
		{
			const int32_t sid = move.get_id();
			if (SkillId::is_flash_jump(sid)
				&& (phobj.onground || flash_jump_used))
				return SpecialMove::ForbidReason::FBR_OTHER;
		}

		int32_t level = skillbook.get_level(move.get_id());
		int32_t masterlevel = skillbook.get_masterlevel(move.get_id());
		if (masterlevel == 0)
			masterlevel = SkillData::get(move.get_id()).get_masterlevel();
		// [核心强化+5] 与 can_use / get_skilllevel 同口径放宽上限：核心加成计入 masterlevel，
		// 避免核心强化后的技能等级被此处钳回；普通技能 bonus=0 行为不变。
		if (level > 0)
			masterlevel += VCoreState::get().get_skill_level_bonus(move.get_id());
		if (masterlevel > 0 && level > masterlevel)
			return SpecialMove::ForbidReason::FBR_OTHER;

		Weapon::Type weapon = get_weapontype();
		const Job& job = stats.get_job();
		int32_t hp = stats.get_stat(MapleStat::Id::HP);
		int32_t mp = stats.get_stat(MapleStat::Id::MP);
		uint16_t bullets = inventory.get_bulletcount();

		SpecialMove::ForbidReason reason = move.can_use(level, weapon, job, hp, mp, bullets);
		if (reason != SpecialMove::ForbidReason::FBR_NONE)
			return reason;

		// 龙咆哮(1311006)原生 HP 门禁（Angel CSkillInfo::CheckConsumeForActiveSkill@0x764256,
		// if(nSkillID==1311006) @0x7643de）：要求当前 HP > 最大HP × x/100 才可按。
		// 服务端权威：StatEffect.java:772 hpR=-x/100、:1439 hpchange += maxHP*hpR，
		// 即自损 = 最大HP×x/100；applyHpMpChange 在 nextHp<=0 且非GM时拒施（:8481）。
		// cdd=maxHP 已由服务端 getCurrentMaxHp() 坐实。
		// x 随技能等级线性递减，值来自 live Data/Skill/131.img skill/1311006/level/N/x
		// 全 30 级实测（orange-wz，2026-11-17）：x = 60 - level（1级59 … 30级30）。
		// 按等级取真实 x，避免用固定 59% 在高等级误拦本可释放的低血施放。
		if (move.get_id() == 1311006)
		{
			// 索引 0 留空，1..30 对应 WZ level 1..30 的 x 值（59..30）。
			static constexpr int32_t DRAGON_ROAR_X[31] = {
				0, 59, 58, 57, 56, 55, 54, 53, 52, 51, 50,
				49, 48, 47, 46, 45, 44, 43, 42, 41, 40,
				39, 38, 37, 36, 35, 34, 33, 32, 31, 30
			};
			int32_t idx = level < 1 ? 1 : (level > 30 ? 30 : level);
			int32_t gate = DRAGON_ROAR_X[idx];
			int32_t maxhp = stats.get_total(EquipStat::Id::HP);

			if (maxhp > 0 && hp <= static_cast<int32_t>(static_cast<int64_t>(maxhp) * gate / 100))
				return SpecialMove::ForbidReason::FBR_HPCOST;
		}

		return SpecialMove::ForbidReason::FBR_NONE;
	}

	Attack Player::prepare_attack(bool skill) const
	{
		Attack::Type attacktype;
		bool degenerate;

		if (state == Char::State::PRONE)
		{
			degenerate = true;
			attacktype = Attack::Type::CLOSE;
		}
		else
		{
			Weapon::Type weapontype;
			weapontype = get_weapontype();

			switch (weapontype)
			{
				case Weapon::Type::BOW:
				case Weapon::Type::CROSSBOW:
				case Weapon::Type::CLAW:
				case Weapon::Type::GUN:
				{
					degenerate = !inventory.has_projectile();
					attacktype = degenerate ? Attack::Type::CLOSE : Attack::Type::RANGED;
					break;
				}
				case Weapon::Type::WAND:
				case Weapon::Type::STAFF:
				{
					degenerate = !skill;
					attacktype = degenerate ? Attack::Type::CLOSE : Attack::Type::MAGIC;
					break;
				}
				default:
				{
					attacktype = Attack::Type::CLOSE;
					degenerate = false;
					break;
				}
			}
		}

		Attack attack;
		attack.type = attacktype;
		attack.mindamage = stats.get_mindamage();
		attack.maxdamage = stats.get_maxdamage();

		if (degenerate)
		{
			attack.mindamage /= 10;
			attack.maxdamage /= 10;
		}

		// 2026-11-29 修复：暴击率以 0x175 权威值为准（天赋/潜能 critRate 经服务端下发），
		// 面板显示的 cps.crit_rate 与战斗消费必须同源；未 synced 回退本端 CharStats。
		attack.critical = CombatPanelStats::get().synced
			? CombatPanelStats::get().crit_rate / 100.0f
			: stats.get_critical();
		// 无视防御：装备来源以服务端 0x175 下发的官方连乘值为权威（属性驱动，无 synced 时回退本端累加）。
		// 技能自身的无视防御在 Skill.cpp 里另行 +=（近似加法，s9 无独立技能无视数据源）。
		if (CombatPanelStats::get().synced)
			attack.ignoredef = CombatPanelStats::get().ignore_pdr / 100.0f;
		else
			attack.ignoredef = stats.get_ignoredef();

		// 官方完整公式：魔法基础/暴击区间/BOSS 增伤/最终伤害统一生效，无配置开关。
		// 原生 MDamage 的 MAD 输入钳到 1999（IDA sub_791617）。
		// 魔法基础值沿用 (INT*4 + LUK)/100 * MAD，与物理 calculateMaxBaseDamage 的武器倍率 4.0 同构。
		int32_t mad = std::min<int32_t>(stats.get_total(EquipStat::Id::MAGIC), 1999);
		int32_t int_ = stats.get_total(EquipStat::Id::INT);
		int32_t luk = stats.get_total(EquipStat::Id::LUK);
		attack.magicdamage = (int_ * 4.0 + luk) / 100.0 * mad;

		// 官方暴击区间：系数 = 1 + (20~50 + 面板暴伤%)/100。
		// CharStats 的 mincrit/maxcrit 即暴伤%小数（v83 默认 0.5/0.75），故直接 1+x。
		// 下一行再叠加技能/潜能的 criticaldamage 增量（Skill.cpp 中处理）。
		attack.critical_min = 1.0f + stats.get_mincrit();
		attack.critical_max = 1.0f + stats.get_maxcrit();
		// 2026-11-29 修复：BOSS 伤害以 0x175 权威值为准（天赋/潜能 bossDamR），
		// 与面板显示同源；未 synced 回退本端 CharStats。
		attack.bossdamage = CombatPanelStats::get().synced
			? CombatPanelStats::get().boss_dam_r / 100.0f
			: stats.get_bossdmg();
		// 最终伤害：服务端 0x175 折算下发的连乘结果（属性驱动：无来源时服务端发 0）。
		attack.finaldamage = CombatPanelStats::get().final_damage_percent / 100.0f;

		// 1B 接真：damR / critDam 由 0x175 权威下发，灌进攻击乘区令属性真实生效。
		// synced 守卫：未收到 0x175 时保持 0（伤害公式 ×1），不臆造数值。
		const CombatPanelStats& cps = CombatPanelStats::get();
		if (cps.synced)
		{
			// 伤害倍率乘区（damR，服务端 pf.damR 是百分数，如 30 = +30%）。
			attack.damage_rate = cps.dam_r / 100.0f;
			// 2026-11-29：物理/魔法攻击力%（padR/madR），按本次攻击类型取其一。
			attack.attack_rate = (attacktype == Attack::Type::MAGIC
				? cps.mad_r : cps.pad_r) / 100.0f;
			// 暴击伤害：服务端 critDam 是百分点（30 = +30% 暴伤），叠加到官方
			// 暴击区间（基准 1.35）。Skill.cpp 的 stats.criticaldamage 默认 100
			// （=无加成），这里以 0x175 权威值覆盖，避免两套口径双计。
			if (cps.crit_dam > 0)
			{
				const float cd_bonus = cps.crit_dam / 100.0f;
				attack.critical_min += cd_bonus;
				attack.critical_max += cd_bonus;
			}
		}

		attack.accuracy = stats.get_total(EquipStat::Id::ACC);
		attack.playerlevel = stats.get_stat(MapleStat::Id::LEVEL);
		attack.range = stats.get_range();
		attack.bullet = inventory.get_bulletid();
		attack.origin = get_position();
		attack.toleft = !facing_right;
		attack.speed = get_integer_attackspeed();

		return attack;
	}

	void Player::rush(double targetx)
	{
		if (phobj.onground)
		{
			uint16_t delay = get_attackdelay(1);
			phobj.movexuntil(targetx, delay);
			phobj.set_flag(PhysicsObject::Flag::TURNATEDGES);
		}
	}

	void Player::apply_recoil(int32_t skill_level)
	{
		// MinMS Player.cpp:1552-1572 / Angel CUserLocal::TryDoingShootAttack@0x955537：
		// hx=±(250+40*(lv/4))、vy=-(250+20*(lv/4)) px/s，方向背离朝向；
		// WZ range 是攻击距离，不是后跃距离。服务端不产位移，纯本地表现。
		const double scale = static_cast<double>(Constants::TIMESTEP) / 1000.0;
		const int32_t q = (skill_level > 0 ? skill_level : 1) / 4;
		const double hx = (getflip() ? -1.0 : 1.0) * (250.0 + 40.0 * static_cast<double>(q));
		const double vy = -(250.0 + 20.0 * static_cast<double>(q));
		phobj.hspeed = hx * scale;
		phobj.vspeed = vy * scale;
		phobj.hforce = 0.0;
		phobj.vforce = 0.0;
		phobj.onground = false;
		phobj.fhid = 0;
		phobj.set_flag(PhysicsObject::Flag::TURNATEDGES);
		Sound(Sound::Name::JUMP).play();
	}

	bool Player::apply_flash_jump(int32_t skillid, int32_t level)
	{
		// MinMS Combat::apply_use_movement :1691-1718 同源：
		// 只能在空中、本次离地未用过。WZ 只给 mpCon，位移是客户端冲量。
		// 服务端在 SPECIAL_MOVE 回包里权威结算 MP/位置，这里只给本地手感。
		if (phobj.onground || flash_jump_used)
			return false;

		const int32_t lv = level > 0 ? level : get_skills().get_level(skillid);
		// 三端 IDA 校准（cal-move）：083 BoundJump@0x96be38 / 095 @0x93fdf0 同为
		// h=±(40*(lv/4)+350) px/s、v=-(20*(lv/4)+250) px/s；192 演进为 +450/+350。
		// 原生是 px/s，本端物理是 px/tick（TIMESTEP=8ms），故统一乘 scale 换算，
		// 与同文件 apply_recoil 的口径一致。此前 MinMS 冲量 (3.2+0.12lv px/tick)
		// 斜率/基数都与三端不同（lv30 时 850 vs 原生 650 px/s）。
		const double scale = static_cast<double>(Constants::TIMESTEP) / 1000.0;
		const int32_t q = (lv > 0 ? lv : 1) / 4;
		const double h = (40.0 * static_cast<double>(q) + 350.0) * scale;
		const double v = -(20.0 * static_cast<double>(q) + 250.0) * scale;

		phobj.hspeed = getflip() ? h : -h;
		if (phobj.vspeed > v)
			phobj.vspeed = v;

		// FALL 态并清 onground，让物理下一帧按新冲量继续飞行。
		if (state != Char::State::FALL)
			set_state(Char::State::FALL);
		phobj.onground = false;
		flash_jump_used = true;
		return true;
	}

	bool Player::apply_teleport(int32_t skillid, int32_t range)
	{
		// 对齐 Angel TryRegisterTeleport@0x957b74：本地节流 + foothold 落点吸附。
		// 单机端服务端 SPECIAL_MOVE 回包不保证到达，节流与落点校验都放本地，
		// 根治「没有间隔」「瞬移进不可站立区域卡地图」两个用户可见问题。
		// 技能 CD 由服务端 COOLDOWN 包 → has_cooldown 权威守门；本地 120ms 仅做
		// 同帧连点的防抖（不是 CD 本体）。长按 repeat 在 CD 内由 can_use 挡住。

		// 本地节流门禁：120ms 内只允许一次，重复施放直接丢弃（返回 false）。
		if (teleport_throttle > 0)
		{
			LOG(LOG_DEBUG, "[Player] apply_teleport throttled remain=" << teleport_throttle);
			return false;
		}

		// 方向键优先，否则沿用朝向（原生瞬时位移无滑行，靠落点吸附定位）。
		int16_t hdir = (is_key_down(KeyAction::Id::RIGHT) ? 1 : 0)
			- (is_key_down(KeyAction::Id::LEFT) ? 1 : 0);
		int16_t vdir = (is_key_down(KeyAction::Id::DOWN) ? 1 : 0)
			- (is_key_down(KeyAction::Id::UP) ? 1 : 0);

		if (hdir == 0 && vdir == 0)
			hdir = getflip() ? 1 : -1;

		// 原生直接取 SKILLLEVELDATA.nRange（三端无 400 硬上限），本端 range 已由
		// Combat::apply_use_movement 从 stats.hrange*100 传入，此处仅兜默认。
		int16_t dist = range > 0 ? range : 130;

		phobj.hspeed = 0.0;
		phobj.hforce = 0.0;

		bool moved = false;
		bool snapped = false; // 瞬时吸附落点（水平/垂直），不走 FALL 下坠

		if (hdir != 0)
		{
			// 取当前地图 foothold 树（商城预览优先沙盒），校验目标点下方是否有可站立平台。
			const FootholdTree* fht = sandbox_fht;
			if (!fht)
				fht = &Stage::get().get_physics().get_fht();

			const int16_t from_x = phobj.get_x();
			const int16_t feet_y = phobj.get_y();
			const Range<int16_t> walls = fht->get_walls();

			// 三端 IDA 校准（cal-move）：083 TryRegisterTeleport@0x957b74 /
			// 095 @0x913690 / 192 @0x1901190 均为「单步 ±nRange → 上下 foothold
			// 取近者 → CanGoThrough 怪体过滤」，无 1/4 递进回溯、无 400 硬上限。
			// 本端 FootholdTree 无 CanGoThrough/ground_above 原语、无倒立状态，
			// 故做能对齐的部分（单步落点 + 下方 foothold 可站判定），
			// 怪体阻挡/倒立取反显式降级，不发明不存在的引擎能力。
			bool landed = false;
			int16_t landed_x = from_x;
			int16_t landed_y = feet_y;
			{
				int32_t cand = static_cast<int32_t>(from_x) + hdir * static_cast<int32_t>(dist);
				if (cand < -32768) cand = -32768;
				if (cand > 32767) cand = 32767;
				int16_t cx = static_cast<int16_t>(cand);

				if (walls.empty() || walls.contains(cx))
				{
					// 三端原生水平分支同时查 GetFootholdUnderneath(yMin=cy+80) 与
					// GetFootholdAbove(yMax=cy-80)，取离当前 y 更近者，落点 y=ground-1。
					// 本端补 get_y_above 后两端都可查，取 |ground-feet_y| 更近者。
					int16_t below = fht->get_y_below(Point<int16_t>(cx, feet_y));
					int16_t above = fht->get_y_above(Point<int16_t>(cx, feet_y));
					bool has_below = below != fht->get_borders().second();
					bool has_above = above != fht->get_borders().first() && above <= feet_y;
					int16_t ground = 0;
					if (has_below && has_above)
						ground = (std::abs(below - feet_y) <= std::abs(above - feet_y)) ? below : above;
					else if (has_below)
						ground = below;
					else if (has_above)
						ground = above;

					if ((has_below || has_above)
						&& fht->resolve_spawn_point(Point<int16_t>(cx, feet_y), 0).fhid != 0)
					{
						landed = true;
						landed_x = cx;
						landed_y = static_cast<int16_t>(ground - 1);
					}
				}
			}

			if (landed)
			{
				// 瞬时吸附落点：x/y 都直接写到 foothold（原生 y=ground-1），不走 FALL 下坠。
				phobj.set_x(landed_x);
				phobj.set_y(static_cast<double>(landed_y));
				phobj.set_flag(PhysicsObject::Flag::TURNATEDGES);
				phobj.onground = true;
				moved = true;
				snapped = true;
				LOG(LOG_DEBUG, "[Player] apply_teleport land x=" << landed_x
					<< " y=" << landed_y << " from=" << from_x << " dist=" << dist);
			}
			else
			{
				// 全不合法：保持原位与原 onground/state，避免卡在中间态。
				LOG(LOG_DEBUG, "[Player] apply_teleport no valid foothold, keep x=" << from_x);
				return true;
			}
		}
		else if (vdir != 0)
		{
			// 三端 IDA 校准（tp-deep）：083 TryRegisterTeleport@0x957b74 / 095 @0x913690
			// 垂直分支全程无 vforce/impact/SetState(FALL)/跳跃动画——是瞬时坐标吸附：
			// UP 用 GetFootholdAbove、DOWN 用 GetFootholdUnderneath 取落点，y=ground-1，
			// 然后 SetMovePathAttribute(4)（无插值）。用户明确指出「向上瞬移没有跳跃动作」，
			// 旧实现 vforce+FALL 物理上就是一次跳跃+落地，与原生冲突，此处改吸附。
			const FootholdTree* fht = sandbox_fht;
			if (!fht)
				fht = &Stage::get().get_physics().get_fht();

			// 2026-12-01：垂直落点对齐 MinMS find_teleport_target_vertical /
			// Angel TryRegisterTeleport——UP=目标高度 apex 下方最近地板(underneath)，
			// DOWN=目标高度上方地板(fhid_above)回退 underneath。旧实现用 get_y_above(x,from_y)
			// 在当前 y 上方找，平地无上层平台时恒失败 → "往上下不能用"。
			const int16_t from_y = phobj.get_y();
			const int16_t fx = phobj.get_x();
			uint16_t fh = 0;
			int16_t landing_y = 0;
			bool has_landing = false;
			if (vdir < 0)
			{
				// UP：apex = y - range，取 apex 下方最近地板（yMin=INT16_MAX 不限下界）。
				const int16_t apex = static_cast<int16_t>(from_y - dist);
				fh = fht->foothold_underneath(fx, apex, INT16_MAX);
				if (fh != 0)
				{
					landing_y = fht->ground_at(fh, fx);
					// 落点须在当前位置上方至少 5px（MinMS stand < current.y()-5）。
					has_landing = (landing_y != fht->get_borders().second()
						&& landing_y <= from_y - 5);
				}
			}
			else
			{
				// DOWN：apex = y + range，先取 apex 上方地板（yMax=INT16_MIN 不限上界）。
				const int16_t apex = static_cast<int16_t>(from_y + dist);
				fh = fht->fhid_above_y(fx, apex, INT16_MIN);
				if (fh != 0)
				{
					landing_y = fht->ground_at(fh, fx);
					has_landing = (landing_y != fht->get_borders().second()
						&& landing_y >= from_y + 5 && landing_y - from_y <= dist);
				}
				if (!has_landing)
				{
					// 回退：apex 下方地板，yMin=apex+range。
					const int16_t y_min = static_cast<int16_t>(std::min<int32_t>(
						static_cast<int32_t>(apex) + dist, INT16_MAX));
					fh = fht->foothold_underneath(fx, apex, y_min);
					if (fh != 0)
					{
						landing_y = fht->ground_at(fh, fx);
						has_landing = (landing_y != fht->get_borders().second()
							&& landing_y >= from_y + 5);
					}
				}
			}
			if (!has_landing)
			{
				LOG(LOG_DEBUG, "[Player] vertical teleport no foothold, keep y=" << from_y);
				return true; // 原生 return 0：落点非法→完全不移动
			}
			phobj.set_y(static_cast<double>(landing_y - 1));
			phobj.vspeed = 0.0;
			phobj.vforce = 0.0;
			phobj.onground = true; // 吸附到平台，不需要下坠
			snapped = true;
			moved = true;
			LOG(LOG_DEBUG, "[Player] vertical teleport snap from=" << from_y
				<< " to=" << (landing_y - 1) << " vdir=" << vdir);
		}

		if (moved)
		{
			// 瞬时吸附（水平/垂直）不走 FALL 下坠；只有未吸附的位移分支才交物理。
			if (!snapped)
			{
				phobj.onground = false;
				if (state != Char::State::FALL)
					set_state(Char::State::FALL);
			}

			// 瞬移光圈：MinMS Combat.cpp:1783-1786（BasicEff.img/Teleport，
			// 受 SysOptSkillEffects 开关约束）。D3 已实测 live WZ 有该节点。
			static Animation tp_effect;
			static bool tp_loaded = false;
			static bool tp_ok = false;
			if (!tp_loaded)
			{
				nl::node tp = nl::nx::Effect["BasicEff.img"]["Teleport"];
				if (tp && tp.size() > 0)
				{
					tp_effect = Animation(tp);
					tp_ok = true;
				}
				tp_loaded = true;
			}
			if (tp_ok)
				show_attack_effect(tp_effect, 0);

			// 对齐 Angel 120ms 本地节流：仅成功位移后置位。
			// 技能 CD 由服务端 COOLDOWN 包 → has_cooldown 权威守门（长按 repeat
			// 在 CD 内被 can_use 的 FBR_COOLDOWN 挡住，无需本地重复读 WZ cooltime）。
			teleport_throttle = 120;
		}

		return true;
	}

	bool Player::is_invincible() const
	{
		if (state == Char::State::DIED)
			return true;

		if (has_buff(Buffstat::Id::DARKSIGHT))
			return true;

		return Char::is_invincible();
	}

	MobAttackResult Player::damage(const MobAttack& attack)
	{
		int64_t damage = stats.calculate_damage(attack.watk);
		show_damage(damage);

		bool fromleft = attack.origin.x() > phobj.get_x();

		bool missed = damage <= 0;
		bool immovable = ladder || state == Char::State::DIED;
		bool knockback = !missed && !immovable;

		if (knockback && randomizer.above(stats.get_stance()))
		{
			phobj.hspeed = fromleft ? -1.5 : 1.5;
			phobj.vforce -= 3.5;
		}

		uint8_t direction = fromleft ? 0 : 1;

		return { attack, damage, direction };
	}

	void Player::give_buff(Buff buff)
	{
		// DARKSIGHT 施加时刻（ASSASSINATE 潜行秒数倍率）：每次服务端下发重置计时。
		if (buff.stat == Buffstat::Id::DARKSIGHT)
			dark_sight_applied = std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::steady_clock::now().time_since_epoch()).count();

		buffs[buff.stat] = buff;

		// 视觉开关（纯表现层）：分身残影随 SHADOWPARTNER 生效。
		if (buff.stat == Buffstat::Id::SHADOWPARTNER)
			set_shadowpartner(true);

		// 护盾特效（MAGIC_GUARD/HOLY_SHIELD）：按技能 id 加载环绕动画。
		if (buff.stat == Buffstat::Id::MAGIC_GUARD || buff.stat == Buffstat::Id::HOLY_SHIELD)
			set_shield(static_cast<int>(buff.stat), buff.skillid);
	}

	void Player::cancel_buff(Buffstat::Id stat)
	{
		buffs[stat] = {};
		if (stat == Buffstat::Id::DARKSIGHT)
			dark_sight_applied = 0;

		if (stat == Buffstat::Id::SHADOWPARTNER)
			set_shadowpartner(false);

		if (stat == Buffstat::Id::MAGIC_GUARD || stat == Buffstat::Id::HOLY_SHIELD)
			clear_shield(static_cast<int>(stat));
	}

	bool Player::has_buff(Buffstat::Id stat) const
	{
		return buffs[stat].value > 0;
	}

	int16_t Player::get_buff_value(Buffstat::Id stat) const
	{
		return buffs[stat].value;
	}

	int32_t Player::get_buff_skillid(Buffstat::Id stat) const
	{
		return buffs[stat].skillid;
	}

	int32_t Player::stealth_seconds() const
	{
		// 三端原生对齐（MinMS Player.cpp:1638-1647 / Angel 隐身计时）：
		// 无 DARKSIGHT→0，否则返回自施加起的整秒数。
		if (dark_sight_applied == 0)
			return 0;
		const int64_t now = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::steady_clock::now().time_since_epoch()).count();
		const int64_t elapsed = now - dark_sight_applied;
		return elapsed > 0 ? static_cast<int32_t>(elapsed / 1000) : 0;
	}

	int32_t Player::get_buff_duration(Buffstat::Id stat) const
	{
		return buffs[stat].duration;
	}

	void Player::change_skill(int32_t skill_id, int32_t skill_level, int32_t masterlevel, int64_t expiration)
	{
		int32_t old_level = skillbook.get_level(skill_id);
		// s9 Character.changeSkillLevel(newLevel=-1) 是技能回收（skills.remove）。
		// 旧实现仍把 level=-1 写进 skillbook，技能栏/键位据此取到 -1 级空壳：
		// 轮回碑石（1021 系）登录清理→重授之间若被读到，双击/按键施放会崩。
		// 对齐服务端语义：level<=0 直接移除条目，不保留 -1 残留。
		if (skill_level <= 0)
			skillbook.remove_skill(skill_id);
		else
			skillbook.set_skill(skill_id, skill_level, masterlevel, expiration);

		if (old_level != skill_level)
			recalc_stats(false);
	}

	void Player::add_cooldown(int32_t skill_id, int32_t cooltime)
	{
		// s9/Angel：cooltime 为秒；本地存毫秒并在 update 递减（对齐 MinMS）。
		if (cooltime <= 0)
		{
			cooldowns.erase(skill_id);
			cooldown_totals.erase(skill_id);
			return;
		}
		int32_t total_ms = cooltime * 1000;
		cooldowns[skill_id] = total_ms;
		// 四源深核 D2：同存总时长，供快捷格 draw 用 remain/total 画精确比例遮罩。
		cooldown_totals[skill_id] = total_ms;
	}

	bool Player::has_cooldown(int32_t skill_id) const
	{
		auto iter = cooldowns.find(skill_id);

		if (iter == cooldowns.end())
			return false;

		return iter->second > 0;
	}

	int32_t Player::get_cooldown_remaining(int32_t skill_id) const
	{
		auto iter = cooldowns.find(skill_id);
		return iter == cooldowns.end() ? 0 : iter->second;
	}

	int32_t Player::get_cooldown_total(int32_t skill_id) const
	{
		auto iter = cooldown_totals.find(skill_id);
		return iter == cooldown_totals.end() ? 0 : iter->second;
	}

	void Player::change_level(uint16_t level)
	{
		uint16_t oldlevel = get_level();

		if (level > oldlevel)
			show_effect_id(CharEffect::Id::LEVELUP);

		stats.set_stat(MapleStat::Id::LEVEL, level);
	}

	uint16_t Player::get_level() const
	{
		return stats.get_stat(MapleStat::Id::LEVEL);
	}

	int32_t Player::get_skilllevel(int32_t skillid) const
	{
		const int32_t base = skillbook.get_level(skillid);
		// [核心强化+5] V 核心对关联技能的等级加成：黑暗之矛核心+5→技能25→30。
		// get_skill_level_bonus 仅在该技能命中某核心 skill1/2/3 时返回核心 level，否则 0，
		// 且服务端 VCORE_LIST 为空 stub 时恒 0 → 普通技能与无核心数据场景零回归。
		// 未掌握（base<=0）的技能不给加成，避免"未学技能凭核心凭空升级"。
		if (base <= 0)
			return base;
		return base + VCoreState::get().get_skill_level_bonus(skillid);
	}

	void Player::change_job(uint16_t jobid)
	{
		show_effect_id(CharEffect::Id::JOBCHANGE);
		stats.change_job(jobid);
	}

	void Player::set_seat(Optional<const Seat> seat)
	{
		if (seat)
		{
			set_position(seat->getpos());
			set_state(Char::State::SIT);
		}
	}

	void Player::set_ladder(Optional<const Ladder> ldr)
	{
		ladder = ldr;

		if (ladder)
		{
			phobj.set_x(ldr->get_x());

			phobj.hspeed = 0.0;
			phobj.vspeed = 0.0;
			phobj.fhlayer = 7;

			set_state(ldr->is_ladder() ? Char::State::LADDER : Char::State::ROPE);
		}
	}

	void Player::set_climb_cooldown()
	{
		climb_cooldown.set_for(1000);
	}

	bool Player::can_climb()
	{
		return !climb_cooldown;
	}

	float Player::get_walkforce() const
	{
		return 0.05f + 0.11f * static_cast<float>(stats.get_total(EquipStat::Id::SPEED)) / 100;
	}

	float Player::get_jumpforce() const
	{
		return 1.0f + 3.5f * static_cast<float>(stats.get_total(EquipStat::Id::JUMP)) / 100;
	}

	float Player::get_climbforce() const
	{
		return static_cast<float>(stats.get_total(EquipStat::Id::SPEED)) / 100;
	}

	float Player::get_flyforce() const
	{
		return 0.25f;
	}

	bool Player::is_underwater() const
	{
		return underwater;
	}

	bool Player::is_key_down(KeyAction::Id action) const
	{
		return keysdown.count(action) ? keysdown.at(action) : false;
	}

	CharStats& Player::get_stats()
	{
		return stats;
	}

	const CharStats& Player::get_stats() const
	{
		return stats;
	}

	Inventory& Player::get_inventory()
	{
		return inventory;
	}

	const Inventory& Player::get_inventory() const
	{
		return inventory;
	}

	SkillBook& Player::get_skills()
	{
		return skillbook;
	}

	QuestLog& Player::get_quests()
	{
		return questlog;
	}

	TeleportRock& Player::get_teleportrock()
	{
		return teleportrock;
	}

	MonsterBook& Player::get_monsterbook()
	{
		return monsterbook;
	}

	MarriageInfo& Player::get_marriage()
	{
		return marriage;
	}

	const MarriageInfo& Player::get_marriage() const
	{
		return marriage;
	}

	Optional<const Ladder> Player::get_ladder() const
	{
		return ladder;
	}
}