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

#include "Combat/Combat.h"
#include "MapleMap/MapBackgrounds.h"
#include "MapleMap/MapDrops.h"
#include "MapleMap/MapEffect.h"
#include "MapleMap/MapFieldMarkers.h"
#include "MapleMap/MapGuildBoss.h"
#include "MapleMap/MapNpcs.h"
#include "MapleMap/MapPortals.h"
#include "MapleMap/MapTilesObjs.h"

#include "../Timer.h"

#include "../IO/KeyType.h"

#include <chrono>
#include <unordered_map>

namespace ms
{
	class Stage : public Singleton<Stage>
	{
	public:
		Stage();

		void init();

		// Loads the map to display
		void load(int32_t mapid, int8_t portalid);
		// Remove all map objects and graphics
		// keep_weather=true：换图/退商城时保留天气状态，避免 clear→0x373D apply
		// 之间出现"闪白天"窗口与路灯重新暖灯。登录/退出仍用默认 false 彻底清空。
		void clear(bool keep_weather = false);

		// 视口分辨率变化钩子（多分辨率自适应）：进游戏 / 游戏内切档后由
		// SetFieldHandlers::apply_game_viewsize 调用，主动刷新背景平铺参数。
		// 即便漏调，Background::draw 每帧也会按 Constants 实时重算，属双保险。
		void on_viewport_changed();

		// Construct the player from a character entry
		void loadplayer(const CharEntry& entry);

		// Character-select snapshot for in-game CHANGE_CHANNEL rejoin: UICharSelect
		// is destroyed once the game state is entered, so SET_FIELD after a channel
		// hop must rebuild the player from this snapshot (mirrors MinMS Stage API).
		void store_char_entry(const CharEntry& entry);
		const CharEntry& get_char_entry() const;
		bool has_char_entry(int32_t cid) const;

		// Call 'draw()' of all objects on stage
		void draw(float alpha) const;
		// Calls 'update()' of all objects on stage
		void update();

		// Show a character effect
		void show_character_effect(int32_t cid, CharEffect::Id effect);

		// Send key input to the stage
		void send_key(KeyType::Id keytype, int32_t keycode, bool pressed);
		// Send mouse input to the stage
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursor_position);

		// Check if the specified id is the player's id
		bool is_player(int32_t cid) const;

		// 返回当前地图物理世界（foothold 树），切图 spawn 重锚/落点校验用
		const Physics& get_physics() const;
		// Returns a reference to the NPCs on the current map
		MapNpcs& get_npcs();
		// Returns a reference to the other characters on the current map
		MapChars& get_chars();
		// Returns a reference to the mobs on the current map
		MapMobs& get_mobs();
		// Returns a reference to the reactors on the current map
		MapReactors& get_reactors();
		// Returns a reference to the drops on the current map
		MapDrops& get_drops();
		// Field placeholders (summon/mist/door/kite/dragon) until full sprites
		MapFieldMarkers& get_field_markers();
		/// 公会 PQ healer/pulley 物件（有地图属性时才加载）
		MapGuildBoss& get_guild_boss();
		// Returns a reference to the Player
		Player& get_player();
		// Return a reference to the attack and buff component
		Combat& get_combat();
		// Returns the current map ID
		int32_t get_mapid();

		// Return a pointer to a character, possibly the player.
		Optional<Char> get_character(int32_t cid);
		// 按名查找地图上已加载角色的 oid（聊天点名「查看角色信息」用）。找不到返回 -1。
		int32_t find_character_id(const std::string& name) const;

		// Set a map effect
		void add_effect(std::string path);
		// Clear screen map effect
		void clear_effect();
		// Camera (tremble / view)
		Camera& get_camera();

		// Get the total up time of the client
		int64_t get_uptime();
		// Get the level at the start of the client
		uint16_t get_uplevel();
		// Get the EXP at the start of the client
		int64_t get_upexp();

		// Notify the server that the player has moved maps
		void transfer_player();

	private:
		void load_map(int32_t mapid);
		void respawn(int8_t portalid);
		void check_portals(MapPortals::PortalScope scope);
		void check_seats();
		void check_ladders(bool up);
		void check_drops();
		/// 宠物自动拾取（PET_LOOT 170，独立于手动 Z；按 MinMS try_pet_loot 语义节流）。
		void try_pet_loot();
		void check_touch_reactors();
		/// 自然回血/回蓝：累计 TIMESTEP 满 10s 发 HEAL_OVER_TIME(89)。
		void try_heal_over_time();
		/// 宠物自动补血（MinMS Stage.cpp:1108-1164）：HP/MP 低于警报阈值时，
		/// 用绑定的药水 id 从 USE 背包找槽发 PET_AUTO_POT(171)。
		void try_pet_auto_pot();
		int32_t touching_reactor_oid = 0;
		uint16_t hot_accum_ms = 0;
		uint16_t pet_autopot_cd_ = 0; // 自动补血节流（ms），防每帧刷包
		/// 宠物自动拾取节流（ms），与 MinMS PICKUP_INTERVAL_MS=100 对齐。
		/// 2026-12-09: 回归 083 原生纯「半径内查找即发包」；删除 192 遗留的
		/// per-drop 3s 去重与逐宠拾取锁，宠物不再主动走向掉落物。
		uint16_t pet_loot_cd_ = 0;

		enum State
		{
			INACTIVE,
			TRANSITION,
			ACTIVE
		};

		Camera camera;
		Physics physics;
		Player player;
		// Snapshot of the login-time CharEntry, kept across map/channel changes so
		// SET_FIELD after an in-game channel switch can rebuild the player without UICharSelect.
		CharEntry char_entry{ {}, {}, 0 };

		Optional<Playable> playable;
		State state;
		int32_t mapid;

		// Wave 4：AUTO_AGGRO 上报节流 —— 碰撞检测每帧跑，同一怪 1s 内只报
		// 一次（等效原生的"进入接触"事件式上报；本端无接触沿检测，值为近似，
		// NO-NATIVE-EXACT）。Stage::clear() 换图时清空。
		std::unordered_map<int32_t, std::chrono::steady_clock::time_point> aggro_sent;
		// TOUCH_MONSTER_ATTACK 节流：身体压力/能量满触怪，同 oid 500ms 一发。
		std::unordered_map<int32_t, std::chrono::steady_clock::time_point> touch_atk_sent;

		// debug.gm_smoke 自驱动（仅 GM 冒烟，生产默认关）：进图后延时 3s 发一次
		// ADMIN_COMMAND 刷怪包，用来在没有输入注入手段的环境里造测试怪。
		// 三态：0=未触发 1=已排队(计时中) 2=已发/本图不再发。
		int smoke_state = 0;
		std::chrono::steady_clock::time_point smoke_armed_at;

		MapInfo mapinfo;
		MapTilesObjs tilesobjs;
		MapBackgrounds backgrounds;
		MapPortals portals;
		MapReactors reactors;
		MapNpcs npcs;
		MapChars chars;
		MapMobs mobs;
		MapDrops drops;
		MapFieldMarkers field_markers;
		MapGuildBoss guild_boss;
		MapEffect effect;

		Combat combat;

		std::chrono::time_point<std::chrono::steady_clock> start;
		uint16_t levelBefore;
		int64_t expBefore;
	};
}