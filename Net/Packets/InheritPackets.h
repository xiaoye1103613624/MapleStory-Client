////////////////////////////////////////////////////////////////////////////////
//  INHERIT_ACTION (C→S 0x3797 = 14231) — 装备继承（传承卷轴）请求包
//
//  2026-11-26 协议契约（服务端代理同步实现，严格一致，禁止发明字段）：
//   int mode（0=开窗校验 / 1=执行继承）
//   mode=0：int scrollSlot（双击 USE 背包的传承卷轴 2538000 时发）
//   mode=1：int scrollSlot, int srcSlot, int decSlot
//           （src=源装备所在 EQUIP 槽，dec=目标装备所在 EQUIP 槽；
//             197 语义：成功后服务端 remove 源装备，另发 modifyInventory(true)
//             重建物品，客户端已有 handler，无需新写）
//
//  与 S→C INHERIT_RESULT 0x3798(14232) 分属两张表，勿混用。
//  依据：192 原生资源 UI_004.wz / UIWindow3.img/Inheritance（backgrnd, Bt_X,
//  Complete 等子节点，见 orange-wz MCP 取证 notes），双击触发卷轴
//  2538000「额外属性传承卷轴」（live String/Consume.img/2538000/name）。
//////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../OutPacket.h"

#include <cstdint>

namespace ms
{
    class InheritActionPacket : public OutPacket
    {
    public:
        // mode=0 开窗校验：int scrollSlot。服务端回 0x3798 mode0 code0 才允许开窗。
        static InheritActionPacket open(int32_t scroll_slot)
        {
            InheritActionPacket p(0);
            p.write_int(scroll_slot);
            return p;
        }

        // mode=1 执行继承：int scrollSlot + int srcSlot + int decSlot。
        static InheritActionPacket execute(int32_t scroll_slot, int32_t src_slot, int32_t dec_slot)
        {
            InheritActionPacket p(1);
            p.write_int(scroll_slot);
            p.write_int(src_slot);
            p.write_int(dec_slot);
            return p;
        }

    private:
        explicit InheritActionPacket(int32_t mode)
            : OutPacket(OutPacket::Opcode::INHERIT_ACTION)
        {
            write_int(mode);
        }
    };
}
