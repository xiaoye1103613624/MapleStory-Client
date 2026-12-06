////////////////////////////////////////////////////////////////////////////////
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
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../OutPacket.h"

#include <array>
#include <cstddef>
#include <string>

namespace ms
{
	// 现金商城购买包：Opcode CASHSHOP_OPERATION(229)（已修正：原误抄 Send 侧 325，见 OutPacket.h 注释），与 s9 CashOperationHandler action 0x03 对齐。
	// 服务端读取顺序：byte action(0x03) -> byte(占位 0) -> int useNX -> int sn。
	class CashShopBuyPacket : public OutPacket
	{
	public:
		CashShopBuyPacket(int32_t useNX, int32_t sn) : OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x03);
			write_byte(0);
			write_int(useNX);
			write_int(sn);
		}
	};

	// 愿望清单：action 0x05，固定写 10 个 int SN（不足补 0）。对照 s9 modifyWishList。
	class CashShopWishPacket : public OutPacket
	{
	public:
		explicit CashShopWishPacket(const std::array<int32_t, 10>& sns)
			: OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x05);
			for (std::size_t i = 0; i < sns.size(); ++i)
				write_int(sns[i]);
		}

		explicit CashShopWishPacket(int32_t sn) : CashShopWishPacket(std::array<int32_t, 10>{ sn }) {}
	};

	// 礼品：action 0x04 — birthday, sn, name, msg（s9）
	class CashShopGiftPacket : public OutPacket
	{
	public:
		CashShopGiftPacket(int32_t birthday, int32_t sn, const std::string& name, const std::string& msg)
			: OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x04);
			write_int(birthday);
			write_int(sn);
			write_string(name);
			write_string(msg);
		}
		// 2026-12-04 心愿送礼三档（IDA GiftWishItem@0x472c67）：
		// 11120xx情侣戒→0x1D(29)、11128xx(后缀0/1/2)好友戒→0x23(35)、910xxxx礼包→0x1F(31)、其余→0x04。
		// 29/35 多写一个 int 支付钱包标志(4=NX_PREPAID，s9读toCharge/payment)。
		static int8_t action_for_sn(int32_t sn)
		{
			const int32_t div100 = sn / 100, mod10 = sn % 10;
			if (div100 == 11128 && mod10 <= 2) return 35;
			if (div100 == 11120 && sn != 1112000) return 29;
			if (sn / 10000 == 910) return 31;
			return 4;
		}
		static CashShopGiftPacket gift_for_sn(int32_t birthday, int32_t sn,
		                                      const std::string& name, const std::string& msg)
		{
			return CashShopGiftPacket(birthday, sn, name, msg, action_for_sn(sn));
		}
	private:
		CashShopGiftPacket(int32_t birthday, int32_t sn, const std::string& name,
		                   const std::string& msg, int8_t action)
			: OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(static_cast<uint8_t>(action));
			write_int(birthday);
			if (action == 29 || action == 35)
				write_int(4); // NX_PREPAID 支付标志
			write_int(sn);
			write_string(name);
			write_string(msg);
		}
	};

	// 从现金栏取出：action 0x0D — cashId
	class CashShopTakePacket : public OutPacket
	{
	public:
		explicit CashShopTakePacket(int32_t cashId) : OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x0D);
			write_int(cashId);
		}
	};

	// 放入现金栏：action 0x0E — cashId, skip4, invType
	class CashShopPutPacket : public OutPacket
	{
	public:
		CashShopPutPacket(int32_t cashId, int8_t invType) : OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x0E);
			write_int(cashId);
			skip(4);
			write_byte(invType);
		}
	};

	// 礼包购买：action 0x1E — 与 buy 同体（byte0 + useNX + sn）
	class CashShopPackagePacket : public OutPacket
	{
	public:
		CashShopPackagePacket(int32_t useNX, int32_t sn) : OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x1E);
			write_byte(0);
			write_int(useNX);
			write_int(sn);
		}
	};

	// 背包扩容：0x06 mode0 — skip1, cash, mode0, invType
	class CashShopInvSlotPacket : public OutPacket
	{
	public:
		CashShopInvSlotPacket(int32_t cash, int8_t invType) : OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x06);
			write_byte(0);
			write_int(cash);
			write_byte(0);
			write_byte(invType);
		}
	};

	// 背包扩容：0x06 mode1 — skip1, cash, mode1, sn
	class CashShopInvSlotSnPacket : public OutPacket
	{
	public:
		CashShopInvSlotSnPacket(int32_t cash, int32_t sn) : OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x06);
			write_byte(0);
			write_int(cash);
			write_byte(1);
			write_int(sn);
		}
	};

	// 仓库扩容：0x07 — skip1, cash, mode
	class CashShopStorageSlotPacket : public OutPacket
	{
	public:
		explicit CashShopStorageSlotPacket(int32_t cash)
			: OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x07);
			write_byte(0);
			write_int(cash);
			write_byte(0);
		}

		CashShopStorageSlotPacket(int32_t cash, int32_t sn)
			: OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x07);
			write_byte(0);
			write_int(cash);
			write_byte(1);
			write_int(sn);
		}
	};

	// 角色栏扩容：0x08 — skip1, cash, sn
	class CashShopCharSlotPacket : public OutPacket
	{
	public:
		CashShopCharSlotPacket(int32_t cash, int32_t sn)
			: OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x08);
			write_byte(0);
			write_int(cash);
			write_int(sn);
		}
	};

	// 刷新点券余额：s9 RecvOpcode.CHECK_CASH(0xE4) → TouchingCashShopHandler → QUERY_CASH_RESULT
	class CheckCashPacket : public OutPacket
	{
	public:
		CheckCashPacket() : OutPacket(OutPacket::Opcode::CHECK_CASH) {}
	};

	// 095 魔方重洗请求：action 0x40 + 装备库存槽位(short)。服务端 CashOperationHandler 对应处理。
	class CubeRerollPacket : public OutPacket
	{
	public:
		CubeRerollPacket(int16_t slot) : OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x40);
			write_short(slot);
		}
	};

	// 2026-12-04 改名/转服请求包（IDA：sub_4733CA/sub_47359C/sub_47342F + s9对接）
	// 改名券购买：op16(NAME_TRANSFER) — int cid + int token
	class CashShopNameTransferPacket : public OutPacket
	{
	public:
		CashShopNameTransferPacket(int32_t cid, int32_t token) : OutPacket(16)
		{
			write_int(cid);
			write_int(token);
		}
	};
	// 转服券购买：op18(WORLD_TRANSFER) — int cid + int token
	class CashShopWorldTransferPacket : public OutPacket
	{
	public:
		CashShopWorldTransferPacket(int32_t cid, int32_t token) : OutPacket(18)
		{
			write_int(cid);
			write_int(token);
		}
	};
	// 改名确认：op229 action0x2E — int SN + string checkedName + string inputName
	class CashShopChangeNamePacket : public OutPacket
	{
	public:
		CashShopChangeNamePacket(int32_t sn, const std::string& checked, const std::string& input)
			: OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x2E);
			write_int(sn);
			write_string(checked);
			write_string(input);
		}
	};
	// 转服确认：op229 action0x31 — int SN + int worldId
	class CashShopTransferWorldConfirmPacket : public OutPacket
	{
	public:
		CashShopTransferWorldConfirmPacket(int32_t sn, int32_t worldId)
			: OutPacket(OutPacket::Opcode::CASHSHOP_OPERATION)
		{
			write_byte(0x31);
			write_int(sn);
			write_int(worldId);
		}
	};
}
