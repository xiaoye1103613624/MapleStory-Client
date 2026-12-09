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

#include "Equip.h"
#include "InventoryType.h"
#include "Item.h"
#include "Pet.h"
#include "Weapon.h"

#include "../Look/EquipSlot.h"

#include "../../Template/Optional.h"

#include <map>
#include <unordered_map>

namespace ms
{
	// The player's inventory
	class Inventory
	{
	public:
		enum Movement : int8_t
		{
			MOVE_NONE = -1,
			MOVE_INTERNAL = 0,
			MOVE_UNEQUIP = 1,
			MOVE_EQUIP = 2
		};

		enum Modification : int8_t
		{
			ADD,
			CHANGECOUNT,
			SWAP,
			REMOVE,
			ADDCOUNT
		};

		// Return the move type by value
		static Movement movementbyvalue(int8_t value);

		Inventory();

		// Recalculate sums of equip stats
		void recalc_stats(Weapon::Type weapontype);
		// Set the meso amount
		void set_meso(int64_t meso);
		// Set the number of slots for a given inventory
		void set_slotmax(InventoryType::Id type, uint8_t value);
		// 2026-12-07: 服务端下发的背包单栏cap(inventory_slot_limit,兜底96)。
		void set_slot_cap(uint8_t cap);
		uint8_t get_slot_cap() const;

		// Modify the inventory with info from a packet
		void modify(InventoryType::Id type, int16_t pos, int8_t mode, int16_t arg, Movement movement);
		// Add a general item
		void add_item(InventoryType::Id type, int16_t slot, int32_t itemid, bool cash, int64_t expire, uint16_t count, const std::string& owner, int16_t flag, int64_t cash_id = 0);
		// Add a pet item（unique_id：现金宠包内 64 位；非现金可为 0）
		void add_pet(InventoryType::Id type, int16_t slot, int32_t itemid, bool cash, int64_t expire, const std::string& name, int8_t level, int16_t closeness, int8_t fullness, int64_t unique_id = 0, uint16_t attribute = 0, int64_t cash_id = 0);
		// 按服务端 uniqueId 反查现金宠（AskPet dlgType=6）
		Optional<const Pet> find_pet_by_unique_id(int64_t unique_id) const;
		// Add an equip item
		// ⑦ 095 强化（Round 15）：末尾 3 个参数带默认值，旧服务端不下发时全 0。
		// 2026-11-25 19维火花属性下发协议：末尾追加 flame_marker + 19×int16（默认 0，透传给 Equip）。
		void add_equip(InventoryType::Id type, int16_t slot, int32_t itemid, bool cash, int64_t expire, uint8_t slots, uint8_t level, const EnumMap<EquipStat::Id, uint16_t>& stats, const std::string& owner, int16_t flag, uint8_t itemlevel, uint16_t itemexp, int32_t vicious, int16_t p1, int16_t p2, int16_t p3, int16_t bp1, int16_t bp2, int16_t spark_id = 0, int16_t soul_id = 0, uint8_t star_force = 0, int16_t bp3 = 0, uint8_t pot_state = 0, uint8_t add_state = 0, int64_t limit_break = 0, int64_t add_limit_point = 0, int32_t add_limit_num = 0, uint8_t flame_marker = 0, int16_t nstr = 0, int16_t ndex = 0, int16_t nint = 0, int16_t nluk = 0, int16_t nhp = 0, int16_t nmp = 0, int16_t nwatk = 0, int16_t nmatk = 0, int16_t nwdef = 0, int16_t nmdef = 0, int16_t nacc = 0, int16_t navoid = 0, int16_t nhands = 0, int16_t nspeed = 0, int16_t njump = 0, int16_t nbossdamage = 0, int16_t nignorepdr = 0, int16_t ntotaldamage = 0, int16_t nallstat = 0, int32_t anvil_item_id = 0, int64_t cash_id = 0);

		// ⑤ 套装系统：当前已穿戴装备的 itemid 列表（供 SetItemData::count_equipped 统计件数）。
		// 与 recalc_stats() 遍历同一份 EQUIPPED 容器，不新增状态。
		std::vector<int32_t> equipped_item_ids() const;

		// Check if the use inventory contains at least one projectile
		bool has_projectile() const;
		// Return if an equip is equipped in the specified slot
		bool has_equipped(EquipSlot::Id slot) const;
		// Return the currently active projectile slot
		int16_t get_bulletslot() const;
		// Return the count of the currently active projectile
		uint16_t get_bulletcount() const;
		// Return the itemid of the currently active projectile
		int32_t get_bulletid() const;
		// Return the number of slots for the specified inventory
		uint8_t get_slotmax(InventoryType::Id type) const;
		// Return a total stat
		uint16_t get_stat(EquipStat::Id type) const;
		// Return the amount of meso
		int64_t get_meso() const;
		// Find a free slot for the specified equip
		EquipSlot::Id find_equipslot(int32_t itemid) const;
		// Find a free slot in the specified inventory
		int16_t find_free_slot(InventoryType::Id type) const;
		// Return the first slot which contains the specified item
		int16_t find_item(InventoryType::Id type, int32_t itemid) const;
		// Return the count of an item
		// Returns zero if the slot is empty
		int16_t get_item_count(InventoryType::Id type, int16_t slot) const;
		// Return the total count of an item
		// Returns zero if no instances of the item was found
		int16_t get_total_item_count(int32_t itemid) const;
		// Return the id of an item
		// Returns zero if the slot is empty
		int32_t get_item_id(InventoryType::Id type, int16_t slot) const;
		int64_t get_cash_id(InventoryType::Id type, int16_t slot) const; // 2026-12-04 C1

		// Return a pointer to an equip
		Optional<const Equip> get_equip(InventoryType::Id type, int16_t slot) const;

	private:
		// Add an inventory slot and return the unique_id
		int32_t add_slot(InventoryType::Id type, int16_t slot, int32_t item_id, int16_t count, bool cash, int64_t cash_id = 0);
		// Change the quantity of an item
		void change_count(InventoryType::Id type, int16_t slot, int16_t count);
		// Swap two items
		void swap(InventoryType::Id firsttype, int16_t firstslot, InventoryType::Id secondtype, int16_t secondslot);
		// Remove an item
		void remove(InventoryType::Id type, int16_t slot);

		struct Slot
		{
			int32_t unique_id;
			int32_t item_id;
			int16_t count;
			bool cash;
			int64_t cash_id = 0; // 2026-12-04 C1: 现金道具唯一ID
		};

		EnumMap<InventoryType::Id, std::map<int16_t, Slot>> inventories;
		std::unordered_map<int32_t, Item> items;
		std::unordered_map<int32_t, Equip> equips;
		std::unordered_map<int32_t, Pet> pets;
		int32_t running_uid;

		EnumMap<EquipStat::Id, uint16_t> totalstats;
		EnumMap<InventoryType::Id, uint8_t> slotmaxima;
		uint8_t slot_cap = 96; // 2026-12-07 兜底96
		int64_t meso;
		int16_t bulletslot;
	};
}