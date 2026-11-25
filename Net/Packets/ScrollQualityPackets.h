////////////////////////////////////////////////////////////////////////////////
//  SCROLL_QUALITY_ACTION (C→S 0x3794 = 14228) — 197 强化卷品质请求包
//
//  严格对齐服务端 ScrollQualityHandler.java 的 mode 分发与逐字段读取：
//   int mode（0=查列表, 1=应用）
//   mode 0：int equipSlot
//   mode 1：int scrollIndex + int equipSlot
//
//  本版客户端 BtApply 按需求固定 equipSlot=0（简化：未接背包选中装备槽），
//  查列表同样发 equipSlot=0。后续接背包选中后可从外部传入真实槽位。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../OutPacket.h"

#include <cstdint>

namespace ms
{
    class ScrollQualityActionPacket : public OutPacket
    {
    public:
        // mode=0 查询列表：int equipSlot（本版简化为 0）
        static ScrollQualityActionPacket query(int32_t equip_slot = 0)
        {
            ScrollQualityActionPacket p(0);
            p.write_int(equip_slot);
            return p;
        }

        // mode=1 应用卷轴：int scrollIndex + int equipSlot（本版 equipSlot 固定 0）
        static ScrollQualityActionPacket apply(int32_t scroll_index, int32_t equip_slot = 0)
        {
            ScrollQualityActionPacket p(1);
            p.write_int(scroll_index);
            p.write_int(equip_slot);
            return p;
        }

    private:
        explicit ScrollQualityActionPacket(int32_t mode)
            : OutPacket(OutPacket::Opcode::SCROLL_QUALITY_ACTION)
        {
            write_int(mode);
        }
    };
}
