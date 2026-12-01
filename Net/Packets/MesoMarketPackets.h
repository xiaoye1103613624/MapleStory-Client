////////////////////////////////////////////////////////////////////////////////
//  MESO_MARKET_ACTION (C→S 0x3763 = 14179) — 金币市场请求包
//
//  wire（lead 2026-12-01 锁定，服务端按此实现，两端分表同值不冲突）：
//   · C→S MESO_MARKET_ACTION = 0x3763：int mode + 按 mode 载荷
//       mode 3  上架：byte buy(0卖/1买) + long price + long count
//       mode 21 撤单：long order_id
//       mode 22 领取：long order_id
//       mode 23 查询我的订单：无额外载荷
//       mode 24 查询盘口 book：无额外载荷
//   · S→C MESO_MARKET_BOOK 0x3763 / RESULT 0x3764 / ORDERS 0x3765
//     （方向不同、同值不冲突，与拍卖行 0x3751 同范式）。
//
//  【字段对齐说明】服务端 handler 逐字段读，字段明细表待 lead 转发服务端报告；
//  当前按 192 CUIMesoMarketDlg 语义（价格/数量/订单 ID）写合理字段，收到确切表
//  后只改本文件的 write_* 序列，不动 UI / handler 骨架。
//  【教训】invId/orderId 服务端若 writeInt 写出则客户端须 int32（拍卖行 4B/8B
//  教训）；这里先用 long，待字段表确认后按需收窄为 int。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../OutPacket.h"

#include <cstdint>

namespace ms
{
    class MesoMarketActionPacket : public OutPacket
    {
    public:
        // mode 3 上架：buy(0 卖单/1 买单) + 单价 + 数量。
        static MesoMarketActionPacket place(bool buy, int64_t price, int64_t count)
        {
            MesoMarketActionPacket p(3);
            p.write_byte(static_cast<int8_t>(buy ? 1 : 0));
            p.write_long(price);
            p.write_long(count);
            return p;
        }

        // mode 21 撤单：订单 ID。
        static MesoMarketActionPacket cancel(int64_t order_id)
        {
            MesoMarketActionPacket p(21);
            p.write_long(order_id);
            return p;
        }

        // mode 22 领取：按服务端 wire 定稿，无额外载荷（领取全部可领收益）。
        static MesoMarketActionPacket claim()
        {
            return MesoMarketActionPacket(22);
        }

        // mode 23 查询我的订单：无额外载荷。
        static MesoMarketActionPacket query_orders()
        {
            return MesoMarketActionPacket(23);
        }

        // mode 24 查询盘口：无额外载荷。
        static MesoMarketActionPacket query_book()
        {
            return MesoMarketActionPacket(24);
        }

    private:
        explicit MesoMarketActionPacket(int32_t mode)
            : OutPacket(OutPacket::Opcode::MESO_MARKET_ACTION)
        {
            write_int(mode);
        }
    };
}
