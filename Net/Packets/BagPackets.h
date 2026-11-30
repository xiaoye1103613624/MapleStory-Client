////////////////////////////////////////////////////////////////////////////////
//  BAG_WINDOW_ACTION (C→S 0x3724 = 14116) — 收纳背包请求包
//
//  2026-11-30 协议契约（与 BeiDou-Server_s9/BagWindowHandler.java 严格一致）：
//   byte action(0 OPEN / 1 WITHDRAW / 2 DEPOSIT / 3 MERGE / 4 MOVE)
//   byte kind(0 装备 / 1 消耗 / 2 设置 / 3 其他 / 4 特殊)
//   WITHDRAW: short bagSlot ; DEPOSIT: short invSlot ; MOVE: short from, short to
//
//  S→C 快照走 0x3725（PacketSwitch::BAG_WINDOW_SNAPSHOT），handler 解码后
//  落地到 UIBagWindow。禁用发明字段。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../OutPacket.h"

#include <cstdint>

namespace ms
{
	class BagWindowPacket : public OutPacket
	{
	public:
		static BagWindowPacket open(int8_t kind)
		{
			BagWindowPacket p(0, kind);
			return p;
		}

		static BagWindowPacket withdraw(int8_t kind, int16_t bag_slot)
		{
			BagWindowPacket p(1, kind);
			p.write_short(bag_slot);
			return p;
		}

		static BagWindowPacket deposit(int8_t kind, int16_t inv_slot)
		{
			BagWindowPacket p(2, kind);
			p.write_short(inv_slot);
			return p;
		}

		static BagWindowPacket merge(int8_t kind)
		{
			BagWindowPacket p(3, kind);
			return p;
		}

		static BagWindowPacket move(int8_t kind, int16_t from, int16_t to)
		{
			BagWindowPacket p(4, kind);
			p.write_short(from);
			p.write_short(to);
			return p;
		}

	private:
		BagWindowPacket(int8_t action, int8_t kind)
			: OutPacket(OutPacket::Opcode::BAG_WINDOW_ACTION)
		{
			write_byte(action);
			write_byte(kind);
		}
	};
}
