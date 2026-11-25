////////////////////////////////////////////////////////////////////////////////
//  强化卷品质 2 个 S→C handler（0x3795 / 0x3796）
//  字段读取顺序严格对齐服务端 ScrollQualityHandler.java 的 write 顺序。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../PacketHandler.h"

namespace ms
{
    // 0x3795：int count + ×{byte index, string name, int successRate,
    //          int need, int mask, int valuesCount, int[] values}
    class ScrollQualityListHandler : public PacketHandler
    {
    public:
        void handle(InPacket& recv) const override;
    };

    // 0x3796：int mode + int code + int equipSlot
    class ScrollQualityResultHandler : public PacketHandler
    {
    public:
        void handle(InPacket& recv) const override;
    };
}
