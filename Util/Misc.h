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

#include "../Graphics/Text.h"

#include <iostream>
#include <unordered_map>
#include <list>
#include <vector>
#include <string>

namespace ms
{
	namespace string_conversion
	{
		template<typename T>
		inline T or_default(const std::string& str, T def)
		{
			try
			{
				int32_t intval = std::stoi(str);
				return static_cast<T>(intval);
			}
			catch (const std::exception& ex)
			{
				LOG(LOG_ERROR, __func__ << ": " << ex.what());

				return def;
			}
		}

		template<typename T>
		inline T or_zero(const std::string& str)
		{
			return or_default<T>(str, T(0));
		}
	};

	namespace string_format
	{
		// 超大整数按 亿/万 压缩显示，避免状态栏/属性窗经验值超宽。
		// 例：123456789 -> "1.23亿"，1234567 -> "123.46万"，1234 -> "1234"。
		std::string format_exp_compact(int64_t n);

		// Format a number string so that each three decimal points are separated by a comma
		void split_number(std::string& input);

		// Prefix an id with zeros so that it has the minimum specified length
		std::string extend_id(int32_t id, size_t length);

		// Skill.nx / Skill.wz 的命名空间目录名 = 技能 id 去掉末 4 位（不足 3 位补零）。
		// 7 位 id 得到 3 位（冒险家 110.img、211.img），8 位 id 得到 4 位
		// （骑士团 1000.img、战神 2112.img），4 位的新手 id 得到 000.img。
		// 证据：BeiDou-Server_s9 client/Skill.java:37 `this.job = id / 10000`
		//       + wz/Skill.wz 目录清单（100..522 三位、1000..2112 四位、000 新手）。
		std::string skill_namespace(int32_t skillid);

		// Pad a string with leading zeros to a specified length
		std::string pad_string(std::string str, size_t length);

		// Cut off a string at a specified width with an ellipsis
		void format_with_ellipsis(Text& input, int16_t width, uint16_t ellipsis_width = 2U, bool word_break = false);

		// Convert a string to lowercase letters
		std::string tolower(std::string str);
	};

	// P-B 查询兜底：返回实体根某个 .img 的 node。
	// 当前图聚合根（nl::nx::Mob/Npc）命中则直接返回；否则走隔离查询缓存
	// 直读该 .img（绝不重绑全局根，避免当前图渲染 node 悬垂）。
	// rootname 传 "Mob" 或 "Npc"；key 形如 "0100100.img"。
	// 返回的 node 在下次同 root 的实体查询前可靠，调用方须即时取用/转 Texture。
	namespace entity
	{
		nl::node node(const char* rootname, const std::string& key);
	}

	namespace bytecode
	{
		// Check if a bit mask contains the specified value
		bool compare(int32_t mask, int32_t value);
	}

	namespace NxHelper
	{
		namespace Map
		{
			struct MapInfo
			{
				std::string description;
				std::string name;
				std::string street_name;
				std::string full_name;
			};

			// Returns all relative map info
			MapInfo get_map_info_by_id(int32_t mapid);

			// Returns the category of a map
			std::string get_map_category(int32_t mapid);

			// Returns a list of all life on a map (Mobs and NPCs)
			std::unordered_map<int64_t, std::pair<std::string, std::string>> get_life_on_map(int32_t mapid);
			// 2026-11-30 世界地图 tip：按 life id 统计同屏数量（参考端 ×N 聚合显示）。
			std::unordered_map<int64_t, int32_t> get_life_counts_on_map(int32_t mapid);

			// Structured mob spawn info for world-map side panels (deduped, sorted).
			struct MapMobInfo
			{
				int32_t id = 0;
				std::string name;
				int16_t level = 0;
				// maxHP from Mob.img/info; 0 when the node is missing.
				int32_t max_hp = 0;
				// exp from Mob.img/info/exp; 0 when the node is missing.
				int32_t exp = 0;
				// boss flag from Mob.img/info/boss; false when the node is missing.
				bool boss = false;
				// 192 elemAttr code (I/L/F/S/H/D/P + 0..3); empty when no data.
				std::string elem_attr;
			};

			// Unique mobs on a map (life type "m"), sorted by level then id.
			std::vector<MapMobInfo> get_mobs_on_map(int32_t mapid);

			// One searchable entry for the map-search panel.
			// kind 区分结果类型：0=地图(field) 1=怪物(mob) 2=NPC。
			// mapid 字段：对地图是地图 id；对 mob/npc 是其实体 id（跳转/选中时
			// 由调用方按 kind 分流），map_of 记录该实体首次出现的地图 id。
			struct MapSearchEntry
			{
				int32_t id = 0;
				std::string name;
				std::string street;
				uint8_t kind = 0;
				int32_t map_of = 0;
			};

			// 统一检索索引：地图名/街名 + 怪物名 + NPC 名，built once and cached。
			// 供 192 原生搜索轨与 UIMapSearchPanel 共用。
			std::vector<MapSearchEntry> get_map_search_index();

			// 反查某实体(mob/npc)首次出现的地图 id；找不到返回 0。带 memo 缓存，
			// 只在选中搜索结果的怪物/NPC 行时调用，不在启动阶段扫全图。
			int32_t find_map_of_life(int32_t life_id, uint8_t kind);

			// Returns the name of the node, under which the argument map id is in
			nl::node get_map_node_name(int32_t mapid);
		}
	}

	namespace single_console
	{
		void log_message(std::string message);

		static std::list<std::string> log_history;
	}
}