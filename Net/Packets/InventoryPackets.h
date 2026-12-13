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

#include "../OutPacket.h"
#include "../../Audio/Audio.h" // 2026-12-02：并行会话 Sound(itemid) 依赖

#include "../../Character/Inventory/Inventory.h"
#include "../../Data/ItemData.h"

namespace ms
{
	// Packet which requests that the inventory is sorted
	// Opcode: GATHER_ITEMS(69)
	class GatherItemsPacket : public OutPacket
	{
	public:
		GatherItemsPacket(InventoryType::Id type) : OutPacket(OutPacket::Opcode::GATHER_ITEMS)
		{
			write_time();
			write_byte(type);
		}
	};

	// Packet which requests that the inventory is sorted
	// Opcode: SORT_ITEMS(70)
	class SortItemsPacket : public OutPacket
	{
	public:
		SortItemsPacket(InventoryType::Id type) : OutPacket(OutPacket::Opcode::SORT_ITEMS)
		{
			write_time();
			write_byte(type);
		}
	};

	// Packet which requests that an item is moved
	// Opcode: MOVE_ITEM(71)
	class MoveItemPacket : public OutPacket
	{
	public:
		MoveItemPacket(InventoryType::Id type, int16_t slot, int16_t action, int16_t qty) : OutPacket(OutPacket::Opcode::MOVE_ITEM)
		{
			write_time();
			write_byte(type);
			write_short(slot);
			write_short(action);
			write_short(qty);
		}
	};

	// Packet which requests that an item is equipped
	// Opcode: MOVE_ITEM(71)
	// 2026-11-12：EquipSlot::Id 是连续数组索引，不是 wire BodyPart。
	// 必须经 wire_bodypart() 转成官方负数位（SHOULDER→-20、PENDANT2→-51、
	// TOTEM→-55..-58 等），否则服务端 EquipSlot.isAllowed() 会拒绝穿戴。
	// 2026-11-29：现金（点装）装备走独立镜像槽 -(100+BP)（原生 v83 / MinMS
	// EquipItemPacket cash=true 同款），否则会替换同槽普通装备；
	// 服务端 EquipSlot.isAllowed() 的 `slot == allow-100` 已支持，无需改服务端。
	class EquipItemPacket : public MoveItemPacket
	{
	public:
		EquipItemPacket(int16_t src, EquipSlot::Id dest, bool cash = false)
			: MoveItemPacket(InventoryType::Id::EQUIP, src,
				-static_cast<int16_t>(EquipSlot::wire_bodypart(dest) + (cash ? 100 : 0)), 1) {}
	};

	// Packet which requests that an item is unequipped
	// Opcode: MOVE_ITEM(71)
	// src 是 EquipSlot::Id（来自 UIEquipInventory::slot_by_position 等），
	// 同样要转 wire；dest 是背包目标槽（正数），不动。
	class UnequipItemPacket : public MoveItemPacket
	{
	public:
		// 2026-11-30 P0：现金装穿戴发镜像槽 -(BP+100)、服务端 EQUIPPED 容器 key=-107；
		// 卸载必须对称发 -(BP+100)，否则发 -7 查不到 -107 → 静默失败（双击/拖拽卸不下）。
		UnequipItemPacket(EquipSlot::Id src, int16_t dest, bool cash = false)
			: MoveItemPacket(InventoryType::Id::EQUIPPED,
				-static_cast<int16_t>(EquipSlot::wire_bodypart(src) + (cash ? 100 : 0)), dest, 1) {}
	};

	// 宠物装备穿戴：目标为官方 BodyPart 绝对值（21..48），wire 发负槽。
	// 不经 EquipSlot::wire_bodypart（宠物位刻意不进 EquipSlot::Id）。
	class EquipPetItemPacket : public MoveItemPacket
	{
	public:
		// 2026-11-30：现金宠装发镜像槽 -(bodypart+100)（与角色装 EquipItemPacket 同口径），
		// 服务端 PET_EQUIP.isAllowed 放行合法 BP；不改则现金/普通宠装同槽互顶。
		EquipPetItemPacket(int16_t src_equip_slot, int16_t bodypart, bool cash = false)
			: MoveItemPacket(InventoryType::Id::EQUIP, src_equip_slot,
				-(bodypart + (cash ? 100 : 0)), 1) {}
	};

	// 宠物装备卸下：src 为 BodyPart 绝对值。
	class UnequipPetItemPacket : public MoveItemPacket
	{
	public:
		UnequipPetItemPacket(int16_t bodypart, int16_t dest_equip_slot, bool cash = false)
			: MoveItemPacket(InventoryType::Id::EQUIPPED, -(bodypart + (cash ? 100 : 0)),
				dest_equip_slot, 1) {}
	};

	// A packet which requests that an 'USE' item is used
	// Opcode: USE_ITEM(72)；技能书特例：USE_SKILL_BOOK(82 / 0x52)；
	// 召唤袋特例：USE_SUMMON_BAG(75 / 0x4B)；
	// 回城卷特例：USE_RETURN_SCROLL(85 / 0x55)
	//
	// Wave 3 收敛点：s9 对 243xxxx（技能书）有专用 handler
	// （PacketProcessor:244 registerHandler(RecvOpcode.USE_SKILL_BOOK,
	// SkillBookHandler)），走 getSkillStats→按职业 teach 表加技能等级；
	// 通用 UseItemHandler 不查 teach 表 —— 书发 72 会被当普通消耗品结算，
	// 技能学不进去。判定放这一处（itemid/10000==243，与 s9
	// ItemInformationProvider:1596 的门同规则），背包双击 / 快捷格 /
	// 聊天栏命令三个 UseItemPacket 调用点自动同语义，不在各 UI 里散判。
	//
	// Wave 2a：召唤袋（info 下有 mob 子表，ItemData::is_summon_bag）必须走
	// USE_SUMMON_BAG(75)。通用 UseItemHandler 不读 mob 表（s9 无 2022 段
	// case，落到脚本物品 useType 路径），发 72 的袋子不会刷怪。s9
	// UseSummonBagHandler body 与 USE_ITEM 逐字段同形（int ts / short slot /
	// int itemid），故同一包类三分支，仅 opcode 不同。
	//
	// P0.5 回城卷：原生 SendPortalScrollUseRequest 发 USE_RETURN_SCROLL(85)。
	// s9 虽把 85/72 同挂 UseItemHandler（发 72 也能回城），但原生对齐须走 85；
	// 判定对齐 ItemConstants.isTownScroll：2030000 <= id < 2030100
	// （ANTI_BANISH_SCROLL=2030100 仍走 USE_ITEM）。
	//
	// 路由**下沉在本 ctor**（不在 7 个调用点散传标志位）：背包双击/快捷格/
	// 聊天命令/壳窗全部自动同语义，新增调用点零成本继承。ItemData 是缓存
	// （构造期解析 mob 位），未加载物品 is_summon_bag()=false 走默认分支，
	// 无副作用。
	class UseItemPacket : public OutPacket
	{
	public:
		static constexpr bool is_skill_book(int32_t itemid)
		{
			// 243xxxx 原生是技能书号段，但 2430023 是本端轮回石碑消耗品（非技能书）。
			// 不排除会被路由到 USE_SKILL_BOOK(0x52) → 服务端 SkillBookHandler 不认 →
			// 双击无效果且道具不扣。排除它使其走 USE_ITEM(0x48) 的 2430023 分支。
			return itemid / 10000 == 243 && itemid != 2430023;
		}

		static constexpr bool is_pet_food(int32_t itemid)
		{
			return itemid / 10000 == 212;
		}

		static constexpr bool is_mount_food(int32_t itemid)
		{
			return itemid / 10000 == 226;
		}

		/// 回城/传送卷（s9 ItemConstants.isTownScroll / 原生 PortalScroll）。
		/// 不含 2030100 抗放逐卷（antibanish 仍走 USE_ITEM）。
		static constexpr bool is_town_scroll(int32_t itemid)
		{
			return itemid >= 2030000 && itemid < 2030100;
		}

		UseItemPacket(int16_t slot, int32_t itemid)
			: OutPacket(
				ItemData::get(itemid).is_summon_bag() ? Opcode::USE_SUMMON_BAG
				: (is_skill_book(itemid) ? Opcode::USE_SKILL_BOOK
				: (is_pet_food(itemid) ? Opcode::PET_FOOD
				: (is_mount_food(itemid) ? Opcode::USE_MOUNT_FOOD
				: (ItemData::get(itemid).is_scripted_item() ? Opcode::SCRIPTED_ITEM
				: (is_town_scroll(itemid) ? Opcode::USE_RETURN_SCROLL
					: Opcode::USE_ITEM))))))
		{
			Sound(itemid).play();

			// PET_FOOD / USE_MOUNT_FOOD / SCRIPTED_ITEM / USE_RETURN_SCROLL / USE_ITEM body 同形
			write_time();
			write_short(slot);
			write_int(itemid);
		}
	};

	// Requests using a scroll on an equip 
	// Opcode: SCROLL_EQUIP(86)
	// wire target：负值 = -bodypart（已穿戴）；正值 = 背包装备槽（匠人之魂 / CUIEnchantDlg）。
	// 正槽路径须角色已学 LEGENDARY_SPIRIT(1003)，否则 s9 ScrollHandler 会空引用装备。
	class ScrollEquipPacket : public OutPacket
	{
	public:
		enum Flag : uint8_t
		{
			NONE = 0x00,
			UNKNOWN = 0x01,
			WHITESCROLL = 0x02
		};

		// 已穿戴装备：写 -wire_bodypart（既有闭环，不可改语义）。
		ScrollEquipPacket(int16_t source, EquipSlot::Id target, uint8_t flags) : OutPacket(OutPacket::Opcode::SCROLL_EQUIP)
		{
			write_time();
			write_short(source);
			write_short(-static_cast<int16_t>(EquipSlot::wire_bodypart(target)));
			write_short(flags);
		}

		ScrollEquipPacket(int16_t source, EquipSlot::Id target) : ScrollEquipPacket(source, target, 0) {}

		// 背包正槽（Angel/MinMS CUIEnchantDlg）。独立入口避免与 EquipSlot::Id 重载歧义。
		static void dispatch_bag_equip(int16_t source, int16_t bag_equip_slot, uint8_t flags = NONE)
		{
			ScrollEquipPacket pkt(source, bag_equip_slot, flags, true);
			pkt.dispatch();
		}

	private:
		ScrollEquipPacket(int16_t source, int16_t bag_equip_slot, uint8_t flags, bool) : OutPacket(OutPacket::Opcode::SCROLL_EQUIP)
		{
			write_time();
			write_short(source);
			write_short(bag_equip_slot);
			write_short(flags);
		}
	};
}