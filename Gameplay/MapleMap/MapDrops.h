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

#include "MapObjects.h"

#include "../Spawn.h"

#include <queue>

namespace ms
{
	class MapDrops
	{
	public:
		MapDrops();

		// Initialize the meso icons
		void init();

		// Draw all drops on a layer
		void draw(Layer::Id layer, double viewx, double viewy, float alpha) const;
		// Update all drops
		void update(const Physics& physics);

		// Spawn a new drop
		void spawn(DropSpawn&& spawn);
		// Remove a drop
		void remove(int32_t oid, int8_t mode, const PhysicsObject* looter);
		// Remove all drops
		void clear();
		void clear_spawns();	// 切图窗口期残留 spawn 队列清理（不动场上对象）
		// 切图后按当前图 foothold 重锚/丢弃 spawn 队列（对称 MapNpcs/MapMobs::reanchor_spawns）：
		// fadeout 窗口内混入的旧图 drop 包在这里被过滤，避免"换图后掉落动画残留"。
		void reanchor_spawns(const Physics& physics);

		// Find a drop which can be picked up at the specified position
		using Loot = std::pair<int32_t, Point<int16_t>>;
		Loot find_loot_at(Point<int16_t> playerpos);
		// 2026-12-04 宠物自动拾取：按位置+半径找最近可拾取掉落，不消耗 lootenabled 门
		// （手动Z与宠物互不抢门）。want_meso/want_item/excluded/owner 由服务端 PetLootHandler 裁决。
		Loot find_pet_loot_at(Point<int16_t> pos, int16_t radius);

	private:
		MapObjects drops;

		enum MesoIcon
		{
			BRONZE,
			GOLD,
			BUNDLE,
			BAG,
			NUM_ICONS
		};

		std::array<Animation, MesoIcon::NUM_ICONS> mesoicons;
		bool lootenabled;

		std::queue<DropSpawn> spawns;
	};
}