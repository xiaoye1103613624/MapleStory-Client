////////////////////////////////////////////////////////////////////////////////
//  UIMesoMarketState — 金币市场 S→C 数据的单例落地（供 handler 写入、UI 读取）
//
//  wire 字段序严格对齐服务端 MesoMarketPacket.java（2026-12-01 lead 转发定稿）：
//   · BOOK   0x3763：long lastPrice + short buyCount + ×{long price, long qty,
//                    int orders} + short sellCount + ×{...}
//   · RESULT 0x3764：int mode + int code + string message
//   · ORDERS 0x3765：int count + ×{long id, int buy, long price, long count,
//                    long tradeCount, long pendingMeso, long pendingPoints,
//                    string state}
//
//  语义（282 金币市场 = 枫币↔点券交易所）：Buy/Sell 是买/卖点券，非物品上架；
//  price/count 是价格档位与数量，无背包物品字段。
//
//  192 CUIMesoMarketDlg 的税率/均价/极值/自动价是本地 UI 概念，服务端 BOOk 只发
//  lastPrice → 均价/最高/最低回退显示 lastPrice，税率保留本地默认（待服务端扩展）。
//  收包线程只写 POD/vector，UI 主线程读；快照直接覆盖（与 UIAuctionState 同范式）。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ms
{
    // 盘口单档：服务端 writeLevel = long price + long qty + int orders。
    struct MesoMarketBookEntry
    {
        int64_t price = 0;
        int64_t count = 0;
        int32_t orders = 0;
    };

    // 我的挂单：服务端 orders() 逐条字段。
    struct MesoMarketOrderEntry
    {
        int64_t id = 0;
        bool buy = false;
        int64_t price = 0;
        int64_t count = 0;
        int64_t trade_count = 0;
        int64_t pending_meso = 0;
        int64_t pending_points = 0;
        std::string state;
    };

    class UIMesoMarketState
    {
    public:
        static UIMesoMarketState& get()
        {
            static UIMesoMarketState instance;
            return instance;
        }

        void set_result(int32_t mode, int32_t code, std::string message)
        {
            last_mode = mode;
            last_code = code;
            last_message = std::move(message);
            ++result_seq;
        }

        int32_t last_mode = 0;
        int32_t last_code = 0;
        std::string last_message;
        uint32_t result_seq = 0;

        std::vector<MesoMarketBookEntry> buy_book;
        std::vector<MesoMarketBookEntry> sell_book;
        int64_t last_price = 0;
        // 192 UI 摘要（服务端未下发，本地回退显示 last_price）。
        int32_t tax_rate_buy = 0;
        int32_t tax_rate_sell = 0;
        int64_t avg_price = 0;
        int64_t highest_price = 0;
        int64_t lowest_price = 0;
        int64_t auto_buy_price = 0;
        int64_t auto_sell_price = 0;
        uint32_t book_seq = 0;

        std::vector<MesoMarketOrderEntry> orders;
        uint32_t orders_seq = 0;
    };
}
