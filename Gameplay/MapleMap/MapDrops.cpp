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
#include "MapDrops.h"

#include "Drop.h"
#include "DropAuras.h"

#include "../../Data/ItemData.h"

#include "../../MapleStory.h"

#include <iostream>
#include <cstdlib>   // std::abs（宠物拾取垂直约束）
#include <utility>   // std::move（reanchor_spawns 队列迁移）

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	MapDrops::MapDrops()
	{
		lootenabled = false;
	}

	void MapDrops::init()
	{
		// ⑥ 掉落品质光环素材预热（Effect/DropAuraEff.img 独立文件）。
		// 放在这里而不是只在 Drop 构造里 lazy init：进图前一次加载，
		// 避免首次掉落时在 update 路径上做 WZ 解析。
		DropAuras::get().init();

		nl::node src = nl::nx::Item["Special"]["0900.img"];

		if (!src)  // 资源缺失时优雅降级，避免后续访问空节点
			return;

		mesoicons[MesoIcon::BRONZE] = src["09000000"]["iconRaw"];
		mesoicons[MesoIcon::GOLD] = src["09000001"]["iconRaw"];
		mesoicons[MesoIcon::BUNDLE] = src["09000002"]["iconRaw"];
		mesoicons[MesoIcon::BAG] = src["09000003"]["iconRaw"];
	}

	void MapDrops::draw(Layer::Id layer, double viewx, double viewy, float alpha) const
	{
		drops.draw(layer, viewx, viewy, alpha);
	}

	void MapDrops::update(const Physics& physics)
	{
		for (; !spawns.empty(); spawns.pop())
		{
			const DropSpawn& spawn = spawns.front();

			int32_t oid = spawn.get_oid();

			if (Optional<MapObject> drop = drops.get(oid))
			{
				// 2026-12-10 归属预过滤：服务端 mod=2 更新包（归属过期 dropType→2、
				// owner→0/-1）必须刷新到本地 Drop，否则 find_pet_loot_at 按 pickuptype
				// 过滤会永久拦死 15 秒后本该可捡的道具。无条件刷新（初始 spawn 同值）。
				if (auto* dropobj = dynamic_cast<Drop*>(drop.get()))
					dropobj->update_owner(spawn.get_owner(), spawn.get_pickuptype());
				drop->makeactive();
			}
			else
			{
				int32_t itemid = spawn.get_itemid();
				bool meso = spawn.is_meso();

				if (meso)
				{
					MesoIcon mesotype = (itemid > 999)
						? BAG : (itemid > 99)
						? BUNDLE : (itemid > 49)
						? GOLD : BRONZE;

					const Animation& icon = mesoicons[mesotype];
					drops.add(spawn.instantiate(icon));
				}
				else if (const ItemData& itemdata = ItemData::get(itemid))
				{
					const Texture& icon = itemdata.get_icon(true);
					drops.add(spawn.instantiate(icon));
				}
				else
				{
					// ItemData 无效（Item 节点缺失 / 图标未烘焙）时旧实现在这里静默 return，
					// 掉落物既不实例化也不留痕，真机上只表现为「地上没有东西」。
					// 只加 DEBUG 日志，不改变「不实例化」的行为（B11：功能缺口另立台账）。
					LOG(LOG_DEBUG, "MapDrops: no ItemData for itemid=" << itemid << " oid=" << oid);
				}
			}
		}

		for (auto& mesoicon : mesoicons)
			mesoicon.update();

		drops.update(physics);

		lootenabled = true;
	}

	void MapDrops::spawn(DropSpawn&& spawn)
	{
		spawns.emplace(std::move(spawn));
	}

	void MapDrops::remove(int32_t oid, int8_t mode, const PhysicsObject* looter)
	{
		if (Optional<Drop> drop = drops.get(oid))
			drop->expire(mode, looter);
	}

	void MapDrops::clear_spawns()
	{
		// spawn handler 只把包入 spawns 队列，实例化延迟到下一帧 update。
		// 若旧图 drop 包已入队未实例化，它会挺过 clear() 并在新图 foothold 上
		// 重播下落动画（切图时看到的"掉落"）。队列必须清空。
		std::queue<DropSpawn>().swap(spawns);
	}

	void MapDrops::reanchor_spawns(const Physics& physics)
	{
		// 对称 MapNpcs::reanchor_spawns (MapNpcs.cpp:72-93) / MapMobs::reanchor_spawns
		// (MapMobs.cpp:128-148)：load 后按【当前图 foothold】重锚 spawn 队列，
		// 而不是一刀切 clear_spawns（那会误杀 fadeout 窗口内提前发来的新图合法掉落包）。
		// 与 NPC/Mob 不同点：DropSpawn 没有 fh 字段，落点权威是 dest（Drop::basey
		// = dest.y()-4，DROPPED→FLOATING 后 set_position(dest.x(), dest.y()-4)），
		// 故以 dest 为输入、fh 传 0 走 resolve_spawn_point 的"按 x 就近取最上层平台"
		// 回退路径，回写解析后的 dest；当前图 x 处无落脚点（fhid==0）则丢弃该包。
		std::queue<DropSpawn> kept;
		size_t checked = 0;
		size_t dropped = 0;

		while (!spawns.empty())
		{
			DropSpawn spawn = std::move(spawns.front());
			spawns.pop();
			++checked;

			SpawnPoint resolved = physics.resolve_spawn_point(spawn.get_destination(), 0);
			if (resolved.fhid == 0)
			{
				// 旧图残留包：当前图无落脚点，丢弃（与新图掉落动画残留根因对应）。
				++dropped;
				continue;
			}

			spawn.set_destination(resolved.position);
			kept.push(std::move(spawn));
		}
		spawns.swap(kept);
		// 注意：swap 后 kept 为空、保留下来的包在 spawns 里，日志取 spawns.size()。
		// 上线级里程碑：仅在发生丢弃时打 WARN（换图窗口期有旧图残留包属异常但可自愈），
		// 正常 0 丢弃不刷屏；详情走 DEBUG。
		LOG(LOG_DEBUG, "MapDrops: reanchor_spawns checked=" << checked
			<< " kept=" << spawns.size() << " dropped=" << dropped);
		if (dropped > 0)
			LOG(LOG_WARN, "MapDrops: reanchor_spawns dropped " << dropped
				<< " stale drop spawn(s) with no foothold on current map");
	}

	void MapDrops::clear()
	{
		drops.clear();
		clear_spawns();
	}

	MapDrops::Loot MapDrops::find_loot_at(Point<int16_t> playerpos)
	{
		if (!lootenabled)
			return { 0, {} };

		for (auto& mmo : drops)
		{
			Optional<const Drop> drop = mmo.second.get();

			if (drop && drop->is_pickable() && drop->bounds().contains(playerpos))
			{
				lootenabled = false;

				int32_t oid = mmo.first;
				Point<int16_t> position = drop->get_position();

				return { oid, position };
			}
		}

		return { 0, {} };
	}

	// 2026-12-04 宠物拾取：独立通道，不读 lootenabled，按位置+半径取最近。
	// 2026-12-09 自定义收窄：保留水平"一定距离吸"（2D 圆不变），新增垂直上限，
	// 禁止下层角色把上层平台的道具隔空吸走（原生 2D 圆无此约束，属有意偏离）。
	MapDrops::Loot MapDrops::find_pet_loot_at(Point<int16_t> pos, int16_t radius)
	{
		const int32_t r = radius > 0 ? radius : 30;
		const int32_t radius_sq = r * r;
		constexpr int32_t PET_PICKUP_MAX_DY = 50; // drop 高 32（Drop.cpp:250），50≈1.5 个掉落物高
		int32_t best_sq = 2147483647;
		Loot best = { 0, {} };
		for (auto& mmo : drops)
		{
			Optional<const Drop> drop = mmo.second.get();
			if (!drop || !drop->is_pickable())
				continue;
			// 2026-12-10 归属预过滤：保护期内（服务端 dropType 0/1）不发包，
			// 减少"宠物对着捡不了的道具空发包"。过期后服务端 mod=2 更新包会
			// 把 pickuptype 刷成 2（MapDrops::update 已刷新）→ 此处放行。
			if (!drop->can_pickup_by_owner())
				continue;
			// 2026-12-11: 玩家主动扔的道具宠物不自动拾取（MinMS find_closest_loot:182
			// drop->is_player_drop() 排除语义）。手动 Z（find_loot_at）不受此限，
			// 玩家仍可按 Z 捡回自己扔的东西——服务端 canBePickedBy:183 本就放行。
			if (drop->is_player_drop())
				continue;
			Point<int16_t> dpos = drop->get_position();
			const int32_t dx = static_cast<int32_t>(dpos.x() + 16) - pos.x(); // MinMS 几何中心+16
			const int32_t dy = static_cast<int32_t>(dpos.y() + 16) - pos.y();
			if (std::abs(dy) > PET_PICKUP_MAX_DY) // 跨层：垂直落差过大不吸
				continue;
			const int32_t d2 = dx * dx + dy * dy;
			if (d2 > radius_sq || d2 >= best_sq)
				continue;
			best_sq = d2;
			best = { mmo.first, dpos };
		}
		return best;
	}
}