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
#include "ItemParser.h"

namespace ms
{
	namespace ItemParser
	{
		// Parse a normal item from a packet
		void add_item(InPacket& recv, InventoryType::Id invtype, int16_t slot, int32_t id, Inventory& inventory)
		{
			// Read all item stats
			bool cash = recv.read_bool();
			int64_t cashId = 0;
			if (cash)
				cashId = recv.read_long(); // 2026-12-04 C1: 现金道具唯一ID（原skip丢弃）

			int64_t expire = recv.read_long();
			int16_t count = recv.read_short();
			std::string owner = recv.read_string();
			int16_t flag = recv.read_short();

			// If the item is a rechargeable projectile, some additional bytes are sent.
			if ((id / 10000 == 233) || (id / 10000 == 207))
				recv.skip(8);

			inventory.add_item(invtype, slot, id, cash, expire, count, owner, flag, cashId);
		}

		// Parse a pet from a packet
		void add_pet(InPacket& recv, InventoryType::Id invtype, int16_t slot, int32_t id, Inventory& inventory)
		{
			// Read all pet stats
			bool cash = recv.read_bool();
			// AskPet / 本机反查依赖包内 64 位 uniqueId，不可再 skip。
			int64_t unique_id = 0;
			if (cash)
				unique_id = recv.read_long();

			int64_t expire = recv.read_long();
			std::string petname = recv.read_padded_string(13);
			int8_t petlevel = recv.read_byte();
			int16_t closeness = recv.read_short();
			int8_t fullness = recv.read_byte();

			// 2026-12-01：宠物 attribute 位（PET_OWNER_SPEED=0x01）——照 MinMS
			// ItemParser.cpp:65-77 解析，原先 skip(18) 整段吞掉导致宠物恒走低速。
			recv.read_long(); // 重复的 expire
			uint16_t attribute = recv.read_short();
			uint16_t pet_skill = recv.read_short();
			int32_t remain_life = recv.read_int();
			recv.read_short(); // 第二个 attribute word
			(void)pet_skill; (void)remain_life;

			inventory.add_pet(invtype, slot, id, cash, expire, petname, petlevel, closeness, fullness, unique_id, attribute, unique_id);
		}

		// Parse an equip from a packet
		void add_equip(InPacket& recv, InventoryType::Id invtype, int16_t slot, int32_t id, Inventory& inventory)
		{
			// Read equip information
			bool cash = recv.read_bool();
			int64_t cashId = 0;
			if (cash)
				cashId = recv.read_long(); // 2026-12-04 C1

			int64_t expire = recv.read_long();
			uint8_t slots = recv.read_byte();
			uint8_t level = recv.read_byte();

			// Read equip stats
			EnumMap<EquipStat::Id, uint16_t> stats;

			for (auto iter : stats)
				iter.second = recv.read_short();

			// Some more information
			std::string owner = recv.read_string();
			int16_t flag = recv.read_short();
			uint8_t itemlevel = 0;
			uint16_t itemexp = 0;
			int32_t vicious = 0;

			if (cash)
			{
				// Some unused bytes
				recv.skip(10);
			}
			else
			{
				recv.read_byte();
				itemlevel = recv.read_byte();
				recv.read_short();
				itemexp = recv.read_short();
				vicious = recv.read_int();
				recv.read_long();
			}

			recv.skip(12);

			if (slot < 0)
			{
				invtype = InventoryType::Id::EQUIPPED;
				slot = -slot;
			}

			// 095 潜能/魔方：s9 在 equip 包尾部（writeInt(-1) 之后）追加 5 个 int16 潜能行
			//（3 条主潜能 + 2 条 bonus）。
			//
			// ⚠️ P0（Round 8）：这里原本是 5 个裸 read_short()，没有任何可用性保护。
			// 旧 s9（未迁移 V1.11.7__add_inventoryequipment_potential.sql）不发这 10 字节，
			// 于是会把「下一个包的包头」当成潜能耗掉 —— 表现为登录/进图/开背包时
			// 随机错位甚至断联。必须按剩余字节数做版本门控：
			//   剩余 >= 10 → 新服务端，读 5 个 short
			//   否则       → 旧服务端，全部置 0（无潜能）
			// 这里不能复用 recv.available() 判断「包尾」——equip 解析可能处在一个
			// 复合包（如 inventory 批量下发）中间，只要求「够读 10 字节」。
			int16_t p1 = 0, p2 = 0, p3 = 0, bp1 = 0, bp2 = 0;

			// ⚠️ 关键修复：InPacket::available() 返回的是 bool（length()>0），
			// 原 `available() >= 10` 恒为 false，导致 s9 发的 10 字节潜能段被永远跳过，
			// 每件装备少读 10 字节 → SET_FIELD 整段错位 → ring2 误读友谊戒指数/越界。
			// 必须用 length()（剩余字节数）做版本门控。
			if (recv.length() >= 10)
			{
				p1 = recv.read_short();
				p2 = recv.read_short();
				p3 = recv.read_short();
				bp1 = recv.read_short();
				bp2 = recv.read_short();
			}

			// ⑦ 095 强化三件套（Round 15）：火花(2B) + 宝珠(2B) + 星之力(1B) = 5B，
			// 紧跟在潜能 10B 之后。同样按剩余字节数门控 ——
			// 只发了潜能 10B 的旧服务端不会被多读；完全不发强化段的老服全 0。
			int16_t spark_id = 0, soul_id = 0;
			uint8_t star_force = 0;
			// 2026-11-25 D2 三端同步：第 6 槽附加潜能 bonusPotential3。
			// 服务端把它追加在强化三件套 5B 之后（包尾 +15，2B），旧服不发则保持 0。
			int16_t bp3 = 0;

			// ⚠️ 同上加_equip：available() 返回 bool，原 `available() >= 5` 恒为 false，
			// 必须改 length() 才能正确读取 s9 发的 5 字节强化三件套（火花+宝珠+星之力）。
			if (recv.length() >= 5)
			{
				spark_id = recv.read_short();
				soul_id = recv.read_short();
				star_force = static_cast<uint8_t>(recv.read_byte());
			}
			// 第 6 槽：在读完 5B 强化三件套后再按剩余字节门控读取（追加在包尾，不平移前 15B）。
			if (recv.length() >= 2)
			{
				bp3 = recv.read_short();
			}
			// 2026-11-25 197 独立品级：potState/addState 各 1B，继续追加在包尾。
			// 0 = 旧服务端（回退到 id 分段推品级）；1..4 / 17..20 = 197 state。
			uint8_t pot_state = 0, add_state = 0;
			if (recv.length() >= 2)
			{
				pot_state = static_cast<uint8_t>(recv.read_byte());
				add_state = static_cast<uint8_t>(recv.read_byte());
			}

			// 197 武器级突破上限（方案 C，2026-11-25）：long limitBreak + long addLimitPoint + int addLimitNum，
			// 服务端追加在 potState/addState 之后（PacketCreator.addItemInfo）。按剩余字节门控读取；
			// 旧服务端不下发这 20B 时保持 0，不影响前段字段（追加不平移）。
			int64_t limit_break = 0, add_limit_point = 0;
			int32_t add_limit_num = 0;
			if (recv.length() >= 20)
			{
				limit_break = recv.read_long();
				add_limit_point = recv.read_long();
				add_limit_num = recv.read_int();
			}

			// 2026-11-25 19维火花属性下发协议：服务端在装备包尾追加 1B marker(0xF9) + 19×short。
			// 依据：服务端 org.gms.client.inventory.NirvanaFlame.java:30-48 的字段顺序（严格不得重排）。
			// 门控读：先按剩余 >=1 读 marker，仅当 marker==0xF9 且剩余 >=38(19×2) 才读 19 项；
			// 旧服务端没有这段（剩余 0）时全部保持 0，不影响前面任何字段。
			uint8_t flame_marker = 0;
			int16_t nstr = 0, ndex = 0, nint = 0, nluk = 0, nhp = 0;
			int16_t nmp = 0, nwatk = 0, nmatk = 0, nwdef = 0, nmdef = 0;
			int16_t nacc = 0, navoid = 0, nhands = 0, nspeed = 0, njump = 0;
			int16_t nbossdamage = 0, nignorepdr = 0, ntotaldamage = 0, nallstat = 0;
			if (recv.length() >= 1)
			{
				flame_marker = static_cast<uint8_t>(recv.read_byte());
				if (flame_marker == 0xF9 && recv.length() >= 38)
				{
					nstr = recv.read_short();        // 01 nstr
					ndex = recv.read_short();        // 02 ndex
					nint = recv.read_short();        // 03 nint
					nluk = recv.read_short();        // 04 nluk
					nhp = recv.read_short();         // 05 nhp
					nmp = recv.read_short();         // 06 nmp
					nwatk = recv.read_short();       // 07 nwatk
					nmatk = recv.read_short();       // 08 nmatk
					nwdef = recv.read_short();       // 09 nwdef
					nmdef = recv.read_short();       // 10 nmdef
					nacc = recv.read_short();        // 11 nacc
					navoid = recv.read_short();      // 12 navoid
					nhands = recv.read_short();      // 13 nhands
					nspeed = recv.read_short();      // 14 nspeed
					njump = recv.read_short();       // 15 njump
					nbossdamage = recv.read_short(); // 16 nbossDamage
					nignorepdr = recv.read_short();  // 17 nignorePDR
					ntotaldamage = recv.read_short(); // 18 ntotalDamage
					nallstat = recv.read_short();    // 19 nallStat
				}
			}

			inventory.add_equip(invtype, slot, id, cash, expire, slots, level, stats, owner, flag, itemlevel, itemexp, vicious, p1, p2, p3, bp1, bp2, spark_id, soul_id, star_force, bp3, pot_state, add_state, limit_break, add_limit_point, add_limit_num, flame_marker, nstr, ndex, nint, nluk, nhp, nmp, nwatk, nmatk, nwdef, nmdef, nacc, navoid, nhands, nspeed, njump, nbossdamage, nignorepdr, ntotaldamage, nallstat, 0, cashId);
		}

		void parse_item(InPacket& recv, InventoryType::Id invtype, int16_t slot, Inventory& inventory)
		{
			// Read type and item id
			const int8_t packet_type = static_cast<int8_t>(recv.read_byte()); // 'type' byte
			int32_t iid = recv.read_int();

			// 2026-12-03：现金商城取出回执(0x68)以 NONE 传入，按 MinMS 原生从 itemid/type 推导 invtype。
			// 现有唯一调用点 InventoryHandlers.cpp:126 传 mod.type（具体值），不受此分支影响。
			if (invtype == InventoryType::Id::NONE)
			{
				invtype = InventoryType::by_item_id(iid);
				if (invtype == InventoryType::Id::NONE)
				{
					invtype = InventoryType::by_value(packet_type);
					if (invtype == InventoryType::Id::NONE)
						invtype = InventoryType::Id::EQUIP;
				}
			}

			if (invtype == InventoryType::Id::EQUIP || invtype == InventoryType::Id::EQUIPPED)
			{
				// Parse an equip
				add_equip(recv, invtype, slot, iid, inventory);
			}
			else if (iid >= 5000000 && iid <= 5000102)
			{
				// Parse a pet
				add_pet(recv, invtype, slot, iid, inventory);
			}
			else
			{
				// Parse a normal item
				add_item(recv, invtype, slot, iid, inventory);
			}
		}
	}
}