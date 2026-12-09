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
#include "SkillBook.h"

#include <algorithm>

#include "../Data/SkillData.h"

namespace ms
{
	void SkillBook::set_skill(int32_t id, int32_t level, int32_t mlevel, int64_t expire)
	{
		skillentries[id] = { level, mlevel, expire };
	}

	void SkillBook::remove_skill(int32_t id)
	{
		skillentries.erase(id);
	}

	bool SkillBook::has_skill(int32_t id) const
	{
		return skillentries.count(id) > 0;
	}

	int32_t SkillBook::get_level(int32_t id) const
	{
		auto iter = skillentries.find(id);

		if (iter == skillentries.end())
			return 0;

		return iter->second.level;
	}

	int32_t SkillBook::get_masterlevel(int32_t id) const
	{
		auto iter = skillentries.find(id);

		if (iter == skillentries.end())
			return 0;

		return iter->second.masterlevel;
	}

	int64_t SkillBook::get_expiration(int32_t id) const
	{
		auto iter = skillentries.find(id);

		if (iter == skillentries.end())
			return 0;

		return iter->second.expiration;
	}

	std::map<int32_t, int32_t> SkillBook::collect_passives() const
	{
		std::map<int32_t, int32_t> passives;

		for (auto& iter : skillentries)
			if (SkillData::get(iter.first).is_passive())
				passives.emplace(iter.first, iter.second.level);

		return passives;
	}

	std::vector<int32_t> SkillBook::collect_vskills() const
	{
		// 2026-11-30：V技能=4xxxxxxx（id/10000∈40000..40005，对齐197 isVSkill）且已学(level>0)。
		std::vector<int32_t> result;
		for (const auto& iter : skillentries)
		{
			const int32_t bucket = iter.first / 10000;
			if (iter.second.level > 0 && bucket >= 40000 && bucket <= 40005)
				result.push_back(iter.first);
		}
		std::sort(result.begin(), result.end());
		return result;
	}

	std::vector<int32_t> SkillBook::collect_hexaskills() const
	{
		// 2026-12-04：6转HEXA技能=7位。H1尾号1500（1141500英雄/1241500圣骑…），
		// H2= TMS282 hexa-connect-skills.tsv:55-69 的不规则尾号
		// （1502/1503/1504/1505/1507，例：英雄1141502/圣骑1241504/黑骑1341502）。
		// 旧条件 id%10000==1500 漏收全部 H2 → 6转页签只显示 H1。
		// 用精确尾号集合而非 1500-1507 范围，避免误收 1141501 等非 TSV 权威技能。
		// 与5转V技能(4xxxxxxx)不同段；仍只收已学(level>0)，零回归。
		static const int32_t HEXA_TAILS[] = {1500, 1502, 1503, 1504, 1505, 1507};
		std::vector<int32_t> result;
		for (const auto& iter : skillentries)
		{
			const int32_t id = iter.first;
			if (id < 1000000 || id >= 10000000 || iter.second.level <= 0)
				continue;
			const int32_t tail = id % 10000;
			for (int32_t t : HEXA_TAILS)
			{
				if (tail == t) { result.push_back(id); break; }
			}
		}
		std::sort(result.begin(), result.end());
		return result;
	}

	std::unordered_map<int32_t, int32_t> SkillBook::collect_required(int32_t id) const
	{
		auto iter = skillentries.find(id);

		if (iter == skillentries.end())
			return {};

		return SkillData::get(iter->first).get_reqskills();
	}
}
