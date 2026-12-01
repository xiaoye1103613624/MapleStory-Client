////////////////////////////////////////////////////////////////////////////////
//  金币市场 S→C handler 实现（0x3763 / 0x3764 / 0x3765）
//
//  【字段对齐铁律】严格按服务端 MesoMarketPacket.java 的 write 顺序读：
//   BOOK   : long lastPrice + short buyCount + ×{long price,long qty,int orders}
//            + short sellCount + ×{...}
//   RESULT : int mode + int code + string message
//   ORDERS : int count + ×{long id,int buy,long price,long count,long tradeCount,
//            long pendingMeso,long pendingPoints,string state}
//   每字段读前 available() 守卫，不足整条直接 return（拍卖行 4B/8B 教训）。
//  【安全】count 上限 1000，防畸形包分配巨量内存。
//  【日志】上线级 INFO/WARN，无临时 DBG。
////////////////////////////////////////////////////////////////////////////////
#include "MesoMarketHandlers.h"

#include "../../IO/UITypes/UIMesoMarketState.h"
#include "../../Util/Misc.h"

namespace ms
{
    namespace
    {
        constexpr size_t MAX_LEVELS = 1000;
        constexpr size_t MAX_ORDERS = 1000;
        // writeLevel 固定：price(8)+qty(8)+orders(4)=20B
        constexpr size_t LEVEL_FIXED = 20;
        // 我的挂单固定字段（不含 state 字符串）：id(8)+buy(4)+price(8)+count(8)
        //   +trade(8)+pendingMeso(8)+pendingPoints(8)=52B，另 state 串含 2B 长度头
        constexpr size_t ORDER_FIXED = 52;

        void read_level(InPacket& recv, MesoMarketBookEntry& out)
        {
            out.price = static_cast<int64_t>(recv.read_long());
            out.count = static_cast<int64_t>(recv.read_long());
            out.orders = recv.read_int();
        }
    }

    void MesoMarketBookHandler::handle(InPacket& recv) const
    {
        // lastPrice(8) + buyCount(2) 至少 10B
        if (recv.available() < 10)
        {
            LOG(LOG_WARN, "[MESO] book header short, available=" << recv.available());
            return;
        }
        auto& st = UIMesoMarketState::get();
        st.last_price = static_cast<int64_t>(recv.read_long());

        const int16_t buy_count = recv.read_short();
        if (buy_count < 0 || buy_count > static_cast<int16_t>(MAX_LEVELS))
        {
            LOG(LOG_WARN, "[MESO] book buy_count invalid=" << buy_count);
            return;
        }
        st.buy_book.clear();
        for (int16_t i = 0; i < buy_count; ++i)
        {
            if (recv.available() < LEVEL_FIXED)
            {
                LOG(LOG_WARN, "[MESO] book buy level short at " << i);
                return;
            }
            MesoMarketBookEntry e;
            read_level(recv, e);
            st.buy_book.push_back(std::move(e));
        }

        if (recv.available() < 2)
        {
            LOG(LOG_WARN, "[MESO] book sellCount short");
            return;
        }
        const int16_t sell_count = recv.read_short();
        if (sell_count < 0 || sell_count > static_cast<int16_t>(MAX_LEVELS))
        {
            LOG(LOG_WARN, "[MESO] book sell_count invalid=" << sell_count);
            return;
        }
        st.sell_book.clear();
        for (int16_t i = 0; i < sell_count; ++i)
        {
            if (recv.available() < LEVEL_FIXED)
            {
                LOG(LOG_WARN, "[MESO] book sell level short at " << i);
                return;
            }
            MesoMarketBookEntry e;
            read_level(recv, e);
            st.sell_book.push_back(std::move(e));
        }

        // 192 UI 摘要回退：服务端只发 lastPrice，均价/最高/最低/自动价用它兜底显示。
        st.avg_price = st.highest_price = st.lowest_price = st.last_price;
        st.auto_buy_price = st.auto_sell_price = st.last_price;
        ++st.book_seq;
        LOG(LOG_INFO, "[MESO] book last=" << st.last_price
            << " buy=" << buy_count << " sell=" << sell_count);
    }

    void MesoMarketResultHandler::handle(InPacket& recv) const
    {
        // mode(4)+code(4)+string 长度头(2) 至少 10B
        if (recv.available() < 10)
        {
            LOG(LOG_WARN, "[MESO] result short, available=" << recv.available());
            return;
        }
        const int32_t mode = recv.read_int();
        const int32_t code = recv.read_int();
        std::string message = recv.read_string();
        UIMesoMarketState::get().set_result(mode, code, std::move(message));
        LOG(LOG_INFO, "[MESO] result mode=" << mode << " code=" << code);
    }

    void MesoMarketOrdersHandler::handle(InPacket& recv) const
    {
        if (recv.available() < 4)
            return;
        const int32_t count = recv.read_int();
        if (count < 0 || count > static_cast<int32_t>(MAX_ORDERS))
        {
            LOG(LOG_WARN, "[MESO] orders count invalid=" << count);
            return;
        }
        auto& st = UIMesoMarketState::get();
        st.orders.clear();
        for (int32_t i = 0; i < count; ++i)
        {
            // ORDER_FIXED(52) + state 串长度头(2)
            if (recv.available() < ORDER_FIXED + 2)
            {
                LOG(LOG_WARN, "[MESO] orders entry short at " << i);
                return;
            }
            MesoMarketOrderEntry e;
            e.id = static_cast<int64_t>(recv.read_long());
            e.buy = (recv.read_int() != 0);
            e.price = static_cast<int64_t>(recv.read_long());
            e.count = static_cast<int64_t>(recv.read_long());
            e.trade_count = static_cast<int64_t>(recv.read_long());
            e.pending_meso = static_cast<int64_t>(recv.read_long());
            e.pending_points = static_cast<int64_t>(recv.read_long());
            e.state = recv.read_string();
            st.orders.push_back(std::move(e));
        }
        ++st.orders_seq;
        LOG(LOG_INFO, "[MESO] orders count=" << count);
    }
}
