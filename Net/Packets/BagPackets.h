////////////////////////////////////////////////////////////////////////////////
//  BAG_WINDOW_ACTION (C→S 0x3724 = 14116) — 收纳背包请求包
//
//  2026-11-30 协议契约（与 BeiDou-Server_s9/BagWindowHandler.java 严格一致）：
//   byte action(0 OPEN / 1 WITHDRAW / 2 DEPOSIT / 3 MERGE / 4 MOVE)
//   byte kind(0 装备 / 1 消耗 / 2 设置 / 3 其他 / 4 特殊)
//   WITHDRAW: short bagSlot ; DEPOSIT: short invSlot ; MOVE: short from, short to
//
//  2026-12-01 扩展（README:44-50），服务端 BagWindowHandler.java 配套新增：
//   action 5 AUTO_COLLECT / 6 SORT / 7 EXPAND，三者都只带 byte kind（无额外字段）。
//   · AUTO_COLLECT：把角色背包中当前 kind 大类型的道具自动收进收纳背包同 kind，
//     服务端按 StorageBag 容量逐件收，回整包快照。
//   · SORT：整理当前 kind 的收纳格子（服务端重排 slot）。
//   · EXPAND：扣 1000 点券 + 当前 kind 上限 +5 + DB 持久化，回带 atCapacity 的快照。
//   三者 wire 均为 [byte action][byte kind]，与 0/3 工厂同构，易核对。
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

		// 2026-12-01 互拖指定数量：wire 在 slot 后追加 short quantity。
		// 兼容契约：服务端 available()<4 时只读 slot、按整栈处理（旧客户端零回归）。
		// 2026-12-05: withdraw追加targetInvSlot(-1=自选空槽,兼容旧2short包)。
		static BagWindowPacket withdraw(int8_t kind, int16_t bag_slot, int16_t qty = 0,
		                                int16_t target_inv_slot = -1)
		{
			BagWindowPacket p(1, kind);
			p.write_short(bag_slot);
			p.write_short(qty);
			p.write_short(target_inv_slot); // 2026-12-05 -1=firstFree
			return p;
		}

		// 2026-12-04 五项审计④：deposit 追加 targetBagSlot（用户已拍板允许 wire 变更）。
		// wire: [byte action=2][byte kind][short invSlot][short qty][short targetBagSlot]
		// short 小端（OutPacket::write_short:60-67）。targetBagSlot=-1 表示未指定，
		// 服务端按 firstFreeSlot 顺延（兼容旧行为/双击无目标槽场景）。
		static BagWindowPacket deposit(int8_t kind, int16_t inv_slot, int16_t qty = 0,
		                               int16_t target_bag_slot = -1)
		{
			BagWindowPacket p(2, kind);
			p.write_short(inv_slot);
			p.write_short(qty);              // 0 = 整栈
			p.write_short(target_bag_slot);  // -1 = 服务端自选空槽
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

		// 2026-12-01 新增：action 5 = AUTO_COLLECT。按当前激活 kind 自动从角色背包
		// 对应大类型收道具进收纳背包（服务端配套 BagWindowHandler）。只带 kind。
		static BagWindowPacket auto_collect(int8_t kind)
		{
			return BagWindowPacket(5, kind);
		}

		// 2026-12-01 新增：action 6 = SORT。整理当前 kind 收纳格（服务端重排 slot）。
		static BagWindowPacket sort(int8_t kind)
		{
			return BagWindowPacket(6, kind);
		}

		// 2026-12-01 新增：action 7 = EXPAND。确认窗点 YES 后才发；服务端扣 1000
		// 点券 + 当前 kind 上限 +5 + DB 持久化（用户已授权 DML）。只带 kind。
		static BagWindowPacket expand(int8_t kind)
		{
			return BagWindowPacket(7, kind);
		}

		// 2026-12-05 action8 DROP_STAGE: 拖到UI外→从扩展背包移除并丢地图。
		static BagWindowPacket drop_stage(int8_t kind, int16_t bag_slot, int16_t qty = 0)
		{
			BagWindowPacket p(8, kind);
			p.write_short(bag_slot);
			p.write_short(qty);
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
