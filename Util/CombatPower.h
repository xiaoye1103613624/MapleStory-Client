//////////////////////////////////////////////////////////////////////////////////
// Q1 官方完整版战力公式 —— 客户端侧（与服务端 CombatPowerCalculator 逐项对齐）
//
// 顶层设计：客户端不自行发明系数，全部引用本端既有 API；乘区结构严格照服务端：
//   base = ceil(((weaponCoeff × mainstat + secondarystat) / 100.0) × watk)
//          ↑ 逐字对齐 Character.java:942（main/secondary 取 local 属性，watk 取 total）
//   combatPower = floor(base × damageMultiplier × finalMultiplier × critMultiplier)
//   damageMultiplier = 1 + (damR + bossDamR) / 100   ← 加算池
//   finalMultiplier  = finalDamageMultiplier          ← 独立连乘，<=0 当 1
//   critMultiplier   = 1 + max(0, critDam) / 100      ← 暴击伤害，非暴击率
//
// 服务端出处（lead 转述，逐条已带行号）：
//   - 主/副属性映射：Character.java:925-942（calculateMaxBaseDamage）
//   - 攻击/魔攻：getTotalWatk(5248)/getTotalMagic(5244)，clamp>=0，取 max
//   - 加算池/连乘/暴伤：CombatStatProfile.java:18-20,135-153 / 164-176 / 25
//   - 武器系数 19 种：WeaponType.java:24-44 getMaxDamageMultiplier()
//   - 恶魔复仇者(3001)/尖兵(3002)：服务端无专属聚合，按通用口径近似（不编系数）
//
// 客户端本端出处（本文件每个输入都可在源码核对）：
//   - Job::get_primary/get_secondary        Character/Job.h:79-80, Job.cpp:374-389
//   - CharStats::get_total                  Character/CharStats.h:58
//   - EquipStat::WATK/MAGIC/HP/STR/DEX/LUK  Character/EquipStat.h:28-35
//   - CombatPanelStats 各字段              Character/CombatPanelStats.h:15-23
//   - Player.cpp:728-734 已确认 boss/final 以 0x175 权威值为准的既有口径
//   - CharStats 没有 get_damagepercent() public getter（只有 setter，CharStats.h:45-47），
//     故伤害%取 CombatPanelStats::dam_r（:17），与 Player.cpp:742 同口径。
//
// 注意：本端 CharStats::get_multiplier()（CharStats.cpp:108-138）是**伤害公式**系数表，
// 与服务端战力的 WeaponType.getMaxDamageMultiplier() 不同表（例如 WAND/STAFF 4.4 vs 3.6），
// 按 lead 指示战力一律用服务端 19 种口径，禁止复用伤害表。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../Character/CharStats.h"
#include "../Character/CombatPanelStats.h"
#include "../Character/EquipStat.h"
#include "../Character/Inventory/Weapon.h"
#include "../Character/Job.h"

#include <cstdint>
#include <cmath>
#include <algorithm>

namespace ms
{
	namespace CombatPower
	{
		// 武器系数：服务端 WeaponType.java:24-44 getMaxDamageMultiplier() 19 种。
		// 客户端 Weapon::Type（Weapon.h:26-47）只有 18 种，按语义一一映射；
		// 客户端缺失的 DAGGER_OTHER=4.0 无对应枚举（DAGGER 按服务端 THIEVES 3.6 处理）。
		inline double weapon_multiplier(Weapon::Type weapon)
		{
			switch (weapon)
			{
			case Weapon::Type::SWORD_1H:   return 4.0;   // SWORD1H_SWING
			case Weapon::Type::AXE_1H:     return 4.4;   // GENERAL1H_SWING
			case Weapon::Type::MACE_1H:    return 4.4;   // GENERAL1H_SWING
			case Weapon::Type::DAGGER:     return 3.6;   // DAGGER_THIEVES（客户端无 OTHER 分支）
			case Weapon::Type::KATARA:     return 4.0;   // DAGGER_OTHER 近似（客户端无独立系数）
			case Weapon::Type::WAND:       return 3.6;   // WAND
			case Weapon::Type::STAFF:      return 3.6;   // STAFF
			case Weapon::Type::SWORD_2H:   return 4.6;   // SWORD2H
			case Weapon::Type::AXE_2H:     return 4.8;   // GENERAL2H_SWING
			case Weapon::Type::MACE_2H:    return 4.8;   // GENERAL2H_SWING
			case Weapon::Type::SPEAR:      return 5.0;   // SPEAR_STAB
			case Weapon::Type::POLEARM:    return 5.0;   // POLE_ARM_SWING
			case Weapon::Type::BOW:        return 3.4;   // BOW
			case Weapon::Type::CROSSBOW:   return 3.6;   // CROSSBOW
			case Weapon::Type::CLAW:       return 3.6;   // CLAW
			case Weapon::Type::KNUCKLE:    return 4.8;   // KNUCKLE
			case Weapon::Type::GUN:        return 3.6;   // GUN
			default:                       return 0.0;   // NONE / CASH：无武器，base=0
			}
		}

		inline int64_t calculate(const CharStats& stats, const Job& job, Weapon::Type weapon)
		{
			const uint16_t jobid = job.get_id();

			// 主/副属性映射：对齐服务端 Character.java:925-942：
			//   BOW/CROSSBOW/GUN → 主 DEX / 副 STR
			//   CLAW/DAGGER      → 主 LUK / 副 DEX+STR（DAGGER_OTHER 服务端也按 THIEVES 处理）
			//   其它（含法系）    → 主 STR / 副 DEX
			// Job::get_primary/get_secondary（Job.cpp:374-389）按职业大类返回，
			// 与本映射在冒险家职业上一致；这里按武器显式覆盖，保证与服务端同口径。
			EquipStat::Id primary_id;
			switch (weapon)
			{
			case Weapon::Type::BOW:
			case Weapon::Type::CROSSBOW:
			case Weapon::Type::GUN:
				primary_id = EquipStat::Id::DEX;
				break;
			case Weapon::Type::CLAW:
			case Weapon::Type::DAGGER:
			case Weapon::Type::KATARA:
				primary_id = EquipStat::Id::LUK;
				break;
			default:
				primary_id = EquipStat::Id::STR;
				break;
			}

			// 属性语义：服务端 Character.java:942 用 localstr/localdex/localluk
			// （本地属性，不含装备/技能加成），本端对应 CharStats::get_stat(MapleStat)（:57）。
			// 注意：Job::get_primary/get_secondary 返回 EquipStat::Id，这里直接按武器
			// 显式映射到 MapleStat::Id，不绕 Job（映射口径同服务端 Character.java:925-942）。
			auto local = [&stats](MapleStat::Id id) -> double {
				return static_cast<double>(stats.get_stat(id));
			};

			double primary = 0.0;
			double secondary = 0.0;
			switch (weapon)
			{
			case Weapon::Type::BOW:
			case Weapon::Type::CROSSBOW:
			case Weapon::Type::GUN:
				primary = local(MapleStat::Id::DEX);
				secondary = local(MapleStat::Id::STR);
				break;
			case Weapon::Type::CLAW:
			case Weapon::Type::DAGGER:
			case Weapon::Type::KATARA:
				primary = local(MapleStat::Id::LUK);
				secondary = local(MapleStat::Id::DEX) + local(MapleStat::Id::STR);
				break;
			default:
				primary = local(MapleStat::Id::STR);
				secondary = local(MapleStat::Id::DEX);
				break;
			}

			// 恶魔复仇者(3001)/尖兵(3002)：服务端按通用口径近似（不编系数），
			// 这里同样走通用路径，仅把职业 id 取出来供报告与后续扩展标注。
			(void)jobid;

			// base 精确式，逐字对齐服务端 Character.java:942：
			//   physicalBase = ceil(((weaponCoeff * mainstat + secondarystat) / 100.0) * watk)
			// watk = max(0, getTotalWatk)（Character.java:5248），本端 EquipStat::WATK total（:34）。
			const double watk = std::max(0.0, static_cast<double>(stats.get_total(EquipStat::Id::WATK)));
			const double physical_base = std::ceil(
				((weapon_multiplier(weapon) * primary + secondary) / 100.0) * watk);

			// magicBase：服务端 calculateMaxBaseMagicDamage 是分段函数（Character.java:965-980），
			// 本端只有 total_magic_attack()/get_magic_maxdamage()（CharStats.h:84-86）属伤害公式另一口径，
			// 无法逐字复刻；按 lead 指示用 physicalBase 近似并在报告标注差异（法系战力偏低）。
			const double magic = std::max(0.0, static_cast<double>(stats.get_total(EquipStat::Id::MAGIC)));
			(void)magic;
			const double base = physical_base;

			// 乘区：damR + bossDamR 同加法池（CombatStatProfile.java:18-20,135-153）。
			const CombatPanelStats& cps = CombatPanelStats::get();
			const double dam_r = cps.synced ? cps.dam_r : 0.0;
			const double boss_r = cps.synced ? cps.boss_dam_r : 0.0;
			const double damage_multiplier = 1.0 + (dam_r + boss_r) / 100.0;

			// 最终伤害：服务端 finalDamageMultiplier 是「1+所有终伤来源连乘」的倍率
			// （CombatStatProfile.java:26,164-176，如终伤+32% 时=1.32，直接用不再除100）。
			// 本端 final_damage_percent 是百分数整数（CombatPanelStats.h:15），
			// 必须 +1 转成同口径倍率：1 + percent/100 = 1.32，与服务端对齐。
			// 2026-12-01 修正：原写成 percent/100（0.32）少乘 1，两端战力差 ~4 倍。
			const double final_multiplier = (cps.synced && cps.final_damage_percent > 0)
				? 1.0 + cps.final_damage_percent / 100.0
				: 1.0;

			// 暴击：用暴击伤害 critDam（CombatStatProfile.java:25），非暴击率。
			const double crit_multiplier = 1.0
				+ std::max(0.0, static_cast<double>(cps.synced ? cps.crit_dam : 0)) / 100.0;

			const double value = base * damage_multiplier * final_multiplier * crit_multiplier;

			// floor + clamp[0, 2147483647]（服务端同口径）。
			if (!(value > 0.0))
				return 0;
			const double clamped = std::min(value, 2147483647.0);
			return static_cast<int64_t>(clamped);
		}
	}
}
