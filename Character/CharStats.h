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

#include "Job.h"

#include "../Net/Login.h"
#include "../Template/Rectangle.h"

#include <map>

namespace ms
{
	class CharStats
	{
	public:
		CharStats(const StatsEntry& entry);
		CharStats();

		void init_totalstats();
		void set_stat(MapleStat::Id stat, int32_t value);
		void set_total(EquipStat::Id stat, int32_t value);
		void add_buff(EquipStat::Id stat, int32_t value);
		void add_value(EquipStat::Id stat, int32_t value);
		void add_percent(EquipStat::Id stat, float percent);
		void close_totalstats();

		void set_weapontype(Weapon::Type weapontype);
		void set_exp(int64_t exp);
		void set_portal(uint8_t portal);
		void set_mastery(float mastery);
		void set_damagepercent(float damagepercent);
		// ⑤ 套装/强化加成：增量语义（set_damagepercent 是覆盖式，多来源累加会互相吃掉）。
		void add_damagepercent(float delta);
		void add_bossdmg(float delta);
		void add_ignoredef(float delta);
		void set_reducedamage(float reducedamage);

		void change_job(uint16_t id);

		int32_t calculate_damage(int32_t mobatk) const;

		bool is_damage_buffed() const;
		int32_t get_stat(MapleStat::Id stat) const;
		// Evan/龙神 多 SP 槽：按 0 基技能书槽位取剩余点；非 Evan 恒 0。
		int32_t get_sp_slot(int32_t slot) const;
		void set_sp_slots(const std::map<int32_t, int32_t>& slots);
		const std::map<int32_t, int32_t>& get_sp_slots() const;
		int32_t get_total(EquipStat::Id stat) const;
		int32_t get_buffdelta(EquipStat::Id stat) const;
		Rectangle<int16_t> get_range() const;

		void set_mapid(int32_t id);
		int32_t get_mapid() const;
		uint8_t get_portal() const;
		int64_t get_exp() const;
		const std::string& get_name() const;
		// 必须按值：Job::get_name() 返回 Locale::text(...) 的临时 std::string。
		// 用 const std::string& 转发会让调用方拿到悬空引用（进图即 AV）。
		std::string get_jobname() const;
		Weapon::Type get_weapontype() const;
		float get_mastery() const;
		float get_critical() const;
		float get_mincrit() const;
		float get_maxcrit() const;
		float get_reducedamage() const;
		float get_bossdmg() const;
		float get_ignoredef() const;
		void set_stance(float stance);
		float get_stance() const;
		float get_resistance() const;
		int32_t get_maxdamage() const;
		int32_t get_mindamage() const;
		// pre-BB 魔法伤害（MinMS CharStats.cpp:797-824）：MAD=装备MAD+INT，二次项。
		int32_t total_magic_attack() const;
		int32_t get_magic_maxdamage(int32_t spell_attack) const;
		int32_t get_magic_mindamage(int32_t spell_attack, float mastery) const;
		uint16_t get_honor() const;
		void set_attackspeed(int8_t speed);
		int8_t get_attackspeed() const;
		const Job& get_job() const;
		bool get_female() const;

	private:
		int32_t calculateaccuracy() const;
		int32_t get_primary_stat() const;
		int32_t get_secondary_stat() const;
		float get_multiplier() const;

		std::string name;
		std::vector<int64_t> petids;
		Job job;
		int64_t exp;
		int32_t mapid;
		uint8_t portal;
		std::pair<int32_t, int8_t> rank;
		std::pair<int32_t, int8_t> jobrank;
		EnumMap<MapleStat::Id, int32_t> basestats;
		std::map<int32_t, int32_t> sp_slots; // Evan 逐职业 SP 表（0 基槽位）
		EnumMap<EquipStat::Id, int32_t> totalstats;
		EnumMap<EquipStat::Id, int32_t> buffdeltas;
		EnumMap<EquipStat::Id, float> percentages;
		int32_t maxdamage;
		int32_t mindamage;
		uint16_t honor;
		int8_t attackspeed;
		int16_t projectilerange;
		Weapon::Type weapontype;
		float mastery;
		float critical;
		float mincrit;
		float maxcrit;
		float damagepercent;
		float bossdmg;
		float ignoredef;
		float stance;
		float resiststatus;
		float reducedamage;
		bool female;
	};
}
