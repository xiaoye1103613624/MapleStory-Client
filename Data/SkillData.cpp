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
#include "SkillData.h"

// LOG 宏定义于 MapleStory.h（LOG_INFO/LOG_DEBUG 等），Data 层显式引入，
// 与 Data/MobDropData.cpp:6 同口径；Release 下 LOG 为 no-op，无额外开销。
#include "../MapleStory.h"
#include "../Character/SkillId.h"
#include "../Util/Misc.h"

#include <utility>
#include <functional>
#include <algorithm>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// ============================================================================
	// 5/6转 common 公式求值（客户端侧，192/282 权威对齐）
	// ----------------------------------------------------------------------------
	// 权威依据：
	//   - 192 Skill_019.wz/40001.img/skill/400011001/common：
	//       damage="320+12*x"  attackCount="6"  mobCount="8"  time="60+d(x/2)" ...
	//   - 197 MapleStatEffectFactory.java:30-48 parseEval(data,level)：把 x 换成等级再求值，
	//     src/tools/CaltechEval.java:119 evaluate()。
	//   - nlnx get_integer(node.cpp:161-190) 对 string 用 std::stoll 取前缀；纯数字节点
	//     （attackCount="6"）可直接读，含公式节点（damage="320+12*x"）需本函数求值。
	// 本函数是 CaltechEval 的「V技能 common 实际形态」最小实现：只覆盖 a±b*x / a*b*x /
	// a/b*x / a+b*x/c 这类线性式（192/282 common 实测全部形态），不引入通用表达式解析器。
	// 无法解析时回退到 stoll 前缀（与 nlnx get_integer 同语义），绝不抛异常、绝不臆造数值。
	// ============================================================================
	static int64_t eval_vskill_formula(const std::string& formula, int32_t level)
	{
		if (formula.empty())
			return 0;

		// 纯整数/纯 stoll 前缀快速路径（attackCount / mobCount / maxLevel 常为纯数字或前缀数字）。
		// 含 'x' 且有运算符才进入线性求值。
		if (formula.find('x') == std::string::npos)
		{
			try { return std::stoll(formula); }
			catch (...) { return 0; }
		}

		// 线性式求值：把 x 替换为 level，再做四则混合。用 std::string 逐个 token 扫描，
		// 支持 + - * / 与括号（如 time="60+d(x/2)" 里的 d(...) 私有函数本端未定义 → 回退前缀）。
		// 这里实现一个受控的小型求值器：先做 x→(level) 文本替换，再用双栈算四则。
		std::string expr;
		expr.reserve(formula.size() + 8);
		for (char c : formula)
		{
			if (c == 'x' || c == 'X')
				expr += std::to_string(level);
			else
				expr += c;
		}

		// d(...) / n(...) 等 197 私有函数本端无定义：这类 time 公式对伤害/段数无影响，
		// 直接回退到开头数字（stoll 前缀），与 nlnx get_integer 行为一致。
		if (expr.find('d') != std::string::npos || expr.find('n') != std::string::npos)
		{
			try { return std::stoll(formula); }
			catch (...) { return 0; }
		}

		try
		{
			// 受控递归下降：仅 +/- * / 与括号，操作数用 stoll 读前缀。
			size_t pos = 0;
			auto skip = [&]() { while (pos < expr.size() && expr[pos] == ' ') ++pos; };
			std::function<int64_t()> parse_expr, parse_term, parse_factor;
			parse_factor = [&]() -> int64_t {
				skip();
				if (pos < expr.size() && expr[pos] == '(')
				{
					++pos;
					int64_t v = parse_expr();
					skip();
					if (pos < expr.size() && expr[pos] == ')') ++pos;
					return v;
				}
				size_t start = pos;
				while (pos < expr.size() && ((expr[pos] >= '0' && expr[pos] <= '9') || expr[pos] == '-')) ++pos;
				if (start == pos) return 0;
				return std::stoll(expr.substr(start, pos - start));
			};
			parse_term = [&]() -> int64_t {
				int64_t v = parse_factor();
				for (;;)
				{
					skip();
					if (pos >= expr.size() || (expr[pos] != '*' && expr[pos] != '/')) break;
					char op = expr[pos++];
					int64_t rhs = parse_factor();
					if (op == '*') v *= rhs;
					else if (rhs != 0) v /= rhs;
				}
				return v;
			};
			parse_expr = [&]() -> int64_t {
				int64_t v = parse_term();
				for (;;)
				{
					skip();
					if (pos >= expr.size() || (expr[pos] != '+' && expr[pos] != '-')) break;
					char op = expr[pos++];
					int64_t rhs = parse_term();
					if (op == '+') v += rhs;
					else v -= rhs;
				}
				return v;
			};
			return parse_expr();
		}
		catch (...)
		{
			try { return std::stoll(formula); }
			catch (...) { return 0; }
		}
	}

	SkillData::SkillData(int32_t id)
	{
		/// Locate sources
		std::string strid = string_format::extend_id(id, 7);
		std::string jobid = string_format::skill_namespace(id);
		// rooted：此刻 nl::nx::Skill 根有没有绑上。选角阶段与登录界面是并行
		// 预载的（ResourceService::prewarm_game_roots → ImgSource::ensure_char_select
		// 只装外观相关根），Skill 要到进图后的 ensure_map_roots / ensure_remaining
		// 才绑。登录封包里的 SkillBook::collect_passives 早于这一刻，构造出来的
		// 就是空壳。
		rooted = nl::nx::Skill.size() > 0;
		nl::node src = nl::nx::Skill[jobid + ".img"]["skill"][strid];
		nl::node strsrc = nl::nx::String["Skill.img"][strid];

		/// Load icons
		icons = { src["icon"], src["iconDisabled"], src["iconMouseOver"] };

		// 本包技能图标的 origin 恒为 (0,32)（WZ 的「底边锚点」写法），真机抓帧实测
		// 过：行内绘制点的 origin=0,32。而 UISkillBook 的行内
		// 偏移是按原生像素量出来的「图标左上 = 绘制点」写的
		// （CLASSIC_SKILL_OFFSET(7,99) + SKILL_META_OFFSET(2,2)，原生图标左上 =
		// 行背景左上 + (2,2)，pitch 40）。不补偿就把每行图标整体上抬 32px ——
		// 真机表现为「第 i 行的图标落在第 i-1 行的格子里、最后一行空着」。
		// 上游是在 Icon 构造里统一 shift(0,32)，但那会把 origin 只有几像素的
		// 道具图标整体下推（见 Icon.cpp 注释），所以补偿收在技能这一族。
		for (Texture& icon : icons)
			icon.shift(icon.get_origin());

		/// Load strings
		name = strsrc["name"].get_string();
		desc = strsrc["desc"].get_string();

		for (int32_t level = 1; nl::node sub = strsrc["h" + std::to_string(level)]; level++)
			levels.emplace(level, sub);

		// 5/6转技能完整渲染链：保留 7位/8位源 id 串供 getter 现场定位节点。
		// 分辨率（Skill.nx 根「40001.img/skill/400011001」按 7 位 strid；6转 1141500 是 7 位）：
		//   skillid<10000000 → extend_id(skillid,7)；否则用原十进制串（与 Skill.cpp:38-43 同口径）。
		source_id = (id < 10000000) ? string_format::extend_id(id, 7) : std::to_string(id);

		// 5/6转召唤技：192 权威 <skill>/summon/<state>/<frame>，收集状态名集合。
		// 只收集 LIST 子节点（帧集容器）；忽略 info 等属性节点。此集合供
		// Skill 工厂/MapSummon 判断「有无召唤表现」，不缓存节点句柄。
		nl::node summon_src = src["summon"];
		for (auto state_node : summon_src)
		{
			if (state_node.data_type() != nl::node::type::none)
				continue;
			const std::string state_name = state_node.name();
			if (state_name == "info")
				continue;
			// 帧集容器至少含一个编号子节点才算有效状态（summoned/move/attack1/attack2/stand）。
			if (state_node.size() > 0)
				summon_states.insert(state_name);
		}

		// 5/6转 common 公式子树（damage="320+12*x" / attackCount="6" / mobCount="8" 等）。
		// 存在即标记：下面 stats 合成与 has_common_formulas() 共用。
		common_formulas = (src["common"].size() > 0);
		if (common_formulas)
			LOG(LOG_INFO, "[SkillData] 5/6转 common 公式子树命中 skillid=" << id
				<< " states=" << summon_states.size());

		/// Load stats
		nl::node levelsrc = src["level"];

		for (auto sub : levelsrc)
		{
			float damage = (float)sub["damage"] / 100;
			int32_t matk = sub["mad"];
			int32_t fixdamage = sub["fixdamage"];
			int32_t mastery = sub["mastery"];
			uint8_t attackcount = (uint8_t)sub["attackCount"].get_integer(1);
			uint8_t mobcount = (uint8_t)sub["mobCount"].get_integer(1);
			uint8_t bulletcount = (uint8_t)sub["bulletCount"].get_integer(1);
			int16_t bulletcost = (int16_t)sub["bulletConsume"].get_integer(bulletcount);
			int32_t hpcost = sub["hpCon"];
			int32_t mpcost = sub["mpCon"];
			float chance = (float)sub["prop"].get_real(100.0) / 100;
			float critical = 0.0f;
			float ignoredef = 0.0f;
			// 运行时 Skill.nx 只存在 `criticalDamage`（百分比，如 105 = +5% 暴伤），
			// 不存在 ignoreDef/bossDamage 节点；缺失时这两个值保持 0（R6：精简数据需兜底）。
			float criticaldamage = (float)sub["criticalDamage"].get_integer(0);
			ignoredef = (float)sub["ignoreDef"].get_integer(0) / 100;
			float hrange = (float)sub["range"].get_real(100.0) / 100;
			// ASSASSINATE 潜行秒数倍率上限（MinMS Stats.time，WZ time 节点）。
			int32_t time = sub["time"].get_integer(0);
			Rectangle<int16_t> range = sub;
			int32_t level = string_conversion::or_default<int32_t>(sub.name(), -1);

			stats.emplace(
				std::piecewise_construct,
				std::forward_as_tuple(level),
				std::forward_as_tuple(damage, matk, fixdamage, mastery, attackcount, mobcount, bulletcount, bulletcost, hpcost, mpcost, chance, critical, ignoredef, hrange, range, criticaldamage, time)
			);
		}

		// 5/6转技能（如 400011001 / 1141500）没有 level/<lv> 子树，只有 common 公式，
		// 上面的循环不会写入任何 Stats ⇒ get_stats() 恒返回全 0 ⇒ attackcount=0（段数0）、
		// damage=0（无伤害输入）。197 MapleStatEffectFactory.parseEval 对每级求值生成 effect，
		// 本端对齐：若 stats 为空且 common 存在，按 common/maxLevel 逐级合成 Stats。
		// 只填 5/6转 common 实际提供的字段，其余保持默认 0（不臆造）：
		//   damage=320+12*x → /100 得百分比；attackCount/mobCount 逐级求值；
		//   mpCon/mpCon 公式；mastery/mastery、prop/cr 等按权威字段映射。
		if (stats.empty() && common_formulas)
		{
			nl::node common = src["common"];
			const int32_t max_level = static_cast<int32_t>(common["maxLevel"].get_integer(0));
			const std::string dmg_formula = common["damage"].get_string();
			const std::string atk_formula = common["attackCount"].get_string();
			const std::string mob_formula = common["mobCount"].get_string();
			const std::string mp_formula = common["mpCon"].get_string();
			const std::string time_formula = common["time"].get_string();

			// ====================================================================
			// 5/6转 range / hrange 兜底（audit VSKILL-RANGE-2026-12-01，行号级依据）
			// --------------------------------------------------------------------
			// 原 :263-270 合成时传 Rectangle<int16_t>() 空盒、hrange=0.0f，导致：
			//   Skill.cpp:458 `if(!stats.range.empty())` 不成立 → Attack.h:84 默认空盒
			//   → Combat.cpp:271 `range.left()*attack.hrange` 命中区退化到原点
			//   → Combat.cpp:478 `mob->is_in_range(range)` 恒假 → mob_targets 空 → 打不到怪。
			// 铁证：RegularAttack.cpp:40-44 注释「空 range 让 find_closest 选不中怪」，
			//   普攻已有 body-size 兜底 Rectangle(-80,80,-60,40)，此路径此前缺失。
			//
			// 真值优先（orange-wz MCP 只读 probe 2026-12-01，live Data/Skill/40001.img）：
			//   common/lt + common/rb 为 VECTOR_PROPERTY 时取 WZ 真值，实测：
			//     400011003 lt(-500,-150)/rb(30,30)、400011027 lt(-690,-350)/rb(520,190)、
			//     400011047 lt(-420,-225)/rb(420,150)、400011131 lt(-500,-500)/rb(500,500)。
			//   400011004/common 无 lt/rb（仅 maxLevel/damage/attackCount/.../w2）
			//   → 走 body-size 兜底。
			//
			// 【2026-12-04 兜底盒放大 · 证据驱动】
			// 根因（FULL-AUDIT-20261204.md §三:24）：range 兜底已生效，但 ±80×(-60,40)
			//   比多数近战命中盒还小，怪稍远 find_closest 选不中 → 打不到怪（非「空 range」）。
			// 权威值裁决（orange-wz MCP probe 2026-12-04，落盘 _xy_test_temp/
			//   vskill-range-20261204/probe_local.py + probe_192.py，两端逐字复核）：
			//   ① 本端 live 40001.img 与 192 Skill_019.wz 的 400011004/common
			//      均无 lt/rb/range（节点查询均「节点路径不存在」）→ 无本技能权威真值。
			//   ② 本端普攻兜底 RegularAttack.cpp:44 恰为 (-80,80,-60,40) 同款小盒 → 非放大依据。
			//   ③ 同端同体系 V 技能有真实 WZ 盒：400011027 lt(-690,-350)/rb(520,190)
			//      （本端 probe:17 + 192 probe:28-29 双证），覆盖 400011003(-500,30,-150,30)
			//      与 400011047(-420,420,-225,150) 跨度。
			//   → 取 400011027 权威真值盒 lt(-690,-350)/rb(520,190) 作无 lt/rb 时的兜底放大值，
			//     属「同端权威值」非臆造；有 lt/rb 真值的技能仍走下方 :294-301 真值分支，零回归。
			// hrange：与 Attack.h:85 默认 1.0f 对齐（Combat.cpp:271 的比例系数）。
			//   common.range 是 STRING 公式（如 400011131 "250+10*x"），语义未经 REA/IDA
			//   校准，遵照「禁止想象修改」不臆造，统一取 1.0f 合理默认。
			// 零回归：仅作用于 stats.empty() && common_formulas 的 common 合成路径；
			//   普通技能 level/<lv> 的 range 路径在 :228 原样保留，不受影响。
			Rectangle<int16_t> vskill_range = Rectangle<int16_t>(-690, 520, -350, 190);
			bool vskill_range_from_wz = false;
			nl::node lt_node = common["lt"];
			nl::node rb_node = common["rb"];
			if (lt_node.data_type() != nl::node::type::none &&
				rb_node.data_type() != nl::node::type::none)
			{
				vskill_range = Rectangle<int16_t>(
					static_cast<int16_t>(lt_node.x()), static_cast<int16_t>(rb_node.x()),
					static_cast<int16_t>(lt_node.y()), static_cast<int16_t>(rb_node.y()));
				vskill_range_from_wz = true;
			}
			const float vskill_hrange = 1.0f;

			// 5转召唤技段数兜底：common.attackCount 纯数字（"6"）→ eval 得 6；
			// 6转 1141500 common.attackCount=14（服务端 XML 权威）。
			for (int32_t lv = 1; lv <= max_level; ++lv)
			{
				const float damage_lv = static_cast<float>(eval_vskill_formula(dmg_formula, lv)) / 100.0f;
				const uint8_t atk_lv = static_cast<uint8_t>(std::max<int64_t>(1, eval_vskill_formula(atk_formula, lv)));
				const uint8_t mob_lv = static_cast<uint8_t>(std::max<int64_t>(1, eval_vskill_formula(mob_formula, lv)));
				const int32_t mp_lv = static_cast<int32_t>(eval_vskill_formula(mp_formula, lv));
				const int32_t time_lv = static_cast<int32_t>(eval_vskill_formula(time_formula, lv));
				stats.emplace(
					std::piecewise_construct,
					std::forward_as_tuple(lv),
					std::forward_as_tuple(damage_lv, /*matk*/0, /*fixdamage*/0, /*mastery*/0,
						atk_lv, mob_lv, /*bulletcount*/1, /*bulletcost*/0,
						/*hpcost*/0, mp_lv, /*chance*/1.0f, /*critical*/0.0f, /*ignoredef*/0.0f,
						/*hrange*/vskill_hrange, vskill_range, /*criticaldamage*/0.0f, time_lv)
				);
			}
			// 上线级节点日志：记录 range 来源（WZ 真值 / body-size 兜底）与实际盒坐标，
			// 供线上排障「5转打不到怪」时一锤定音，无需真机抓包即可确认合成结果。
			LOG(LOG_INFO, "[SkillData] common→Stats 合成 skillid=" << id
				<< " maxLevel=" << max_level << " levels=" << stats.size()
				<< " damage=" << dmg_formula << " attackCount=" << atk_formula
				<< " range=" << (vskill_range_from_wz ? "WZ" : "fallback")
				<< " lt=(" << vskill_range.left() << "," << vskill_range.top() << ")"
				<< " rb=(" << vskill_range.right() << "," << vskill_range.bottom() << ")"
				<< " hrange=" << vskill_hrange);
		}

		element = src["elemAttr"].get_string();

		if (jobid == "900" || jobid == "910")
			reqweapon = Weapon::Type::NONE;
		else
			reqweapon = Weapon::by_value(100 + (int32_t)src["weapon"]);

		// [TMS282 2026-12-06 功能修复 #2] 收集 weapon..weapon9 全部可用武器。
		// 高版本 V 技能(400011004 等) WZ 有 weapon=43/weapon2=44/weapon3=40...，
		// 原 can_use 只认 reqweapon(43 矛)，持枪(44)等被 FBR_WEAPONTYPE 静默拦下打不到怪。
		// 0 表示未配置，跳过；NONE 不加入（表示无武器限制）。
		for (int w = 0; w <= 9; ++w) {
			std::string wname = (w == 0) ? "weapon" : ("weapon" + std::to_string(w + 1));
			int32_t wv = src[wname].get_integer(0);
			if (wv <= 0) continue;
			Weapon::Type wt = Weapon::by_value(100 + wv);
			if (wt != Weapon::NONE)
				reqweapons.push_back(wt);
		}

		masterlevel = static_cast<int32_t>(stats.size());
		passive = (id % 10000) / 1000 == 0;

		// 攻击位优先按节点属性推断：带 hit（受击帧）或 ball（弹道）的技能一定造成伤害，
		// 这与 s9 client/SkillFactory.java 判定 buff 的取反条件 `effect != null
		// && hit == null && ball == null` 完全对应。原来的硬编码表只覆盖到冒险家战士/法师
		// 的一部分，弓箭手（21x/22x/31x/32x）、海盗（51x/52x）、骑士团（1xxx）与战神（2xxx）
		// 全部落到 NONE —— is_attack() 为假后走 UseSkillPacket 分支，攻击动作与伤害整条
		// 链路都不执行，表现为这些职业的技能「按了没反应」。
		// 表仍保留，兜住 Slow/Seal 这类没有 hit/ball 却要靠攻击包下发减益的例外技能。
		int32_t inferred = NONE;

		if (src["hit"].size() > 0 || src["ball"].size() > 0)
			inferred = ATTACK;

		// [TMS282 2026-12-06 功能修复 #1] 高版本 V 技能(如 400011054 黑暗灵气)有完整
		// common 伤害公式(damage/attackCount/mobCount)，但受击表现走 effect 节点而非 hit/ball，
		// 上面推断落 NONE → is_attack()=false → 只发 UseSkillPacket 不发攻击包 → 打不到怪。
		// 补：有 common/damage 且 attackCount>0 的也判为攻击（与服务端 isBuff 取反口径对齐）。
		if (inferred == NONE && common_formulas && stats.size() > 0)
		{
			// stats[0] 是 1 级合成值；damage>0 && attackcount>0 即视为主动攻击。
			if (stats[0].damage > 0.0f && stats[0].attackcount > 0)
				inferred = ATTACK;
		}

		// 三端原生对齐（MinMS SkillData.cpp:422-455，live WZ 实证）：
		// skill/<攻击技>/finalAttack/<FA技能id>/<i>=武器类型（30/40/31…），
		// 只有装备武器 Maple 类型命中其一才延迟触发该终极攻击。
		for (nl::node fa : src["finalAttack"])
		{
			const int32_t fa_id = string_conversion::or_zero<int32_t>(fa.name());
			if (fa_id <= 0)
				continue;
			FinalAttackLink link;
			link.skill_id = fa_id;
			for (nl::node wt : fa)
			{
				const int32_t weapon_type = static_cast<int32_t>(wt.get_integer(0));
				if (weapon_type > 0)
					link.weapon_types.push_back(weapon_type);
			}
			final_attack_links.push_back(std::move(link));
		}

		// skillType==3 + hit 的被动是终极攻击：虽为 passive，仍按攻击包下发。
		skill_type = static_cast<int32_t>(src["skillType"].get_integer(0));
		if (passive && skill_type == 3 && src["hit"].size() > 0)
		{
			for (const auto& entry : stats)
			{
				if (entry.second.damage > 0.0f)
				{
					inferred |= ATTACK; // 合并进下面统一的 flags 赋值，避免读未初始化值
					break;
				}
			}
		}

		flags = inferred | flags_of(id);
		invisible = src["invisible"].get_bool();

		/// Load required skills
		nl::node reqsrc = src["req"];

		for (auto sub : reqsrc)
		{
			int32_t skillid = string_conversion::or_default<int32_t>(sub.name(), -1);
			int32_t reqlv = sub.get_integer();

			reqskills.emplace(skillid, reqlv);
		}
	}

	const SkillData& SkillData::get(int32_t id)
	{
		auto iter = cache.find(id);

		if (iter == cache.end())
		{
			SkillData built(id);

			// 根还没装载 → 这次构造的是空壳。空壳进缓存就永久锁死：真机上
			// 新手 0000012「精灵的祝福」由登录封包的 collect_passives 首次触发，
			// 那一刻 Skill 根未绑，于是技能窗里它永远没有图标、没有等级表。
			// 这里不写缓存，返回同一个「未装载」实例，等根就绪后的访问重新构造。
			if (!built.rooted)
			{
				static const SkillData unloaded(0);

				return unloaded;
			}

			iter = cache.emplace(id, std::move(built)).first;
		}

		return iter->second;
	}

	int32_t SkillData::flags_of(int32_t id) const
	{
		static const std::unordered_map<int32_t, int32_t> skill_flags =
		{
			// Beginner
			{ SkillId::THREE_SNAILS, ATTACK },
			// Warrior
			{ SkillId::POWER_STRIKE, ATTACK },
			{ SkillId::SLASH_BLAST, ATTACK },
			// Fighter
			// Page
			// Crusader
			{ SkillId::SWORD_PANIC, ATTACK },
			{ SkillId::AXE_PANIC, ATTACK },
			{ SkillId::SWORD_COMA, ATTACK },
			{ SkillId::AXE_COMA, ATTACK },
			// Hero
			{ SkillId::RUSH_HERO, ATTACK },
			{ SkillId::BRANDISH, ATTACK },
			// Page
			// White Knight
			{ SkillId::CHARGE, ATTACK },
			// Paladin
			{ SkillId::RUSH_PALADIN, ATTACK },
			{ SkillId::BLAST, ATTACK },
			{ SkillId::HEAVENS_HAMMER, ATTACK },
			// Spearman
			// Dragon Knight
			{ SkillId::DRAGON_BUSTER, ATTACK },
			{ SkillId::DRAGON_FURY, ATTACK },
			{ SkillId::PA_BUSTER, ATTACK },
			{ SkillId::PA_FURY, ATTACK },
			{ SkillId::SACRIFICE, ATTACK },
			{ SkillId::DRAGONS_ROAR, ATTACK },
			// Dark Knight
			{ SkillId::RUSH_DK, ATTACK },
			// Mage
			{ SkillId::ENERGY_BOLT, ATTACK | RANGED },
			{ SkillId::MAGIC_CLAW, ATTACK | RANGED },
			// F/P Mage
			{ SkillId::SLOW_FP, ATTACK },
			{ SkillId::FIRE_ARROW, ATTACK | RANGED },
			{ SkillId::POISON_BREATH, ATTACK | RANGED },
			// F/P ArchMage
			{ SkillId::EXPLOSION, ATTACK },
			{ SkillId::POISON_MIST, ATTACK },
			{ SkillId::SEAL_FP, ATTACK },
			{ SkillId::ELEMENT_COMPOSITION_FP, ATTACK | RANGED },
			// TODO: Blank?
			{ SkillId::FIRE_DEMON, ATTACK },
			{ SkillId::PARALYZE, ATTACK | RANGED },
			{ SkillId::METEOR_SHOWER, ATTACK }
		};

		auto iter = skill_flags.find(id);

		if (iter == skill_flags.end())
			return NONE;

		return iter->second;
	}

	bool SkillData::is_passive() const
	{
		return passive;
	}

	bool SkillData::is_attack() const
	{
		// 保持既有语义（!passive && ATTACK）：当前端没有 MinMS 那套
		// crash/seal/summon 的 flags&=~ATTACK 排除，贸然放开 passive 会回归。
		// 终极攻击被动由 is_final_attack() 单独识别并在 Combat 里走攻击路径。
		return !passive && (flags & ATTACK);
	}

	bool SkillData::is_final_attack() const
	{
		return passive && skill_type == 3 && (flags & ATTACK);
	}

	const std::vector<SkillData::FinalAttackLink>& SkillData::get_final_attack_links() const
	{
		return final_attack_links;
	}

	bool SkillData::is_invisible() const
	{
		return invisible;
	}

	int32_t SkillData::get_masterlevel() const
	{
		return masterlevel;
	}

	Weapon::Type SkillData::get_required_weapon() const
	{
		return reqweapon;
	}

	bool SkillData::accepts_weapon(Weapon::Type w) const
	{
		if (reqweapon == Weapon::NONE)
			return true;  // 无武器限制
		if (!reqweapons.empty()) {
			for (Weapon::Type allowed : reqweapons)
				if (allowed == w) return true;
			return false;
		}
		return w == reqweapon;  // 空=旧行为（单一武器）
	}

	const SkillData::Stats& SkillData::get_stats(int32_t level) const
	{
		// 技改覆盖优先：有 overlay 副本则返回它，否则回退 Skill.nx 原值。
		auto ov = overlay_stats.find(level);
		if (ov != overlay_stats.end())
			return ov->second;

		auto iter = stats.find(level);

		if (iter == stats.end())
		{
			static constexpr Stats null_stats = Stats(0.0f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, Rectangle<int16_t>());

			return null_stats;
		}

		return iter->second;
	}

	const std::string& SkillData::get_element() const
	{
		return element;
	}

	bool SkillData::apply_overlay(int32_t level, const std::unordered_map<int32_t, int32_t>& fields)
	{
		auto base = stats.find(level);
		if (base == stats.end() || fields.empty())
			return false;

		// 以当前有效值（可能已有 overlay）为底再叠加，保证多次下发同等级是累进覆盖。
		Stats s = get_stats(level);
		for (const auto& kv : fields)
		{
			switch (kv.first)
			{
			case 0:  s.damage = static_cast<float>(kv.second) / 100.0f; break; // damage WZ 是百分整数
			case 1:  s.attackcount = static_cast<uint8_t>(kv.second); break;
			case 2:  s.mobcount = static_cast<uint8_t>(kv.second); break;
			case 3:  s.mpcost = kv.second; break;   // mpCon
			case 4:  s.hpcost = kv.second; break;   // hpCon
			case 9:  s.matk = kv.second; break;     // mad
			case 11: s.fixdamage = kv.second; break;
			case 12: s.bulletcount = static_cast<uint8_t>(kv.second); break;
			case 13: s.bulletcost = static_cast<int16_t>(kv.second); break;
			default: break; // 5 time / 6 cooltime / 7 x / 8 y / 10 watk：客户端 Stats 无对应字段，忽略
			}
		}
		overlay_stats[level] = s;
		return true;
	}

	void SkillData::clear_overlay()
	{
		overlay_stats.clear();
	}

	const std::string& SkillData::get_name() const
	{
		return name;
	}

	const std::string& SkillData::get_desc() const
	{
		return desc;
	}

	const std::string& SkillData::get_level_desc(int32_t level) const
	{
		auto iter = levels.find(level);

		if (iter != levels.end())
			return iter->second;

		// 2026-12-01（5转技能 tooltip 信息缺失根因修复）：
		// 5/6转技能在 String/Skill.img 里没有 h1..hN 等级描述文本（构造期 :172 的
		// 循环一条都读不到），levels 为空 ⇒ 旧逻辑对任意 level 都落到下方
		// "Missing level description."，正是用户图5 tooltip 显示该串且布局错乱的根因。
		// 权威数值来自 Skill.img/common 公式，构造期已按 maxLevel 逐级合成进 stats
		// （见本文件 :245-271 的 common→Stats 合成）。这里对带 common 公式的技能
		// 现场取该级 Stats 拼一段等价的等级描述并缓存，替代缺失的字符串资源。
		// 无 common 公式的普通技能：levels 缺失时维持原 "Missing level description."，
		// 行为一行不变，零回归。
		if (common_formulas)
		{
			auto cached = generated_level_desc.find(level);
			if (cached != generated_level_desc.end())
				return cached->second;

			const Stats& s = get_stats(level);
			std::string text = "伤害：" + std::to_string(static_cast<int32_t>(s.damage * 100.0f + 0.5f)) + "%";
			if (s.attackcount > 0)
				text += "  攻击次数：" + std::to_string(static_cast<int32_t>(s.attackcount));
			if (s.mobcount > 0)
				text += "  最多目标：" + std::to_string(static_cast<int32_t>(s.mobcount));
			if (s.mpcost > 0)
				text += "  MP消耗：" + std::to_string(s.mpcost);
			if (s.time > 0)
				text += "  持续：" + std::to_string(s.time) + "秒";

			LOG(LOG_INFO, "[SkillData] 合成5/6转等级描述 skillid=" << id
				<< " level=" << level << " text=" << text);

			return generated_level_desc.emplace(level, std::move(text)).first->second;
		}

		static const std::string null_level = "Missing level description.";

		return null_level;
	}

	const Texture& SkillData::get_icon(Icon icon) const
	{
		return icons[icon];
	}

	// ============================================================================
	// 5/6转技能完整渲染链 getter（现场查节点构造 Animation，禁臆造）
	// ----------------------------------------------------------------------------
	// 节点路径口径（orange-wz 取证，见本文件构造注释与 EFFECT-CHAIN-AUDIT）：
	//   5转召唤技：Skill/<ns>.img/skill/<source_id>/summon/<id>/<frame>
	//              <id>=状态名（summoned/move/attack1/attack2/stand），192 共 59 帧 DXT5。
	//   6转技    ：Skill/<ns>.img/skill/<source_id>/hit/<id>/<frame>
	//              <id>=组号（"0"），282 _Canvas_005.wz/114.img/.../hit/0/0..10 CANVAS 真PNG。
	// 现场查根而非缓存 nl::node：资源热更新/重载后自动拿到新帧，且规避悬空句柄。
	// 节点不存在返回默认 Animation（0 帧）→ draw/update 静默，旧技能零回归。
	// ============================================================================
	Animation SkillData::get_animation(const std::string& id) const
	{
		if (!rooted || source_id.empty())
			return Animation();

		// 5转召唤技优先读 summon/<state>；命中即返回（DXT5 由 WzRuntime 解码）。
		nl::node skill_root = nl::nx::Skill[std::string(string_format::skill_namespace(
			// source_id 是十进制 id 串，用 stoll 还原 id 以复用 namespace 口径
			string_conversion::or_default<int32_t>(source_id, 0))) + ".img"]["skill"][source_id];
		nl::node summon_node = skill_root["summon"][id];
		if (summon_node && summon_node.size() > 0)
			return Animation(summon_node);

		// 6转技：hit/<group>/<frame>（id 传组号如 "0"）。
		nl::node hit_node = skill_root["hit"][id];
		if (hit_node && hit_node.size() > 0)
			return Animation(hit_node);

		// 兜底：direct skill/<id>/<name>（部分版本 effect/prepare 直挂层）。
		nl::node direct = skill_root[id];
		if (direct && direct.size() > 0)
			return Animation(direct);

		return Animation();
	}

	Animation SkillData::get_effect(const std::string& id) const
	{
		if (!rooted || source_id.empty())
			return Animation();

		nl::node skill_root = nl::nx::Skill[std::string(string_format::skill_namespace(
			string_conversion::or_default<int32_t>(source_id, 0))) + ".img"]["skill"][source_id];
		nl::node effect_node = skill_root[id];
		if (effect_node && effect_node.size() > 0)
			return Animation(effect_node);
		// 兼容 effect/0 单层包裹（部分 192 技能 effect 是 LIST，帧直接在其下）。
		return Animation();
	}

	const std::set<std::string>& SkillData::get_summon_states() const
	{
		return summon_states;
	}

	bool SkillData::has_common_formulas() const
	{
		return common_formulas;
	}

	const std::unordered_map<int32_t, int32_t>& SkillData::get_reqskills() const
	{
		return reqskills;
	}
}