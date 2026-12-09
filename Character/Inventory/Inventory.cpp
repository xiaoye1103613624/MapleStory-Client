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
#include "Inventory.h"

#include "../../Data/BulletData.h"
#include "../../Data/EquipData.h"

#include <iostream>

namespace ms
{
	Inventory::Inventory()
	{
		bulletslot = 0;
		meso = 0;
		running_uid = 0;
		slotmaxima[InventoryType::Id::EQUIPPED] = EquipSlot::Id::LENGTH;
	}

	std::vector<int32_t> Inventory::equipped_item_ids() const
	{
		std::vector<int32_t> ids;

		// 与 recalc_stats() 同一口径：EnumMap 的迭代器是自定义 node，
		// 用 iter.second（不是 ->second，find() 也不返回 std::map::iterator）。
		for (const auto& iter : inventories[InventoryType::Id::EQUIPPED])
			if (iter.second.item_id > 0)
				ids.push_back(iter.second.item_id);

		return ids;
	}

	void Inventory::recalc_stats(Weapon::Type type)
	{
		totalstats.clear();

		for (auto& iter : inventories[InventoryType::Id::EQUIPPED])
		{
			auto equip_iter = equips.find(iter.second.unique_id);

			if (equip_iter != equips.end())
			{
				const Equip& equip = equip_iter->second;

				for (auto stat_iter : totalstats)
					stat_iter.second += equip.get_stat(stat_iter.first);
			}
		}

		int32_t prefix;

		switch (type)
		{
		case Weapon::Type::BOW:
			prefix = 2060;
			break;
		case Weapon::Type::CROSSBOW:
			prefix = 2061;
			break;
		case Weapon::Type::CLAW:
			prefix = 2070;
			break;
		case Weapon::Type::GUN:
			prefix = 2330;
			break;
		default:
			prefix = 0;
			break;
		}

		bulletslot = 0;

		if (prefix)
		{
			for (auto& iter : inventories[InventoryType::Id::USE])
			{
				const Slot& slot = iter.second;

				if (slot.count && slot.item_id / 1000 == prefix)
				{
					bulletslot = iter.first;
					break;
				}
			}
		}

		if (int32_t bulletid = get_bulletid())
			totalstats[EquipStat::Id::WATK] += BulletData::get(bulletid).get_watk();
	}

	void Inventory::set_meso(int64_t m)
	{
		meso = m;
	}

	void Inventory::set_slotmax(InventoryType::Id type, uint8_t slotmax)
	{
		slotmaxima[type] = slotmax;
	}
	// 2026-12-07: 服务端下发的背包cap。
	void Inventory::set_slot_cap(uint8_t cap) { slot_cap = cap > 0 ? cap : 96; }
	uint8_t Inventory::get_slot_cap() const { return slot_cap; }

	void Inventory::add_item(InventoryType::Id invtype, int16_t slot, int32_t item_id, bool cash, int64_t expire, uint16_t count, const std::string& owner, int16_t flags, int64_t cash_id)
	{
		items.emplace(
			std::piecewise_construct,
			std::forward_as_tuple(add_slot(invtype, slot, item_id, count, cash, cash_id)),
			std::forward_as_tuple(item_id, expire, owner, flags)
			);
	}

	void Inventory::add_pet(InventoryType::Id invtype, int16_t slot, int32_t item_id, bool cash, int64_t expire, const std::string& name, int8_t level, int16_t closeness, int8_t fullness, int64_t unique_id, uint16_t attribute, int64_t cash_id)
	{
		pets.emplace(
			std::piecewise_construct,
			std::forward_as_tuple(add_slot(invtype, slot, item_id, 1, cash, cash_id)),
			std::forward_as_tuple(item_id, expire, name, level, closeness, fullness, unique_id, attribute)
			);
	}

	Optional<const Pet> Inventory::find_pet_by_unique_id(int64_t unique_id) const
	{
		if (unique_id == 0)
			return {};

		for (const auto& kv : pets)
		{
			if (kv.second.get_uniqueid() == unique_id)
				return kv.second;
		}
		return {};
	}

	void Inventory::add_equip(InventoryType::Id invtype, int16_t slot, int32_t item_id, bool cash, int64_t expire, uint8_t slots, uint8_t level, const EnumMap<EquipStat::Id, uint16_t>& stats, const std::string& owner, int16_t flag, uint8_t ilevel, uint16_t iexp, int32_t vicious, int16_t p1, int16_t p2, int16_t p3, int16_t bp1, int16_t bp2, int16_t spark_id, int16_t soul_id, uint8_t star_force, int16_t bp3, uint8_t pot_state, uint8_t add_state, int64_t limit_break, int64_t add_limit_point, int32_t add_limit_num, uint8_t flame_marker, int16_t nstr, int16_t ndex, int16_t nint, int16_t nluk, int16_t nhp, int16_t nmp, int16_t nwatk, int16_t nmatk, int16_t nwdef, int16_t nmdef, int16_t nacc, int16_t navoid, int16_t nhands, int16_t nspeed, int16_t njump, int16_t nbossdamage, int16_t nignorepdr, int16_t ntotaldamage, int16_t nallstat, int32_t anvil_item_id, int64_t cash_id)
	{
		equips.emplace(
			std::piecewise_construct,
			std::forward_as_tuple(add_slot(invtype, slot, item_id, 1, cash, cash_id)),
			std::forward_as_tuple(item_id, expire, owner, flag, slots, level, stats, ilevel, iexp, vicious, p1, p2, p3, bp1, bp2, spark_id, soul_id, star_force, bp3, pot_state, add_state, limit_break, add_limit_point, add_limit_num, flame_marker, nstr, ndex, nint, nluk, nhp, nmp, nwatk, nmatk, nwdef, nmdef, nacc, navoid, nhands, nspeed, njump, nbossdamage, nignorepdr, ntotaldamage, nallstat, anvil_item_id)
			);
	}

	void Inventory::remove(InventoryType::Id type, int16_t slot)
	{
		auto iter = inventories[type].find(slot);

		if (iter == inventories[type].end())
			return;

		int32_t unique_id = iter->second.unique_id;
		inventories[type].erase(iter);

		switch (type)
		{
		case InventoryType::Id::EQUIPPED:
		case InventoryType::Id::EQUIP:
			equips.erase(unique_id);
			break;
		case InventoryType::Id::CASH:
			items.erase(unique_id);
			pets.erase(unique_id);
			break;
		default:
			items.erase(unique_id);
			break;
		}
	}

	void Inventory::swap(InventoryType::Id firsttype, int16_t firstslot, InventoryType::Id secondtype, int16_t secondslot)
	{
		Slot first = std::move(inventories[firsttype][firstslot]);
		inventories[firsttype][firstslot] = std::move(inventories[secondtype][secondslot]);
		inventories[secondtype][secondslot] = std::move(first);

		if (!inventories[firsttype][firstslot].item_id)
			remove(firsttype, firstslot);

		if (!inventories[secondtype][secondslot].item_id)
			remove(secondtype, secondslot);
	}

	int32_t Inventory::add_slot(InventoryType::Id type, int16_t slot, int32_t item_id, int16_t count, bool cash, int64_t cash_id)
	{
		running_uid++;
		inventories[type][slot] = { running_uid, item_id, count, cash, cash_id };

		return running_uid;
	}

	void Inventory::change_count(InventoryType::Id type, int16_t slot, int16_t count)
	{
		auto iter = inventories[type].find(slot);

		if (iter != inventories[type].end())
			iter->second.count = count;
	}

	void Inventory::modify(InventoryType::Id type, int16_t slot, int8_t mode, int16_t arg, Movement move)
	{
		if (slot < 0)
		{
			slot = -slot;
			type = InventoryType::Id::EQUIPPED;
		}

		arg = (arg < 0) ? -arg : arg;

		switch (mode)
		{
		case Modification::CHANGECOUNT:
			change_count(type, slot, arg);
			break;
		case Modification::SWAP:
			switch (move)
			{
			case Movement::MOVE_INTERNAL:
				swap(type, slot, type, arg);
				break;
			case Movement::MOVE_UNEQUIP:
				swap(InventoryType::Id::EQUIPPED, slot, InventoryType::Id::EQUIP, arg);
				break;
			case Movement::MOVE_EQUIP:
				swap(InventoryType::Id::EQUIP, slot, InventoryType::Id::EQUIPPED, arg);
				break;
			}

			break;
		case Modification::REMOVE:
			remove(type, slot);
			break;
		}
	}

	uint8_t Inventory::get_slotmax(InventoryType::Id type) const
	{
		if (type == InventoryType::Id::DEC)
			return slotmaxima[InventoryType::Id::CASH];

		return slotmaxima[type];
	}

	uint16_t Inventory::get_stat(EquipStat::Id type) const
	{
		return totalstats[type];
	}

	int64_t Inventory::get_meso() const
	{
		return meso;
	}

	bool Inventory::has_projectile() const
	{
		return bulletslot > 0;
	}

	bool Inventory::has_equipped(EquipSlot::Id slot) const
	{
		return inventories[InventoryType::Id::EQUIPPED].count(slot) > 0;
	}

	int16_t Inventory::get_bulletslot() const
	{
		return bulletslot;
	}

	uint16_t Inventory::get_bulletcount() const
	{
		return get_item_count(InventoryType::Id::USE, bulletslot);
	}

	int32_t Inventory::get_bulletid() const
	{
		return get_item_id(InventoryType::Id::USE, bulletslot);
	}

	EquipSlot::Id Inventory::find_equipslot(int32_t itemid) const
	{
		const EquipData& cloth = EquipData::get(itemid);

		if (!cloth.is_valid())
			return EquipSlot::Id::NONE;

		EquipSlot::Id eqslot = cloth.get_eqslot();

		// 2026-11-30 现金层（对齐 MinMS has_layer_equipped）：现金装按 100+BP 判断占位，
		// 普通装按 BP 判断；两者互不抢槽。
		const bool cash_layer = cloth.is_cash();
		auto taken = [&](EquipSlot::Id s) -> bool {
			return has_equipped(static_cast<EquipSlot::Id>(static_cast<int16_t>(s) + (cash_layer ? 100 : 0)));
		};

		// 2026-11-28：第二项链。项链 islot=Pe 恒归一到 PENDANT1（EquipSlot.cpp:203），
		// 原 find_equipslot 无 PENDANT1→PENDANT2 补位（不像 RING/TOTEM），导致
		// PENDANT1 已占、PENDANT2 空着时双击自动穿仍只选 PENDANT1 → 第二项链穿不上。
		if (eqslot == EquipSlot::Id::PENDANT1)
		{
			if (!taken(EquipSlot::Id::PENDANT2))
				return EquipSlot::Id::PENDANT2;
			return EquipSlot::Id::PENDANT1;
		}

		if (eqslot == EquipSlot::Id::RING1)
		{
			// 高版本序靠后：先填 RING2→3→4→1，再填 sidecar RING5→6。
			if (!taken(EquipSlot::Id::RING2))
				return EquipSlot::Id::RING2;

			if (!taken(EquipSlot::Id::RING3))
				return EquipSlot::Id::RING3;

			if (!taken(EquipSlot::Id::RING4))
				return EquipSlot::Id::RING4;

			if (!taken(EquipSlot::Id::RING1))
				return EquipSlot::Id::RING1;

			if (!taken(EquipSlot::Id::RING5))
				return EquipSlot::Id::RING5;

			if (!taken(EquipSlot::Id::RING6))
				return EquipSlot::Id::RING6;

			return EquipSlot::Id::RING1;
		}

		// 图腾：192 Equip/totem 可视 3 格；TOTEM4 废弃新穿（存量仍可下行/卸下）。
		if (eqslot == EquipSlot::Id::TOTEM1)
		{
			const EquipSlot::Id totems[] = {
				EquipSlot::Id::TOTEM1, EquipSlot::Id::TOTEM2,
				EquipSlot::Id::TOTEM3
			};
			for (EquipSlot::Id s : totems)
				if (!taken(s))
					return s;
			return EquipSlot::Id::TOTEM1;
		}

		if (eqslot == EquipSlot::Id::MYSTIC1)
		{
			const EquipSlot::Id mystics[] = {
				EquipSlot::Id::MYSTIC1, EquipSlot::Id::MYSTIC2,
				EquipSlot::Id::MYSTIC3, EquipSlot::Id::MYSTIC4,
				EquipSlot::Id::MYSTIC5, EquipSlot::Id::MYSTIC6
			};
			for (EquipSlot::Id s : mystics)
				if (!taken(s))
					return s;
			return EquipSlot::Id::MYSTIC1;
		}

		if (eqslot == EquipSlot::Id::ANDROID1 || eqslot == EquipSlot::Id::ANDROID_SLOT)
		{
			const EquipSlot::Id androids[] = {
				EquipSlot::Id::ANDROID1, EquipSlot::Id::ANDROID2,
				EquipSlot::Id::ANDROID3, EquipSlot::Id::ANDROID4,
				EquipSlot::Id::ANDROID5, EquipSlot::Id::ANDROID6,
				EquipSlot::Id::ANDROID7
			};
			for (EquipSlot::Id s : androids)
				if (!taken(s))
					return s;
			return EquipSlot::Id::ANDROID1;
		}

		return eqslot;
	}

	int16_t Inventory::find_free_slot(InventoryType::Id type) const
	{
		int16_t counter = 1;

		for (auto& iter : inventories[type])
		{
			if (iter.first != counter)
				return counter;

			counter++;
		}

		return counter <= slotmaxima[type] ? counter : 0;
	}

	int16_t Inventory::find_item(InventoryType::Id type, int32_t itemid) const
	{
		for (auto& iter : inventories[type])
			if (iter.second.item_id == itemid)
				return iter.first;

		return 0;
	}

	int16_t Inventory::get_item_count(InventoryType::Id type, int16_t slot) const
	{
		auto iter = inventories[type].find(slot);

		if (iter != inventories[type].end())
			return iter->second.count;
		else
			return 0;
	}

	int16_t Inventory::get_total_item_count(int32_t itemid) const
	{
		InventoryType::Id type = InventoryType::by_item_id(itemid);

		int16_t total_count = 0;

		for (auto& iter : inventories[type])
			if (iter.second.item_id == itemid)
				total_count += iter.second.count;

		return total_count;
	}

	int32_t Inventory::get_item_id(InventoryType::Id type, int16_t slot) const
	{
		auto iter = inventories[type].find(slot);

		if (iter != inventories[type].end())
			return iter->second.item_id;
		else
			return 0;
	}

	int64_t Inventory::get_cash_id(InventoryType::Id type, int16_t slot) const
	{
		auto iter = inventories[type].find(slot);
		return iter != inventories[type].end() ? iter->second.cash_id : 0;
	}

	Optional<const Equip> Inventory::get_equip(InventoryType::Id type, int16_t slot) const
	{
		if (type != InventoryType::Id::EQUIPPED && type != InventoryType::Id::EQUIP)
			return {};

		auto slot_iter = inventories[type].find(slot);

		if (slot_iter == inventories[type].end())
			return {};

		auto equip_iter = equips.find(slot_iter->second.unique_id);

		if (equip_iter == equips.end())
			return {};

		return equip_iter->second;
	}

	Inventory::Movement Inventory::movementbyvalue(int8_t value)
	{
		if (value >= Inventory::Movement::MOVE_INTERNAL && value <= Inventory::Movement::MOVE_EQUIP)
			return static_cast<Movement>(value);

		LOG(LOG_DEBUG, "Unknown Inventory::Movement value: [" << value << "]");

		return Inventory::Movement::MOVE_NONE;
	}
}