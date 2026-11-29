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

#include "ActiveBuffs.h"
#include "MarriageInfo.h"
#include "MonsterBook.h"
#include "PassiveBuffs.h"
#include "QuestLog.h"
#include "SkillBook.h"
#include "TeleportRock.h"


#include "Inventory/Inventory.h"
#include "Look/TamingMobLook.h"

#include "../Gameplay/Playable.h"

#include "../Gameplay/Combat/Skill.h"
#include "../Gameplay/MapleMap/Layer.h"
#include "../Gameplay/MapleMap/MapInfo.h"
#include "../Gameplay/Physics/FootholdTree.h"

namespace ms
{
	class Player : public Playable, public Char
	{
	public:
		// Construct a player object from the given character entry
		Player(const CharEntry& entry);
		Player();

		// Draw the player
		void draw(Layer::Id layer, double viewx, double viewy, float alpha) const;
		// Update the player's animation, physics and states.
		int8_t update(const Physics& physics) override;
		// Set flipped ignore if attacking
		void set_direction(bool flipped) override;
		// Set state ignore if attacking
		void set_state(State stance) override;
		// Force the player into the dead state (HP reached 0). 服务端权威 HP=0 时由
		// ChangeStatsHandler 调用：清攻击态后强制切 DIED 并播 dead stance，避免
		// set_state 在 attacking 时拒切导致「血0仍站立」。
		void die();

		// Respawn the player at the given position
		void respawn(Point<int16_t> position, bool underwater);
		// Sends a Keyaction to the player's state, to apply forces, change the state and other behavior.
		void send_action(KeyAction::Id action, bool pressed);
		// Recalculates the total stats from base stats, inventories and skills.
		void recalc_stats(bool equipchanged);
		// Change the equipment at the specified slot and recalculate stats
		void change_equip(int16_t slot);
		// Use the item from the player's inventory with the given id
		void use_item(int32_t itemid);

		// Return if the player is attacking
		bool is_attacking() const;
		// Return whether the player can attack or not
		bool can_attack() const;
		// 攻击技能/普攻共用门禁（不含落地/空中细分；MinMS Player::can_cast_attack）
		bool can_cast_attack() const;
		// Return whether the player can use a skill or not
		SpecialMove::ForbidReason can_use(const SpecialMove& move) const;
		// Create an attack struct using the player's stats
		Attack prepare_attack(bool skill) const;

		// Execute a rush movement
		void rush(double targetx);
		// 激退射杀(5201006)：施放时向后跳，MinMS Player::recoil_hop 同源纯客户端位移。
		void apply_recoil(int32_t skill_level);

		// 2026-11-22：脚本/四转职业技能的本地位移（MinMS Combat::apply_use_movement/
		// apply_teleport 同源）。服务端仍权威结算 MP 与位置回包，这里只补原生手感。
		// apply_flash_jump: 二段跳（4111006），仅在空中且本次离地未用过时给冲量。
		bool apply_flash_jump(int32_t skillid, int32_t level);
		// apply_teleport: 法师/祭司瞬移（2101002/2201002/2301001），按方向键或朝向
		// 在 foothold 上选落点并直接位移；返回是否成功位移。
		bool apply_teleport(int32_t skillid, int32_t range);
		// 着地时复位二段跳一次性限制（由 PlayerStandState::initialize 调用）。
		void reset_flash_jump() { flash_jump_used = false; }
		bool has_flash_jumped() const { return flash_jump_used; }

		// Check whether the player is invincible
		bool is_invincible() const override;
		// Handle an attack to the player
		MobAttackResult damage(const MobAttack& attack);

		// Apply a buff to the player
		void give_buff(Buff buff);
		// Cancel a buff
		void cancel_buff(Buffstat::Id stat);
		// Return whether the buff is active
		bool has_buff(Buffstat::Id stat) const;
		// Current buff value (0 if inactive)
		int16_t get_buff_value(Buffstat::Id stat) const;
		// Skill id attached to active buff (0 if none)
		int32_t get_buff_skillid(Buffstat::Id stat) const;
		// 潜行已持续秒数（ASSASSINATE 倍率用）：无 DARKSIGHT 返回 0。
		int32_t stealth_seconds() const;
		// Duration ms from last GIVE_BUFF（本地明细窗倒计时用）
		int32_t get_buff_duration(Buffstat::Id stat) const;

		// Change a skill
		void change_skill(int32_t skill_id, int32_t level, int32_t masterlevel, int64_t expiration);
		// Put a skill on cooldown
		void add_cooldown(int32_t skill_id, int32_t time);
		// Check if a skill is on cooldown
		bool has_cooldown(int32_t skill_id) const;
		// 剩余冷却毫秒（无冷却返回 0），供快捷格 CD 遮罩绘制。
		int32_t get_cooldown_remaining(int32_t skill_id) const;
		// 冷却总时长毫秒（无冷却返回 0）。四源深核 D2：remain/total 画精确比例遮罩，
		// 总时长来自 s9 234 包下发的 cooltime 秒（PlayerHandlers.cpp AddCooldownHandler）。
		int32_t get_cooldown_total(int32_t skill_id) const;

		// Change the player's level, display the "level up" effect.
		void change_level(uint16_t level);
		// Change the player's job, display the job change effect.
		void change_job(uint16_t jobid);

		// Return the character's level
		uint16_t get_level() const override;
		// Return the character's level of a skill
		int32_t get_skilllevel(int32_t skillid) const override;
		// Return the character's attacking speed
		int8_t get_integer_attackspeed() const override;

		// Returns the current walking force, calculated from the total ES_SPEED stat.
		float get_walkforce() const;
		// Returns the current jumping force, calculated from the total ES_JUMP stat.
		float get_jumpforce() const;
		// Returns the climbing force, calculated from the total ES_SPEED stat.
		float get_climbforce() const;
		// Returns the flying force
		float get_flyforce() const;

		// Return whether the player is underwater
		bool is_underwater() const;
		// Returns if a Keyaction is currently active 
		bool is_key_down(KeyAction::Id action) const;
		// Return a pointer to the ladder the player is on
		Optional<const Ladder> get_ladder() const;

		// Change players position to the seat's position and stance to Char::State::SIT
		void set_seat(Optional<const Seat> seat);
		// Change players x-position to the ladder x and change stance to Char::State::LADDER or Char::State::ROPE
		void set_ladder(Optional<const Ladder> ladder);
		// Sets a quick cooldown on climbing so when jumping off a ladder or rope, it doesn't start climb again.
		void set_climb_cooldown();
		// Checks if the player can climb
		bool can_climb();

		// 商城预览沙盒：改用本地 FootholdTree，且 update 时不发 MovePlayer/MovePet。
		void use_sandbox_fht(const FootholdTree* tree);
		bool is_sandbox() const { return sandbox_fht != nullptr; }

		// Obtain a reference to the player's stats
		CharStats& get_stats();
		// Obtain a reference to the player's stats
		const CharStats& get_stats() const;
		// Obtain a reference to the player's inventory
		Inventory& get_inventory();
		// Obtain a reference to the player's inventory
		const Inventory& get_inventory() const;
		// Obtain a reference to the player's skills
		SkillBook& get_skills();
		// Obtain a reference to the player's QuestLog
		QuestLog& get_quests();
		// Obtain a reference to the player's TeleportRock locations
		TeleportRock& get_teleportrock();
		// Obtain a reference to the player's MonsterBook
		MonsterBook& get_monsterbook();
		// 结婚/订婚数据（登录 addRingInfo 的 marriage 块 + MARRIAGE_RESULT mode11 更新）
		MarriageInfo& get_marriage();
		const MarriageInfo& get_marriage() const;

		// 本地玩家选择的伤害皮肤 id（0=默认 BasicEff），登录由 DAMAGE_SKIN(247) 包下发。
		int32_t get_damage_skin() const { return damageSkin; }
		void set_damage_skin(int32_t v) { damageSkin = v; }

	private:
		CharStats stats;
		Inventory inventory;
		SkillBook skillbook;

		// 二段跳一次性限制：一次离地只允许一次，着地由 PlayerStandState 复位。
		bool flash_jump_used = false;
		// 瞬移本地节流（毫秒）：对齐 Angel TryRegisterTeleport@0x957b74 的 120ms
		// 间隔，服务端 SPECIAL_MOVE 回包不保证到达（单机/离线端），故本地自守门，
		// 避免连按方向键瞬间多次位移造成「没有间隔 / 卡地图」。在 Player::update
		// 随其它 CD 一起按 TIMESTEP 递减。
		int32_t teleport_throttle = 0;
		QuestLog questlog;
		TeleportRock teleportrock;
		MonsterBook monsterbook;
		MarriageInfo marriage;

		EnumMap<Buffstat::Id, Buff> buffs;
		// DARKSIGHT 施加时刻（毫秒，steady_clock）：ASSASSINATE 潜行秒数倍率用。
		// 不依赖 buff.duration 递减（普通 buff 只等服务端 reset），与 reset 解耦。
		int64_t dark_sight_applied = 0;
		ActiveBuffs active_buffs;
		PassiveBuffs passive_buffs;

		// 技能冷却剩余毫秒（update 递减）。
		std::unordered_map<int32_t, int32_t> cooldowns;
		// 技能冷却总时长毫秒（供 CD 遮罩 remain/total 比例；add_cooldown 时同存）。
		std::unordered_map<int32_t, int32_t> cooldown_totals;

		std::map<KeyAction::Id, bool> keysdown;

		Movement lastmove;
		Movement lastpetmove[3];

		Randomizer randomizer;

		Optional<const Ladder> ladder;
		TimedBool climb_cooldown;

		bool underwater;

		int32_t damageSkin = 0;

		const FootholdTree* sandbox_fht = nullptr;

		// 最小坐骑预览（MONSTER_RIDING + TAMEDMOB）；非完整 CActionMan。
		mutable TamingMobLook mount_look;
		void sync_mount_look() const;
	};
}