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
#include "LoginParser.h"

#include "../../Packets/LoginPackets.h"
#include "../../Session.h"

namespace ms
{
	namespace
	{
		// 见 LoginParser.h 的说明：登录期 SERVER_IP 给的 charId，换频道重连后复用。
		int32_t channel_entry_cid = 0;
		bool channel_reentry_pending = false;

		// SP 段是否走「按职业分列 SP 表」——判据与两端一致：
		//   083 `GW_CharacterStat::Decode @0x4e2a84`：`v17 = _ZtlSecureFuse<short>(a1: this + 57, a2: v24);`
		//        `if ( v17 / 100 == 22 || v17 == 2001 )`
		//   s9  `GameConstants.hasSPTable(Job)`：EVAN(2001) + EVAN1..EVAN10(2200,2210..2218)
		// 注意这不是「骑士团」（Cygnus 1000–1599），是 **Evan / 龙神系**；旧文档的
		// 「骑士团条件解码」命名是错的（round95 纠偏）。wire 以 s9 为准，故按 s9 的
		// 11 个 id 枚举，而不是 083 的 `job/100 == 22` 整段 2200–2299。
		bool has_sp_table(int16_t job)
		{
			switch (job)
			{
			case 2001:
			case 2200:
			case 2210:
			case 2211:
			case 2212:
			case 2213:
			case 2214:
			case 2215:
			case 2216:
			case 2217:
			case 2218:
				return true;
			default:
				return false;
			}
		}
	}

	Account LoginParser::parse_account(InPacket& recv)
	{
		Account account;

		recv.skip_short();

		account.accid = recv.read_int();
		account.female = recv.read_byte();
		account.admin = recv.read_bool();

		recv.skip_byte(); // Admin
		recv.skip_byte(); // Country Code

		account.name = recv.read_string();

		recv.skip_byte();

		account.muted = recv.read_bool();

		recv.skip_long(); // muted until
		recv.skip_long(); // creation date

		recv.skip_int(); // Remove "Select the world you want to play in"

		account.pin = recv.read_bool(); // 0 - Enabled, 1 - Disabled
		account.pic = recv.read_byte(); // 0 - Register, 1 - Ask, 2 - Disabled

		return account;
	}

	World LoginParser::parse_world(InPacket& recv)
	{
		int8_t wid = recv.read_byte();

		if (wid == -1)
			return { {}, {}, {}, 0, 0, wid };

		std::string name = recv.read_string();
		uint8_t flag = recv.read_byte();
		std::string event_message = recv.read_string();

		recv.skip(5);

		std::vector<int32_t> channelload;
		uint8_t channelload_size = recv.read_byte();

		for (uint8_t i = 0; i < channelload_size; ++i)
		{
			recv.skip_string(); // channel name

			channelload.push_back(recv.read_int());

			recv.skip_byte(); // world id
			recv.skip_byte(); // channel id
			recv.skip_bool(); // adult channel
		}

		recv.skip_short();

		return { name, event_message, channelload, channelload_size, flag, wid };
	}

	CharEntry LoginParser::parse_charentry(InPacket& recv)
	{
		int32_t cid = recv.read_int();
		StatsEntry stats = parse_stats(recv);
		LookEntry look = parse_look(recv);

		// v83 CharEntry：look 后先 viewAll 标志字节，再 ranking 开关。
		recv.read_bool(); // viewAll / rankinfo 前置

		stats.has_rank = recv.read_bool();

		if (stats.has_rank)
		{
			int32_t currank = recv.read_int();
			int32_t rankmv = recv.read_int();
			int32_t curjobrank = recv.read_int();
			int32_t jobrankmv = recv.read_int();
			int8_t rankmc = (rankmv > 0) ? '+' : (rankmv < 0) ? '-' : '=';
			int8_t jobrankmc = (jobrankmv > 0) ? '+' : (jobrankmv < 0) ? '-' : '=';

			stats.rank = std::make_pair(currank, rankmc);
			stats.jobrank = std::make_pair(curjobrank, jobrankmc);
		}

		return { stats, look, cid };
	}

	StatsEntry LoginParser::parse_stats(InPacket& recv)
	{
		// TODO: This is similar to CashShopParser.cpp, try and merge these.
		StatsEntry statsentry;

		statsentry.name = recv.read_padded_string(13);
		statsentry.female = recv.read_bool();

		recv.read_byte();	// skin
		recv.read_int();	// face
		recv.read_int();	// hair

		for (size_t i = 0; i < 3; i++)
			statsentry.petids.push_back(recv.read_long());

		// 北斗 gms083 服务端（已为 999 级改造）把 level 写成 **2 字节 short**。
		// 旧代码按 1 字节 read_byte() 读取，等级 >=256 会被截断（256→0），所以 999 上限必须先改这里。
		statsentry.stats[MapleStat::Id::LEVEL] = static_cast<uint16_t>(recv.read_short());
		// job 必须留局部变量：SP 段是否走「分列 SP 表」完全由它决定（见下）。
		const int16_t job = recv.read_short();
		statsentry.stats[MapleStat::Id::JOB] = job;
		statsentry.stats[MapleStat::Id::STR] = recv.read_int();
		statsentry.stats[MapleStat::Id::DEX] = recv.read_int();
		statsentry.stats[MapleStat::Id::INT] = recv.read_int();
		statsentry.stats[MapleStat::Id::LUK] = recv.read_int();
		statsentry.stats[MapleStat::Id::HP] = recv.read_int();
		statsentry.stats[MapleStat::Id::MAXHP] = recv.read_int();
		statsentry.stats[MapleStat::Id::MP] = recv.read_int();
		statsentry.stats[MapleStat::Id::MAXMP] = recv.read_int();
		statsentry.stats[MapleStat::Id::AP] = recv.read_short();
		// SP 段有两个互斥形态，由职业决定（083 `GW_CharacterStat::Decode @0x4e2a84`）：
		//  - Evan / 龙神系（`v17 / 100 == 22 || v17 == 2001`）：SP 字段置 0（不读包），
		//    改由 `sub_4E2745` 读 `Decode1(count)` + 循环 `Decode1(index) + Decode1(value)`，
		//    合计 1 + 2*count 字节；
		//  - 其余职业：`Decode2` 读 1 个 short 当 SP。
		// s9 `PacketCreator.addCharStats`（hasSPTable 分支）写的是同一形态：
		//   `writeByte(effectiveLength)` + 每项 `writeByte(i + 1) + writeByte(remainingSp[i])`。
		// 旧实现无条件 `read_short()` 只吃 2 字节，Evan 角色会少读 2*count 字节，把后面的
		// exp / fame / gachaexp / mapid 整体前移 —— 与「exp 宽度读错导致字段平移」同族，
		// 只是这次错位发生在 SP 段（当前 s9 exp 已是 8B，见下方 parse_stats 注释）。
		// SP 语义：083 对 Evan 把 SP 槽置 0（逐职业 SP 只在表内），当前端技能窗也只有
		// 单一 SP 槽，故同样置 0；表内数值只消费不落库，不发明多职业 SP 模型。
		if (has_sp_table(job))
		{
			const uint8_t sp_entries = recv.read_byte();

			for (uint8_t i = 0; i < sp_entries; i++)
			{
				const uint8_t slot = recv.read_byte(); // 职业序号（wire = 槽位 + 1）
				const uint8_t points = recv.read_byte(); // 该职业剩余 SP
				// 落库到 0 基槽位，供技能窗按当前职业页取点。
				// 参考口径：s9 GameConstants.getSkillBook(2210..2218)=1..9，
				// PacketCreator.addRemainingSkillInfo:168 写 slot+1，故此处减 1 还原。
				statsentry.sp_slots[static_cast<int32_t>(slot) - 1] = points;
			}

			// 单一 SP 槽置 0：多槽语义完整落在 sp_slots。技能窗对 Evan 走 sp_slots 分支。
			statsentry.stats[MapleStat::Id::SP] = 0;
		}
		else
		{
			statsentry.stats[MapleStat::Id::SP] = recv.read_short();
		}
		// exp 宽度按当前对接服务端的 PacketCreator.addCharStats 对齐（2026-12-02 校正）：
		//  - 现行 s9（BeiDou-Server_s9，本端目标）、S10 与主线：writeLong(exp)=8 字节。
		//    s9 由提交 3d5ccc6f8e(#limit-break-exp-bigint, 2026-11-06) 改为 8B；
		//    本端 read_long() 由提交 206f008b(#s9-protocol-align, 2026-11-09) 对齐。
		//    布局 exp8 / fame2 / gacha4 / map4 / portal1 / tail4。
		//  - BeiDou-Server-original(分支 rust/v0.0.1) 仍是老协议：writeInt(exp)=4B
		//    + level writeByte 1B + 四维/HP/MP writeShort 2B，与本端布局不兼容。
		//    切到它必须整套回退协议，否则字段平移 4B 复现进图白屏。
		// 历史教训：2026-11-05 的「s9=4B read_int+skip4」定案已被上述提交取代。
		// 「读错 exp 宽度」不抛 PacketError（总长仍 19B），只把字段整体平移 4B：
		// 按 4B 解析现行 8B s9 包时，skip(4)//gachaexp 会吞掉真实 mapId
		// (00 e1 f5 05 = 100000000 射手村)，再从 spawnpoint 槽读出 16 当 mapid →
		// Stage::load 抛 map data missing → 进图白屏 + 小地图 MIN 条。
		// 实机字节：CHARLIST(0x0b) mapId=100000000 @88、spawnpoint=16 @92、charLook @97。
		statsentry.exp = recv.read_long();
		statsentry.stats[MapleStat::Id::FAME] = recv.read_short();

		recv.skip(4); // gachaexp

		statsentry.mapid = recv.read_int();
		statsentry.portal = recv.read_byte();

		// spawnpoint 之后固定补一个 int(0)（s9 现行 8B exp 布局与主线一致都有此 tail；
		// 仅 BeiDou-Server-original 的 4B 老布局需另行核对）。跳过它 parse_look
		// 才会落在 charLook 起点（stats+89）。旧文档「s9 无尾部 timestamp」已失效。
		recv.skip(4);
		return statsentry;
	}

	LookEntry LoginParser::parse_look(InPacket& recv)
	{
		LookEntry look;

		look.female = recv.read_bool();
		look.skin = recv.read_byte();
		look.faceid = recv.read_int();

		recv.read_bool(); // megaphone

		look.hairid = recv.read_int();

		uint8_t eqslot = recv.read_byte();

		while (eqslot != 0xFF)
		{
			look.equips[eqslot] = recv.read_int();
			eqslot = recv.read_byte();
		}

		uint8_t mskeqslot = recv.read_byte();

		while (mskeqslot != 0xFF)
		{
			look.maskedequips[mskeqslot] = recv.read_int();
			mskeqslot = recv.read_byte();
		}

		look.maskedequips[-111] = recv.read_int();

		for (uint8_t i = 0; i < 3; i++)
			look.petids.push_back(recv.read_int());

		return look;
	}

	void LoginParser::parse_login(InPacket& recv)
	{
		recv.skip_byte();

		// Read the IPv4 address in a string
		std::string addrstr;

		for (size_t i = 0; i < 4; i++)
		{
			uint8_t num = static_cast<uint8_t>(recv.read_byte());
			addrstr.append(std::to_string(num));

			if (i < 3)
				addrstr.push_back('.');
		}

		// Read the port address in a string
		std::string portstr = std::to_string(recv.read_short());

		// Attempt to reconnect to the server
		Session::get().reconnect(addrstr.c_str(), portstr.c_str());

		// 换频道走的就是这一条：CHANGE_CHANNEL 的回包不带 charId，服务端那句
		// PLAYER_LOGIN 得由我们自己补（PlayerLoggedinHandler.validateState 要求
		// !isLoggedIn()，新连接正好满足）。正常登录时 ServerIPHandler 紧接着会发
		// 同一个包，所以只在 UIChannel 挂过标记时补，避免重复入场。
		// 注意：与正常登录（ServerIPHandler 无条件发 PLAYER_LOGIN）保持一致，
		// 不可在此判 is_connected()——reconnect 已同步建连，瞬时判据会误杀换频道重入。
		if (channel_reentry_pending)
		{
			channel_reentry_pending = false;

			if (channel_entry_cid != 0)
				PlayerLoginPacket(channel_entry_cid).dispatch();
			else
				LOG(LOG_NETWORK, "channel reentry skipped: cid=0");
		}
	}

	void LoginParser::note_channel_entry_cid(int32_t cid)
	{
		channel_entry_cid = cid;
	}

	void LoginParser::expect_channel_reentry()
	{
		channel_reentry_pending = true;
	}

	void LoginParser::clear_channel_reentry()
	{
		channel_reentry_pending = false;
	}
}