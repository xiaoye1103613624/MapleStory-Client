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
#include "MapNpcs.h"

#include "Npc.h"

#include "../../Net/Packets/NpcInteractionPackets.h"
#include "../../IO/UI.h"
#include "../../IO/UITypes/UINpcTalk.h"
#include "../../IO/UITypes/UIShop.h"

#include <chrono>

namespace ms
{
	namespace
	{
		// NPC 对话防连发：对齐 MinMS MapNpcs::begin_talk 的门闩。
		// Window.cpp:363 每次 mousedown 都 send_cursor(true)→本处发一包 TalkToNPC；
		// 用户习惯「双击」时两次 mousedown 会发两包，s9 NPCTalkHandler.java:69
		// 见 getCM()!=null 直接 enableActions() 退回 → 第一包刚开的对话被第二包取消，
		// 表现为「双击半天才弹出/打不开」。加会话占用 + 去抖（>= 服务端 500ms 竞态窗）。
		bool s_npc_press_held = false;
		std::chrono::steady_clock::time_point s_last_npc_talk{};
		constexpr int64_t k_npc_talk_debounce_ms = 600; // >= s9 block_npc_race_condition(500ms)
	}

	void MapNpcs::draw(Layer::Id layer, double viewx, double viewy, float alpha) const
	{
		npcs.draw(layer, viewx, viewy, alpha);
	}

	void MapNpcs::update(const Physics& physics)
	{
		for (; !spawns.empty(); spawns.pop())
		{
			const NpcSpawn& spawn = spawns.front();

			int32_t oid = spawn.get_oid();

			// 同 oid 重新下发（脚本挪位、控制器 mode 0 传送）时必须吃新包的 position/fh：
			// 原来只 makeactive() 复用旧对象，新坐标被整包丢掉，NPC 就卡在老地方不动。
			if (npcs.contains(oid))
				npcs.remove(oid);

			// 旧图残留 spawn 包在当前图 x 处无平台时 instantiate 返回 nullptr，
			// 直接丢弃——不再让 NPC 用旧 fh 在新图落地后被重力拉到下方平台。
			if (auto obj = spawn.instantiate(physics))
				npcs.add(std::move(obj));
		}

		npcs.update(physics);
	}

	void MapNpcs::spawn(NpcSpawn&& spawn)
	{
		spawns.emplace(std::move(spawn));
	}

	void MapNpcs::remove(int32_t oid)
	{
		if (auto npc = npcs.get(oid))
			npc->deactivate();
	}

	void MapNpcs::clear_spawns()
	{
		// 旧图 NPC spawn 包若已入队未实例化，挺过 clear() 后会用旧 fh 坐标在
		// 新图找不到 foothold → onground=false → 被 GRAVFORCE 拉着坠落
		// （"切图时 NPC 掉落"）。待生成队列必须清空。
		std::queue<NpcSpawn>().swap(spawns);
	}

	void MapNpcs::reanchor_spawns(const Physics& physics)
	{
		// load 后对新旧 spawn 包按【当前图 foothold】重锚，替代一刀切 clear_spawns：
		// - fh/位置仍落在新图平台上 → 原样保留（服务端 fadeout 期间提前发来的新图包不被误杀）
		// - fh 指向旧图/竖墙/x 无平台 → resolve 回退按 x 就近选平台并回写 fh；
		//   当前图 x 处完全无平台则丢弃（旧图残留，避免掉进地图边界下方）。
		// 与 instantiate 时的 resolve 幂等，双保险。
		std::queue<NpcSpawn> kept;
		while (!spawns.empty())
		{
			NpcSpawn spawn = std::move(spawns.front());
			spawns.pop();

			SpawnPoint resolved = physics.resolve_spawn_point(spawn.get_position(), spawn.get_fh());
			if (resolved.fhid == 0)
				continue; // 旧图残留包：当前图无落脚点，丢弃

			spawn.set_fh(resolved.fhid);
			kept.push(std::move(spawn));
		}
		spawns.swap(kept);
	}

	void MapNpcs::clear()
	{
		npcs.clear();
		clear_spawns();
	}

	MapObjects * MapNpcs::get_npcs()
	{
		return &npcs;
	}

	// SEND_TV 文字层广播：遍历场域 NPC，把 5 行消息灌进所有 MapleTV 模板
	// （原生 broadcastTV 是全世界广播，但 TV 大屏只存在于自由市场等特定图，
	// 本端按「当前图上的 TV NPC」落文字；removeTV 传空 vector 收回台标）。
	void MapNpcs::broadcast_tv_message(const std::vector<std::string>& lines)
	{
		for (auto& map_object : npcs)
		{
			Npc* npc = static_cast<Npc*>(map_object.second.get());

			if (npc && npc->is_maple_tv())
				npc->set_tv_message(lines);
		}
	}

	Cursor::State MapNpcs::send_cursor(bool pressed, Point<int16_t> position, Point<int16_t> viewpos)
	{
		// 松手清 press 沿锁存；按住/双击序列的每一帧只认第一次按下。
		if (!pressed)
			s_npc_press_held = false;

		for (auto& map_object : npcs)
		{
			Npc* npc = static_cast<Npc*>(map_object.second.get());

			if (npc && npc->is_active() && npc->inrange(position, viewpos))
			{
				if (pressed)
				{
					// 只在「按下沿」发一次：双击的两次 mousedown 之间若未松手则被
					// s_npc_press_held 挡掉；正常点两次则由 600ms 去抖挡掉第二次包，
					// 避免服务端 getCM()!=null 分支 enableActions() 取消刚开的对话。
					if (!s_npc_press_held)
					{
						s_npc_press_held = true;

						// 会话占用门闩：对话框/商店已开时不再发 TalkToNPC（MinMS begin_talk 同款）。
						auto talk = UI::get().get_element<UINpcTalk>();
						auto shop = UI::get().get_element<UIShop>();
						const bool dialog_busy = (talk && talk->is_active()) || (shop && shop->is_active());

						auto now = std::chrono::steady_clock::now();
						auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
							now - s_last_npc_talk).count();

						if (!dialog_busy && elapsed >= k_npc_talk_debounce_ms)
						{
							s_last_npc_talk = now;
							TalkToNPCPacket(npc->get_oid()).dispatch();
						}
					}

					return Cursor::State::IDLE;
				}
				else
				{
					return Cursor::State::CANCLICK;
				}
			}
		}

		return Cursor::State::IDLE;
	}
}