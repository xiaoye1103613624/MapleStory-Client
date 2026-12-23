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

#include <string>

#include "EquipStat.h"

#include "Inventory/Weapon.h"

namespace ms
{
	class Job
	{
	public:
		enum Level : uint16_t
		{
			BEGINNER,
			FIRST,
			SECOND,
			THIRD,
			FOURTH,
			FIFTH,   // 2026-11-30 V 转（5转）——V技能页签
			SIXTH    // 2026-11-30 VI 转（6转）——HEXA技能页签
		};

		// 是否走「逐职业 SP 表」：对齐 s9 GameConstants.hasSPTable(Job)
		// （EVAN 2001 + EVAN1..EVAN10 = 2200/2210..2218）。
		static bool has_sp_table(uint16_t jobid)
		{
			return jobid == 2001 || jobid == 2200 || (jobid >= 2210 && jobid <= 2218);
		}

		static Level get_next_level(Level level)
		{
			switch (level)
			{
				case BEGINNER:
					return FIRST;
				case FIRST:
					return SECOND;
				case SECOND:
					return THIRD;
				case THIRD:
					return FOURTH;
				case FOURTH:
					return FIFTH;
				case FIFTH:
					return SIXTH;
				default:
					return SIXTH;
			}
		}

		Job(uint16_t id);
		Job();

		void change_job(uint16_t id);
		bool is_sub_job(uint16_t subid) const;
		bool can_use(int32_t skill_id) const;
		uint16_t get_id() const;
		uint16_t get_subjob(Level level) const;
		Level get_level() const;
		// name 存的是 get_name(uint16_t) 产出的 locale 键（如 "job.132"），
		// 必须经 Locale::text 解析成展示名（"黑骑士"）。按值返回临时串，
		// 转发方 CharStats::get_jobname() 也必须按值，否则引用会悬空。
		// 历史闪退：旧链路用 const std::string& 转发这个临时串，进图后
		// UIStatusBar::draw_classic 拿悬空引用构造 Text，memcpy 从被复用的
		// SSO 缓冲区读取（源指针被踩成 UTF-8 中文名片段）→ 0xC0000005。
		std::string get_name() const;
		EquipStat::Id get_primary(Weapon::Type weapontype) const;
		EquipStat::Id get_secondary(Weapon::Type weapontype) const;

	private:
		std::string get_name(uint16_t id) const;

		std::string name;
		uint16_t id;
		Level level;
	};
}