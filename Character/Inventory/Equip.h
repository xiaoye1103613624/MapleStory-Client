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

#include "EquipQuality.h"

namespace ms
{
	class Equip
	{
	public:
		enum Potential
		{
			POT_NONE,
			POT_HIDDEN,
			POT_RARE,
			POT_EPIC,
			POT_UNIQUE,
			POT_LEGENDARY,
			LENGTH
		};

		// 095 强化（Round 15）：火花 / 宝珠 / 星之力。
		// 新增参数带默认值 → 既有 add_equip 调用点无需改动，旧服务端不下发时全 0。
		Equip(int32_t item_id, int64_t expiration, const std::string& owner, int16_t flags, uint8_t slots, uint8_t level, const EnumMap<EquipStat::Id, uint16_t>& stats, uint8_t itemlevel, int16_t itemexp, int32_t vicious, int16_t p1, int16_t p2, int16_t p3, int16_t bp1, int16_t bp2,
			int16_t spark_id = 0, int16_t soul_id = 0, uint8_t star_force = 0, int16_t bp3 = 0, uint8_t pot_state = 0, uint8_t add_state = 0,
			int64_t limit_break = 0, int64_t add_limit_point = 0, int32_t add_limit_num = 0,
			// 2026-11-25 19维火花属性下发协议：服务端在装备包尾追加 1B marker(0xF9) + 19×short。
			// 依据：服务端 org.gms.client.inventory.NirvanaFlame.java:30-48 的字段顺序（严格不得重排）。
			// 全部带默认值 0，既有调用点/旧服务端不下发时保持零值，不影响包体前段字段。
			uint8_t flame_marker = 0,
			int16_t nstr = 0, int16_t ndex = 0, int16_t nint = 0, int16_t nluk = 0, int16_t nhp = 0,
			int16_t nmp = 0, int16_t nwatk = 0, int16_t nmatk = 0, int16_t nwdef = 0, int16_t nmdef = 0,
			int16_t nacc = 0, int16_t navoid = 0, int16_t nhands = 0, int16_t nspeed = 0, int16_t njump = 0,
			int16_t nbossdamage = 0, int16_t nignorepdr = 0, int16_t ntotaldamage = 0, int16_t nallstat = 0,
			// 融合外观（Fusion Anvil，契约 fusionanvil-contract.md:69-98）：服务端在 equip 包尾追加
			// int anvilItemId（0=无），表示「base 穿 skin 外观」的视觉模板 id。带默认值 0，
			// 旧服务端/旧存档不下发时保持原行为（与 spark/soul/star_force 同款追加策略）。
			int32_t anvil_item_id = 0);

		int32_t get_item_id() const;
		int64_t get_expiration() const;
		const std::string& get_owner() const;
		int16_t get_flags() const;
		uint8_t get_slots() const;
		uint8_t get_level() const;
		uint8_t get_itemlevel() const;
		// 道具经验（成长系统）：原生 tooltip「道具经验」行的数据源，值为百分比整数部分。
		int16_t get_itemexp() const;
		uint16_t get_stat(EquipStat::Id type) const;
		int32_t get_vicious() const;
		Potential get_potrank() const;
		EquipQuality::Id get_quality() const;
		// 095 潜能/魔方：3 条主潜能 + 3 条 bonus 潜能（值为 Potential.img / 197 option id，0 = 空）。
		// 2026-11-25 D2：bonus 扩到第 3 槽，对齐 197 六槽模型。
		int16_t get_potential(size_t index) const;
		int16_t get_bonus_potential(size_t index) const;

		// ⑦ 095 强化三件套（Round 15）。值语义与潜能一致 = 词条/条目 id，0 = 无。
		// 火花（AdditionalOption）：额外属性词条 id。
		int16_t get_spark() const;
		// 宝珠（Soul / 灵魂武器）：灵魂技能条目 id。
		int16_t get_soul() const;
		// 星之力（StarForce）：强化星数 0..25，非词条 id。
		uint8_t get_starforce() const;

		// 197 TMS280 武器级突破上限（方案 C，2026-11-25）：数值加数，非 flag。
		int64_t get_limit_break() const;        // 突破上限卷累计
		int64_t get_add_limit_point() const;    // 极限突破石一次性加成
		int32_t get_add_limit_num() const;      // 0=未用 / 1=已用
		int64_t get_total_limit_break() const;  // 前两者之和

		// 2026-11-25 19维火花属性（NirvanaFlame）：字段顺序与服务端 NirvanaFlame.java:30-48 严格一致。
		// 原生为 short 固定值（非百分比）；marker=0xF9 表示服务端确实下发了这 19 项。
		uint8_t get_flame_marker() const;
		int16_t get_nstr() const;
		int16_t get_ndex() const;
		int16_t get_nint() const;
		int16_t get_nluk() const;
		int16_t get_nhp() const;
		int16_t get_nmp() const;
		int16_t get_nwatk() const;
		int16_t get_nmatk() const;
		int16_t get_nwdef() const;
		int16_t get_nmdef() const;
		int16_t get_nacc() const;
		int16_t get_navoid() const;
		int16_t get_nhands() const;
		int16_t get_nspeed() const;
		int16_t get_njump() const;
		int16_t get_nbossdamage() const;
		int16_t get_nignorepdr() const;
		int16_t get_ntotaldamage() const;
		int16_t get_nallstat() const;
		// 2026-11-25 兼容别名：lead 的 EquipTooltip.cpp 使用 camelCase 命名（nbossDamage/nignorePDR/ntotalDamage/nallStat），
		// 与服务端字段名逐字一致；这里转发到同一成员，避免改动 lead 正在渲染的 EquipTooltip 文件。
		int16_t get_nbossDamage() const;
		int16_t get_nignorePDR() const;
		int16_t get_ntotalDamage() const;
		int16_t get_nallStat() const;

		// 融合外观模板 id：0=无；非 0 时角色渲染用此 id 代替真实 item_id（属性不变）。
		// 依据契约 §1.2/§4（fusionanvil-contract.md:87-95,195-202）。
		int32_t get_anvil_item_id() const;

	private:
		EnumMap<EquipStat::Id, uint16_t> stats;
		int32_t item_id;
		int64_t expiration;
		std::string owner;
		int16_t flags;
		uint8_t slots;
		uint8_t level;
		uint8_t itemlevel;
		int16_t itemexp;
		int32_t vicious;
		int16_t potential1;
		int16_t potential2;
		int16_t potential3;
		int16_t bonusPotential1;
		int16_t bonusPotential2;
		int16_t bonusPotential3;  // 2026-11-25 D2：第 6 槽（附加潜能 3）
		uint8_t potState;         // 197 主潜能品级 state：0=旧id分段回退 / 1..4
		uint8_t addState;         // 197 附加潜能品级 state
		// ⑦ 095 强化（Round 15）
		int16_t spark;
		int16_t soul;
		uint8_t starforce;
		// 197 武器突破上限三字段（追加在装备包尾；旧包不读保持 0）
		int64_t limitBreak;
		int64_t addLimitPoint;
		int32_t addLimitNum;
		// 2026-11-25 19维火花下发协议：1B marker + 19×int16（顺序与服务端 NirvanaFlame.java:30-48 一致）。
		uint8_t flameMarker;
		int16_t nstr, ndex, nint, nluk, nhp, nmp, nwatk, nmatk, nwdef, nmdef;
		int16_t nacc, navoid, nhands, nspeed, njump, nbossdamage, nignorepdr, ntotaldamage, nallstat;
		// 融合外观视觉模板（服务端 PacketCreator.addEquip 包尾 int，0=无）。
		int32_t anvilItemId;
		Potential potrank;
		EquipQuality::Id quality;
	};
}