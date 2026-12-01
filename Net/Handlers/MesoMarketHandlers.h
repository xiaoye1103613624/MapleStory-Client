////////////////////////////////////////////////////////////////////////////////
//  金币市场 3 个 S→C handler（0x3763 / 0x3764 / 0x3765）
//
//  服务端写什么顺序客户端就按什么顺序读；每个字段读之前 recv.available() 校验，
//  不足整条直接 return（拍卖行 exp 4B/8B 教训）。字段明细表待 lead 转发服务端
//  报告后精调，当前按 192 语义 + 合理 POD 落地到 UIMesoMarketState。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../PacketHandler.h"

namespace ms
{
    // 0x3763：long lastPrice + short buyCount + ×{long price,long qty,int orders}
    //         + short sellCount + ×{...}（对齐 MesoMarketPacket.book）。
    class MesoMarketBookHandler : public PacketHandler
    {
    public:
        void handle(InPacket& recv) const override;
    };

    // 0x3764：int mode + int code + string message（对齐 MesoMarketPacket.result）。
    class MesoMarketResultHandler : public PacketHandler
    {
    public:
        void handle(InPacket& recv) const override;
    };

    // 0x3765：int count + ×{long id,int buy,long price,long count,long tradeCount,
    //          long pendingMeso,long pendingPoints,string state}（对齐 orders）。
    class MesoMarketOrdersHandler : public PacketHandler
    {
    public:
        void handle(InPacket& recv) const override;
    };
}
