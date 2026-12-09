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

#include <map>
#include <unordered_map>
#include <vector>

namespace ms
{
	// Class that stores all information about the skills of an individual character
	class SkillBook
	{
	public:
		void set_skill(int32_t id, int32_t level, int32_t masterlevel, int64_t expiration);
		// 服务端 changeSkillLevel(newLevel=-1) 表示技能被回收：必须从 skillbook 移除条目，
		// 否则 level=-1 残留会被技能栏/键位施放路径取到（-1 级 Stats 空壳 → 施放崩溃）。
		void remove_skill(int32_t id);

		bool has_skill(int32_t id) const;
		int32_t get_level(int32_t id) const;
		int32_t get_masterlevel(int32_t id) const;
		int64_t get_expiration(int32_t id) const;

		// Return id and level of all passive skills
		// An ordered map is used so that lower passive skills don't override higher ones
		std::map<int32_t, int32_t> collect_passives() const;

		// Return id and level of all required skills
		std::unordered_map<int32_t, int32_t> collect_required(int32_t id) const;

		// 2026-11-30：返回已学 V 技能(4xxxxxxx, level>0)——五转技能不在职业img里，
		// 技能栏四转tab据此追加显示（服务端给什么就显示什么，不硬编码id表）。
		std::vector<int32_t> collect_vskills() const;
		// 2026-11-30：6转HEXA技能（id形如1141500/1241500…，尾号1500、7位）——VI页签显示。
		std::vector<int32_t> collect_hexaskills() const;

	private:
		struct SkillEntry
		{
			int32_t level;
			int32_t masterlevel;
			int64_t expiration;
		};

		std::unordered_map<int32_t, SkillEntry> skillentries;
	};
}
