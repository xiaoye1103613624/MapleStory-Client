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
#include "MapMobs.h"
#include "Mob.h"

#include "../../Util/DiagTrace.h"
#include "../Stage.h"
#include "../Physics/Physics.h"

#include <algorithm>
#include <iostream>
#include <map>
#include <vector>

namespace ms
{
	void MapMobs::draw(Layer::Id layer, double viewx, double viewy, float alpha) const
	{
		mobs.draw(layer, viewx, viewy, alpha);
	}

	void MapMobs::update(const Physics& physics)
	{
		// 2026-11-30 根治"野外怪跟随到城镇"（用户权威事实：城镇不刷怪）：
		// 城镇地图 life 无 type=m，本就不该有任何怪。若因时序/oid 复用混入了
		// spawn 包（野外残留或服务端误下发），这里一律丢弃、且清掉场上所有怪。
		// 这比 fh/x 启发式更可靠——直接用"本图是否允许怪物"这个语义判据。
		if (!mobs_allowed)
		{
			while (!spawns.empty()) spawns.pop();
			mobs.clear();
			removal.clear();
			return;
		}

		// 2026-11-29 根治"野外→城镇怪物残留 + 从空中掉落 + 无伤害血条"：
		// 判定必须在【当前图 physics】下做，且是实例化前的每帧关口——
		// spawn() 入队时拿到的是旧图 physics（fadeout 期间 Stage::load 未执行），
		// 用旧 fh 判定必然放过旧图包、误杀新图包。这里每帧用 Stage 传入的
		// 当前 physics 调 resolve_spawn_point（x 坐标参与），旧图包 x 不在
		// 当前图任何平台 → fhid==0 → 丢弃；合法包按当前图平台落地。
		for (; !spawns.empty(); spawns.pop())
		{
			MobSpawn spawn = std::move(spawns.front());

			const uint16_t orig_fh = spawn.get_fh();
			const Point<int16_t> orig_pos = spawn.get_position();
			const SpawnPoint resolved = physics.get_fht().resolve_spawn_point(
				orig_pos, orig_fh);
			// 路径类型：DROP(fhid=0) / FALLBACK(fh 失配就近重锚) / NORMAL(fh 有效保留真 y)
			const char* path = resolved.fhid == 0 ? "DROP"
				: (resolved.fhid != orig_fh ? "FALLBACK" : "NORMAL");
			const bool y_changed = (resolved.fhid != orig_fh && resolved.position.y() != orig_pos.y());

			// 2026-12-14 诊断：区分「同 oid 模板复用 / fh 回退改 y / mobs_allowed 误清」三假设。
			// 历史 ROUND3 漏打 template id 导致"最可能"假设悬空至今，这次补齐。
			// 字段：map/oid/新模板id/旧模板id/x/y/orig_fh/resolved_fh/path/y_changed/mobs_allowed/action
			{
				Optional<Mob> existing = mobs.get(spawn.get_oid());
				const int32_t old_id = existing ? existing->get_id() : 0;
				const char* action = (resolved.fhid == 0) ? "DROP"
					: (existing ? (old_id == spawn.get_id() ? "REFRESH_SAME" : "REFRESH_TEMPLATE_CHANGED") : "ADD");
				diag::trace("[MOBSPAWN-DIAG] map=" + std::to_string(Stage::get().get_mapid())
					+ " oid=" + std::to_string(spawn.get_oid())
					+ " id=" + std::to_string(spawn.get_id())
					+ " old_id=" + std::to_string(old_id)
					+ " x=" + std::to_string(orig_pos.x()) + " y=" + std::to_string(orig_pos.y())
					+ " resolved_y=" + std::to_string(resolved.position.y())
					+ " fh=" + std::to_string(orig_fh) + " rfh=" + std::to_string(resolved.fhid)
					+ " path=" + path
					+ " y_changed=" + (y_changed ? "1" : "0")
					+ " allowed=" + (mobs_allowed ? "1" : "0")
					+ " action=" + action);
			}

			if (resolved.fhid == 0)
				continue; // 旧图残留包：x 不在当前图任何平台，绝不实体化

			// fh 被重解析（旧图包 fh 失效走回退）才回写落点；正常包保持服务端真 y。
			if (resolved.fhid != orig_fh)
			{
				spawn.set_fh(resolved.fhid);
				spawn.set_position(resolved.position);
			}

			if (Optional<Mob> mob = mobs.get(spawn.get_oid()))
			{
				// 同 oid 的整包重下发（换控制器 / 脚本重 spawn）要连落位一起吃：
				// 原来只 makeactive() 复用旧对象，新坐标、姿态、队伍全被丢掉。
				mob->refresh(spawn.get_mode(), spawn.get_stance(), spawn.get_fh(),
					spawn.get_team(), spawn.is_newspawn(), spawn.get_position(),
					spawn.get_spawn_effect(), spawn.is_parented(), spawn.get_parent_oid());
			}
			else
			{
				mobs.add(spawn.instantiate());
			}
		}

		// 显式回收：对齐 Angel CMobPool::OnMobLeaveField 的 ZMap::RemoveKey。
		// 死亡表现与对象回收解耦——此处按动画结束 / 兜底帧数从池显式删除死体，
		// 不再依赖 Mob::update() 返回 -1 作为唯一删除路径。
		for (auto iter = removal.begin(); iter != removal.end();)
		{
			int32_t oid = iter->first;
			uint16_t& frames = iter->second;

			bool done = false;

			if (Optional<Mob> mob = mobs.get(oid))
				done = mob->is_dead() || --frames == 0;
			else
				done = true; // 已被别处（换图/重置）移除

			if (done)
			{
				mobs.remove(oid);
				iter = removal.erase(iter);
			}
			else
			{
				++iter;
			}
		}

		mobs.update(physics);
	}

	void MapMobs::spawn(MobSpawn&& spawn, const Physics* physics)
	{
		// 2026-11-29：入队时不做 fh 判定——这里 physics 可能是【旧图】的（fadeout
		// 期间 Stage::load 未执行），用旧图 foothold 判新图包会误杀、判旧图包会放过。
		// 真正的判定下沉到 update()：每帧用 Stage 传入的【当前图 physics】
		// resolve_spawn_point 双判据 + 回写（MinMS instantiate(physics) 同口径）。
		(void)physics;
		spawns.emplace(std::move(spawn));
	}

	void MapMobs::remove(int32_t oid, int8_t animation)
	{
		if (Optional<Mob> mob = mobs.get(oid))
		{
			// 收包即改变活体语义：kill() 立即停用移动/攻击/受伤/碰撞并启动死亡表现；
			// is_alive() 随后返回 false，怪不再移动/攻击/显示血条。死体回收交池层显式完成。
			mob->kill(animation);

			if (animation == 0)
			{
				// 立即消失（无动画可播）：直接显式从池删除，对齐 Angel OnMobLeaveField。
				mobs.remove(oid);
			}
			else
			{
				// 有死亡表现（die/fade）：登记到显式回收队列，等动画结束或兜底帧数再删。
				removal.emplace_back(oid, MOB_REMOVAL_FRAMES);
			}
		}

		// 分裂怪跟随父怪（spawn 尾段 effect==-3 雪藏）：父怪在这里被击杀 ⇒ 唤醒子怪。
		// 服务端对 -3 怪不再补发 SPAWN_MOB（s9 spawnMonsterInternal:1554-1558 只写
		// -3+parentOid，客户端职责就是本地雪藏/唤醒），不接这一步扎昆之手类怪永不出现。
		for (auto& mmo : mobs)
		{
			Mob* m = static_cast<Mob*>(mmo.second.get());

			if (m && m->is_dormant() && m->get_parent_oid() == oid)
				m->wake();
		}
	}

	void MapMobs::clear_spawns()
	{
		// 与 MapDrops/MapNpcs 同理，待生成 mob spawn 队列必须清空，否则旧图
		// 怪物包在新图 foothold 上重播 movepath，视觉残留/越界。
		std::queue<MobSpawn>().swap(spawns);
	}

	void MapMobs::reanchor_spawns(const Physics& physics)
	{
		// 对齐 MapNpcs::reanchor_spawns（MapNpcs.cpp:72-93）：
		// MobSpawn::instantiate 不查物理，旧图残留包会带旧 fh/坐标实体化到新图。
		// 这里按当前图 foothold 重锚：fh 有效则保留（新图合法包），当前图 x 处无
		// 落脚点则丢弃（旧图残留）。与 NPC 同款，不另起炉灶。
		std::queue<MobSpawn> kept;
		while (!spawns.empty())
		{
			MobSpawn spawn = std::move(spawns.front());
			spawns.pop();

			// 2026-11-29 根治"野外→城镇怪物残留 + 从空中掉落"：
			// 上一版只用 resolve 判 fhid==0 却【没回写】，旧图包的 fh 原样保留
			// → Mob 用旧 fh 落地 → 从空中掉、且收不到新图 DAMAGED 包（无伤害/血条）。
			// resolve_spawn_point 的回退路径对"fh 失效但 x 落在当前图平台内"的包
			// 会返回就近平台 fhid≠0（FootholdTree.cpp:519-525）——这正是旧图包
			// 混过判定的原因。所以必须像 NPC 那样【回写 resolved.fhid 与 position】：
			// 合法包按当前图平台重新落地，旧图残留包（x 不在任何平台）fhid==0 丢弃。
			const uint16_t orig_fh = spawn.get_fh();
			const Point<int16_t> orig_pos = spawn.get_position();
			const SpawnPoint resolved = physics.get_fht().resolve_spawn_point(
				orig_pos, orig_fh);
			const char* path = resolved.fhid == 0 ? "DROP"
				: (resolved.fhid != orig_fh ? "FALLBACK" : "NORMAL");
			// 2026-12-14 诊断：fadeout 阶段的重锚路径（区分于 update 阶段）
			diag::trace("[MOBREANCHOR-DIAG] map=" + std::to_string(Stage::get().get_mapid())
				+ " oid=" + std::to_string(spawn.get_oid())
				+ " id=" + std::to_string(spawn.get_id())
				+ " x=" + std::to_string(orig_pos.x()) + " y=" + std::to_string(orig_pos.y())
				+ " resolved_y=" + std::to_string(resolved.position.y())
				+ " fh=" + std::to_string(orig_fh) + " rfh=" + std::to_string(resolved.fhid)
				+ " path=" + path);
			if (resolved.fhid == 0)
				continue; // 旧图残留包：x 不在当前图任何平台

			// 仅当 fh 被重解析（旧图包 fh 失效、走回退路径就近落地）才回写；
			// 正常包（fh 有效且水平覆盖 x）保持服务端真 y 不动，避免破坏移动预测。
			if (resolved.fhid != orig_fh)
			{
				spawn.set_fh(resolved.fhid);
				spawn.set_position(resolved.position);
			}
			kept.push(std::move(spawn));
		}
		spawns.swap(kept);
	}

	void MapMobs::clear()
	{
		mobs.clear();
		clear_spawns();
		removal.clear();	// 补齐漏清的显式回收队列（MapMobs.h:85），零风险
	}

	void MapMobs::set_control(int32_t oid, bool control)
	{
		int8_t mode = control ? 1 : 0;

		if (Optional<Mob> mob = mobs.get(oid))
			mob->set_control(mode);
	}

	void MapMobs::set_next_skill(int32_t oid, bool use, int8_t skill, int8_t level)
	{
		if (Optional<Mob> mob = mobs.get(oid))
			mob->set_next_skill(use, skill, level);
	}

	void MapMobs::send_mobhp(int32_t oid, int8_t percent, uint16_t playerlevel)
	{
		if (Optional<Mob> mob = mobs.get(oid))
			mob->show_hp(percent, playerlevel);
	}

	void MapMobs::send_movement(int32_t oid, Point<int16_t> start, std::vector<Movement>&& movements,
		uint8_t skillbyte, int8_t skillid, int8_t skilllevel, int16_t poption)
	{
		if (Optional<Mob> mob = mobs.get(oid))
			mob->send_movement(start, std::move(movements), skillbyte, skillid, skilllevel, poption);
	}

	void MapMobs::send_attack(AttackResult& result, const Attack& attack, const std::vector<int32_t>& targets, uint8_t mobcount)
	{
		for (auto& target : targets)
		{
			if (Optional<Mob> mob = mobs.get(target))
			{
				result.damagelines[target] = mob->calculate_damage(attack);
				result.mobcount++;

				if (result.mobcount == 1)
					result.first_oid = target;

				if (result.mobcount == mobcount)
					result.last_oid = target;
			}
		}
	}

	void MapMobs::apply_damage(int32_t oid, int32_t damage, bool toleft, const AttackUser& user, const SpecialMove& move, bool lethal)
	{
		if (Optional<Mob> mob = mobs.get(oid))
		{
			mob->apply_damage(damage, toleft, lethal);

			// TODO: Maybe move this into the method above too?
			move.apply_hiteffects(user, *mob);
		}
	}

	bool MapMobs::contains(int32_t oid) const
	{
		return mobs.contains(oid);
	}

	int32_t MapMobs::find_colliding(const MovingObject& moveobj) const
	{
		Range<int16_t> horizontal = Range<int16_t>(moveobj.get_last_x(), moveobj.get_x());
		Range<int16_t> vertical = Range<int16_t>(moveobj.get_last_y(), moveobj.get_y());

		Rectangle<int16_t> player_rect = {
			horizontal.smaller(),
			horizontal.greater(),
			static_cast<int16_t>(vertical.smaller() - 50),
			vertical.greater()
		};

		auto iter = std::find_if(
			mobs.begin(),
			mobs.end(),
			[&player_rect](auto& mmo)
			{
				Optional<Mob> mob = mmo.second.get();
				return mob && mob->is_alive() && mob->is_in_range(player_rect);
			}
		);

		if (iter == mobs.end())
			return 0;

		return iter->second->get_oid();
	}

	MobAttack MapMobs::create_attack(int32_t oid) const
	{
		if (Optional<const Mob> mob = mobs.get(oid))
			return mob->create_touch_attack();
		else
			return {};
	}

	Point<int16_t> MapMobs::get_mob_position(int32_t oid) const
	{
		if (auto mob = mobs.get(oid))
			return mob->get_position();
		else
			return Point<int16_t>(0, 0);
	}

	Point<int16_t> MapMobs::get_mob_head_position(int32_t oid) const
	{
		if (Optional<const Mob> mob = mobs.get(oid))
			return mob->get_head_position();
		else
			return Point<int16_t>(0, 0);
	}

	MapObjects* MapMobs::get_mobs()
	{
		return &mobs;
	}
}