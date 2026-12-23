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
#include "CharStats.h"

#include "StatCaps.h"
#include <algorithm>

namespace ms
{
	CharStats::CharStats(const StatsEntry& s) : name(s.name), petids(s.petids), exp(s.exp), mapid(s.mapid), portal(s.portal), rank(s.rank), jobrank(s.jobrank), basestats(s.stats), sp_slots(s.sp_slots), female(s.female)
	{
		job = basestats[MapleStat::Id::JOB];

		init_totalstats();
	}

	int32_t CharStats::get_sp_slot(int32_t slot) const
	{
		auto it = sp_slots.find(slot);
		return it == sp_slots.end() ? 0 : it->second;
	}

	void CharStats::set_sp_slots(const std::map<int32_t, int32_t>& slots)
	{
		sp_slots = slots;
	}

	const std::map<int32_t, int32_t>& CharStats::get_sp_slots() const
	{
		return sp_slots;
	}

	CharStats::CharStats() {}

	void CharStats::init_totalstats()
	{
		totalstats.clear();
		buffdeltas.clear();
		percentages.clear();

		totalstats[EquipStat::Id::HP] = get_stat(MapleStat::Id::MAXHP);
		totalstats[EquipStat::Id::MP] = get_stat(MapleStat::Id::MAXMP);
		totalstats[EquipStat::Id::STR] = get_stat(MapleStat::Id::STR);
		totalstats[EquipStat::Id::DEX] = get_stat(MapleStat::Id::DEX);
		totalstats[EquipStat::Id::INT] = get_stat(MapleStat::Id::INT);
		totalstats[EquipStat::Id::LUK] = get_stat(MapleStat::Id::LUK);
		totalstats[EquipStat::Id::SPEED] = 100;
		totalstats[EquipStat::Id::JUMP] = 100;

		maxdamage = 0;
		mindamage = 0;
		honor = 0;
		attackspeed = 0;
		projectilerange = 400;
		mastery = 0.0f;
		critical = 0.05f;
		mincrit = 0.5f;
		maxcrit = 0.75f;
		damagepercent = 0.0f;
		bossdmg = 0.0f;
		ignoredef = 0.0f;
		stance = 0.0f;
		resiststatus = 0.0f;
		reducedamage = 0.0f;
	}

	void CharStats::close_totalstats()
	{
		totalstats[EquipStat::Id::ACC] += calculateaccuracy();

		for (auto iter : percentages)
		{
			EquipStat::Id stat = iter.first;
			int32_t total = totalstats[stat];
			total += static_cast<int32_t>(total * iter.second);
			set_total(stat, total);
		}

		int32_t primary = get_primary_stat();
		int32_t secondary = get_secondary_stat();
		int32_t attack = get_total(EquipStat::Id::WATK);
		float multiplier = damagepercent + static_cast<float>(attack) / 100;
		maxdamage = static_cast<int32_t>((primary + secondary) * multiplier);
		mindamage = static_cast<int32_t>(((primary * 0.9f * mastery) + secondary) * multiplier);
	}

	int32_t CharStats::calculateaccuracy() const
	{
		int32_t totaldex = get_total(EquipStat::Id::DEX);
		int32_t totalluk = get_total(EquipStat::Id::LUK);

		return static_cast<int32_t>(totaldex * 0.8f + totalluk * 0.5f);
	}

	int32_t CharStats::get_primary_stat() const
	{
		EquipStat::Id primary = job.get_primary(weapontype);

		return static_cast<int32_t>(get_multiplier() * get_total(primary));
	}

	int32_t CharStats::get_secondary_stat() const
	{
		EquipStat::Id secondary = job.get_secondary(weapontype);

		return get_total(secondary);
	}

	float CharStats::get_multiplier() const
	{
		switch (weapontype)
		{
		case Weapon::Type::SWORD_1H:
			return 4.0f;
		case Weapon::Type::AXE_1H:
		case Weapon::Type::MACE_1H:
		case Weapon::Type::WAND:
		case Weapon::Type::STAFF:
			return 4.4f;
		case Weapon::Type::DAGGER:
		case Weapon::Type::CROSSBOW:
		case Weapon::Type::CLAW:
		case Weapon::Type::GUN:
			return 3.6f;
		case Weapon::Type::SWORD_2H:
			return 4.6f;
		case Weapon::Type::AXE_2H:
		case Weapon::Type::MACE_2H:
		case Weapon::Type::KNUCKLE:
			return 4.8f;
		case Weapon::Type::SPEAR:
		case Weapon::Type::POLEARM:
			return 5.0f;
		case Weapon::Type::BOW:
			return 3.4f;
		default:
			return 0.0f;
		}
	}

	void CharStats::set_stat(MapleStat::Id stat, int32_t value)
	{
		basestats[stat] = value;
	}

	void CharStats::set_total(EquipStat::Id stat, int32_t value)
	{
		auto iter = EQSTAT_CAPS.find(stat);

		if (iter != EQSTAT_CAPS.end())
		{
			int32_t cap_value = iter->second;

			if (value > cap_value)
				value = cap_value;
		}

		totalstats[stat] = value;
	}

	void CharStats::add_buff(EquipStat::Id stat, int32_t value)
	{
		int32_t current = get_total(stat);
		set_total(stat, current + value);
		buffdeltas[stat] += value;
	}

	void CharStats::add_value(EquipStat::Id stat, int32_t value)
	{
		int32_t current = get_total(stat);
		set_total(stat, current + value);
	}

	void CharStats::add_percent(EquipStat::Id stat, float percent)
	{
		percentages[stat] += percent;
	}

	void CharStats::set_weapontype(Weapon::Type w)
	{
		weapontype = w;
	}

	void CharStats::set_exp(int64_t e)
	{
		exp = e;
	}

	void CharStats::set_portal(uint8_t p)
	{
		portal = p;
	}

	void CharStats::set_mastery(float m)
	{
		mastery = 0.5f + m;
	}

	void CharStats::set_damagepercent(float d)
	{
		damagepercent = d;
	}

	// ⑤ 套装加成增量注入（2026-11-12）。set_damagepercent 是覆盖式，
	// 若多个套装/档位同时生效必须走 add_*；close_totalstats() 会连同
	// 这些字段一起收口到 maxdamage/mindamage（CharStats.cpp:77-82）。
	void CharStats::add_damagepercent(float delta)
	{
		damagepercent += delta;
	}

	void CharStats::add_bossdmg(float delta)
	{
		bossdmg += delta;
	}

	void CharStats::add_ignoredef(float delta)
	{
		ignoredef += delta;
	}

	void CharStats::set_reducedamage(float r)
	{
		reducedamage = r;
	}

	void CharStats::change_job(uint16_t id)
	{
		basestats[MapleStat::Id::JOB] = id;
		job.change_job(id);
	}

	int32_t CharStats::calculate_damage(int32_t mobatk) const
	{
		// 玩家受伤公式：BeiDou.exe 中未定位到独立的原生函数（notes/r001 §5 局限），
		// 故保留 Fyms085 的近似式，但补齐 reducedamage 限幅与非负保护，
		// 并把这一项显式登记为「部分还原」而不是 TODO 占位。
		//   reduceatk = mobatk/2 + mobatk/WDEF
		//   final     = reduceatk * (1 - clamp(reducedamage, 0, 1))
		int32_t weapon_def = get_total(EquipStat::Id::WDEF);

		if (weapon_def <= 0 || mobatk <= 0)
			return mobatk > 0 ? mobatk : 0;

		int32_t reduceatk = mobatk / 2 + mobatk / weapon_def;
		float reduction = reducedamage < 0.0f ? 0.0f : (reducedamage > 1.0f ? 1.0f : reducedamage);
		int32_t result = reduceatk - static_cast<int32_t>(reduceatk * reduction);

		return result > 0 ? result : 0;
	}

	bool CharStats::is_damage_buffed() const
	{
		return get_buffdelta(EquipStat::Id::WATK) > 0 || get_buffdelta(EquipStat::Id::MAGIC) > 0;
	}

	int32_t CharStats::get_stat(MapleStat::Id stat) const
	{
		return basestats[stat];
	}

	int32_t CharStats::get_total(EquipStat::Id stat) const
	{
		return totalstats[stat];
	}

	int32_t CharStats::get_buffdelta(EquipStat::Id stat) const
	{
		return buffdeltas[stat];
	}

	Rectangle<int16_t> CharStats::get_range() const
	{
		return Rectangle<int16_t>(-projectilerange, -5, -50, 50);
	}

	void CharStats::set_mapid(int32_t id)
	{
		mapid = id;
	}

	int32_t CharStats::get_mapid() const
	{
		return mapid;
	}

	uint8_t CharStats::get_portal() const
	{
		return portal;
	}

	int64_t CharStats::get_exp() const
	{
		return exp;
	}

	const std::string& CharStats::get_name() const
	{
		return name;
	}

	std::string CharStats::get_jobname() const
	{
		// Job::get_name() 产出的临时串在此按值延续生命周期，禁止改成引用返回。
		return job.get_name();
	}

	Weapon::Type CharStats::get_weapontype() const
	{
		return weapontype;
	}

	float CharStats::get_mastery() const
	{
		return mastery;
	}

	int32_t CharStats::total_magic_attack() const
	{
		// s9 localmagic = INT + 装备/buff MAD（Character.java:7518/7503）；MinMS 同构。
		// 当前端 totalstats[MAGIC] 只含装备/buff MAD（不含 INT），故这里补 INT。
		return get_total(EquipStat::Id::MAGIC) + get_total(EquipStat::Id::INT);
	}

	int32_t CharStats::get_magic_maxdamage(int32_t spell_attack) const
	{
		// MinMS CharStats.cpp:804-813 / s9 calcDmgMax:834 pre-BB 公式。
		const double magic = static_cast<double>(total_magic_attack());
		const double intellect = static_cast<double>(get_total(EquipStat::Id::INT));
		const double spell_base = ((magic * magic) / 1000.0 + magic) / 30.0 + intellect / 200.0;
		const double damage = spell_base * static_cast<double>(spell_attack > 0 ? spell_attack : 0);
		return static_cast<int32_t>(std::max(1.0, damage));
	}

	int32_t CharStats::get_magic_mindamage(int32_t spell_attack, float mastery_factor) const
	{
		// MinMS CharStats.cpp:815-824：mastery_factor 钳 [0.1,1.0]，
		// 二次项系数乘 mastery*0.9，得 min-max 之间的分布。
		const double magic = static_cast<double>(total_magic_attack());
		const double intellect = static_cast<double>(get_total(EquipStat::Id::INT));
		const double m = std::max(0.1, std::min(static_cast<double>(mastery_factor), 1.0));
		const double spell_base = ((magic * magic) / 1000.0 + magic * m * 0.9) / 30.0 + intellect / 200.0;
		const double damage = spell_base * static_cast<double>(spell_attack > 0 ? spell_attack : 0);
		return static_cast<int32_t>(std::max(1.0, damage));
	}

	float CharStats::get_critical() const
	{
		return critical;
	}

	float CharStats::get_mincrit() const
	{
		return mincrit;
	}

	float CharStats::get_maxcrit() const
	{
		return maxcrit;
	}

	float CharStats::get_reducedamage() const
	{
		return reducedamage;
	}

	float CharStats::get_bossdmg() const
	{
		return bossdmg;
	}

	float CharStats::get_ignoredef() const
	{
		return ignoredef;
	}

	void CharStats::set_stance(float s)
	{
		stance = s;
	}

	float CharStats::get_stance() const
	{
		return stance;
	}

	float CharStats::get_resistance() const
	{
		return resiststatus;
	}

	int32_t CharStats::get_maxdamage() const
	{
		return maxdamage;
	}

	int32_t CharStats::get_mindamage() const
	{
		return mindamage;
	}

	uint16_t CharStats::get_honor() const
	{
		return honor;
	}

	void CharStats::set_attackspeed(int8_t as)
	{
		attackspeed = as;
	}

	int8_t CharStats::get_attackspeed() const
	{
		return attackspeed;
	}

	const Job& CharStats::get_job() const
	{
		return job;
	}

	bool CharStats::get_female() const
	{
		return female;
	}
}
