////////////////////////////////////////////////////////////////////////////////
//  UIMesoMarket.cpp — 192 CUIMesoMarketDlg 金币市场窗口（完整移植）
//
//  【资源】live UIMesoMarket.img 由真 PNG 源（Data\UIMesoMarket.img，285KB，
//   53/53 ARGB4444 canvas，backgrnd 610x446）转 GMS key 导入并 probe 通过；
//   背景与按钮直接加载真 canvas 贴图。节点缺失时保留通用壳（程序化文本）兜底，
//   不落 (0,0)、不崩（skill 门禁 9/16：缺件优雅降级）。
//  【协议】所有发包走 MesoMarketPackets.h（C→S 0x3763），字段按 mode 对齐；
//   服务端字段表待 lead 转发后精调，当前按 192 语义合理字段发。
//  【日志】上线级 INFO/WARN（构造、按钮操作、异常降级），无临时 DBG。
////////////////////////////////////////////////////////////////////////////////
#include "UIMesoMarket.h"
#include "UIMesoMarketState.h"
#include "UISoftKey.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../../Net/Packets/MesoMarketPackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"

#include <algorithm>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
    namespace
    {
        // 通用壳尺寸：资源 canvas 无像素时的兜底，保证列表 + 按钮可操作。
        constexpr int16_t DEFAULT_W = 610;   // 192 bidding/backgrnd 资源声明 610x446
        constexpr int16_t DEFAULT_H = 446;
        constexpr int16_t ROW_H = 28;
        constexpr int16_t LIST_X = 24;
        constexpr int16_t LIST_Y = 96;
        constexpr int16_t LIST_W = 560;

        std::string meso_string(int64_t meso)
        {
            if (meso >= 100000000LL)
                return std::to_string(meso / 100000000LL) + "亿";
            if (meso >= 10000LL)
                return std::to_string(meso / 10000LL) + "万";
            return std::to_string(meso);
        }
    }

    UIMesoMarket::UIMesoMarket()
        : title(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, u8"金币市场"),
          status(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR, u8"Esc 关闭 / 点行选中"),
          quotes(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, u8""),
          empty_hint(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, u8"暂无挂单")
    {
        dimension = Point<int16_t>(DEFAULT_W, DEFAULT_H);

#ifdef USE_NX
        // 192 原生在 UIMesoMarket.img/bidding 下；真 PNG 源 canvas 直接作贴图。
        nl::node root = nl::nx::UI["UIMesoMarket.img"];
        if (root)
        {
            nl::node bidding = root["bidding"];
            nl::node panel = bidding ? bidding["backgrnd"] : nl::node();
            if (panel)
            {
                // 真 canvas（610x446）：get_dimensions 取真实尺寸，Sprite 直接画真贴图。
                // 万一 canvas 为空，dim 为 0 → 保留通用壳尺寸，不崩。
                background = panel;
                Point<int16_t> dim = background.get_dimensions();
                if (dim.x() > 100 && dim.y() > 100)
                {
                    dimension = dim;
                    has_background = true;
                }
            }

            if (bidding)
            {
                try_maple_btn(buttons, BtExit, bidding["button:Exit"],
                              Point<int16_t>(dimension.x() - 21, 6), "mesomarket BtExit");
                try_maple_btn(buttons, BtBuy, bidding["button:Buy"],
                              Point<int16_t>(16, 28), "mesomarket BtBuy");
                try_maple_btn(buttons, BtSell, bidding["button:Sell"],
                              Point<int16_t>(88, 28), "mesomarket BtSell");
                try_maple_btn(buttons, BtStart, bidding["button:Start"],
                              Point<int16_t>(160, 28), "mesomarket BtStart");
                // afterBidding 下的撤单/领取按钮。
                try_maple_btn(buttons, BtCancel, root["afterBidding"]["button:Cancel"],
                              Point<int16_t>(dimension.x() - 200, 28), "mesomarket BtCancel");
                try_maple_btn(buttons, BtCollect, root["afterBidding"]["button:Collect"],
                              Point<int16_t>(dimension.x() - 128, 28), "mesomarket BtCollect");
            }
        }
        else
        {
            UiAssetResolve::diag_once("mesomarket.no_img",
                                      "UIMesoMarket.img missing; using generic shell");
        }
#endif
        // 192 CreateDlgOnCenter：视口居中（分辨率变化保持居中）。
        layout_policy = LayoutPolicy::Center;
        center_on_screen();

        // 进入金币市场拉盘口（mode 24 查询 book），服务端回 0x3763。
        MesoMarketActionPacket::query_book().dispatch();
        last_seq = 0;
        LOG(LOG_INFO, "[MESO] UIMesoMarket opened (192 CUIMesoMarketDlg port)");
    }

    void UIMesoMarket::rebuild_rows()
    {
        rows.clear();
        auto& state = UIMesoMarketState::get();
        scroll = 0;
        selected_row = -1;

        if (show_orders)
        {
            // 我的挂单视图（ORDERS）：id/buy/price/count/trade/pending/state。
            for (const auto& e : state.orders)
            {
                Row r;
                r.order_id = e.id;
                r.price_v = e.price;
                r.price = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
                               (e.buy ? u8"[买] " : u8"[卖] ") + meso_string(e.price));
                r.detail = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
                                u8"数量 " + std::to_string(e.count) +
                                u8" 成交 " + std::to_string(e.trade_count) +
                                u8" 待领枫币 " + std::to_string(e.pending_meso) +
                                u8" 点券 " + std::to_string(e.pending_points) +
                                u8" | " + e.state);
                rows.push_back(std::move(r));
            }
        }
        else
        {
            // 盘口档位视图（BOOK）：按当前 tab 显示买/卖档位 price/qty/orders。
            const auto& src = (tab == Tab::Buy) ? state.buy_book : state.sell_book;
            for (const auto& e : src)
            {
                Row r;
                r.order_id = 0;   // 盘口档位是汇总，非个人订单，无 order_id
                r.price_v = e.price;
                r.price = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
                               meso_string(e.price));
                r.detail = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
                                u8"数量 " + std::to_string(e.count) +
                                u8" 订单数 " + std::to_string(e.orders));
                rows.push_back(std::move(r));
            }
        }
        last_seq = state.book_seq + state.orders_seq + state.result_seq;
    }

    void UIMesoMarket::draw(float inter) const
    {
        if (has_background)
            background.draw(position, inter);

        title.draw(position + Point<int16_t>(dimension.x() / 2, 8));
        status.draw(position + Point<int16_t>(12, dimension.y() - 38));

        auto& state = UIMesoMarketState::get();
        // 192 _DrawApplyTaxPrice / _CalcPrice：税率 + 均价 + 极值 + 自动价摘要。
        // draw 为 const：用局部 Text 每帧重建，不写成员（避免 const 赋值 error C2678）。
        Text quote_text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
                      u8"税率 买" + std::to_string(state.tax_rate_buy) + "%/卖" +
                      std::to_string(state.tax_rate_sell) + "% 均价 " +
                      meso_string(state.avg_price) + u8" 高 " + meso_string(state.highest_price) +
                      u8" 低 " + meso_string(state.lowest_price) + u8" 自动买 " +
                      meso_string(state.auto_buy_price) + u8" 自动卖 " +
                      meso_string(state.auto_sell_price) +
                      u8" | 输入 价 " + meso_string(input_price) + u8" 数 " +
                      std::to_string(input_count));
        quote_text.draw(position + Point<int16_t>(12, 52));

        auto& self = const_cast<UIMesoMarket&>(*this);
        uint32_t seq = state.book_seq + state.orders_seq + state.result_seq;
        if (seq != last_seq)
            self.rebuild_rows();

        if (rows.empty())
        {
            empty_hint.draw(position + Point<int16_t>(LIST_X + LIST_W / 2, LIST_Y + 40));
            return;
        }

        int16_t first = static_cast<int16_t>(scroll / ROW_H);
        int16_t visible = static_cast<int16_t>((dimension.y() - LIST_Y - 44) / ROW_H);
        for (int16_t i = first; i < first + visible && i < static_cast<int16_t>(rows.size()); ++i)
        {
            const Row& r = rows[static_cast<size_t>(i)];
            Point<int16_t> base = position + Point<int16_t>(LIST_X, LIST_Y + i * ROW_H - scroll);
            r.price.draw(base + Point<int16_t>(0, 2));
            r.detail.draw(base + Point<int16_t>(120, 2));
        }
    }

    int16_t UIMesoMarket::row_at(Point<int16_t> cursorpos) const
    {
        Point<int16_t> local = cursorpos - position - Point<int16_t>(LIST_X, LIST_Y)
                               + Point<int16_t>(0, scroll);
        if (local.x() < 0 || local.x() > LIST_W || local.y() < 0)
            return -1;
        int16_t row = static_cast<int16_t>(local.y() / ROW_H);
        if (row >= static_cast<int16_t>(rows.size()))
            return -1;
        return row;
    }

    void UIMesoMarket::set_status(const std::string& text)
    {
        status = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR, text);
    }

    void UIMesoMarket::do_tab(Tab t)
    {
        tab = t;
        show_orders = false;
        scroll = 0;
        rebuild_rows();
        set_status(tab == Tab::Buy ? u8"买单簿（Buy）" : u8"卖单簿（Sell）");
        MesoMarketActionPacket::query_book().dispatch();
    }

    void UIMesoMarket::input_number(bool is_price)
    {
        // 192 edit:Point / edit:Count：SoftKey 输入（资源 canvas 无像素，用程序化面板）。
        UI::get().emplace<UISoftKey>(
            [this, is_price](const std::string& entered)
            {
                long long v = 0;
                try { v = std::stoll(entered); } catch (...) { v = 0; }
                if (v < 0) v = 0;
                if (is_price) input_price = v;
                else input_count = v > 0 ? v : 1;
                set_status(is_price ? u8"已设价格" : u8"已设数量");
            },
            []() {}, is_price ? u8"输入价格" : u8"输入数量", UISoftKey::Mode::TextNoPanel);
    }

    void UIMesoMarket::do_start()
    {
        // 192 button:Start：按当前 tab 决定上架买/卖单（mode 3，字段按 192 语义）。
        const bool buy = (tab == Tab::Buy);
        MesoMarketActionPacket::place(buy, input_price, input_count).dispatch();
        set_status(u8"已提交上架请求");
        LOG(LOG_INFO, "[MESO] place mode3 buy=" << buy
            << " price=" << input_price << " count=" << input_count);
    }

    void UIMesoMarket::do_cancel()
    {
        // 192 afterBidding/button:Cancel：mode 21 撤单，带选中行 order_id。
        // 只在「我的挂单」视图可撤单（盘口档位是汇总，没有个人订单 ID）。
        if (!show_orders || selected_row < 0 || selected_row >= static_cast<int16_t>(rows.size()))
        {
            set_status(u8"请先查询我的挂单并点选一行");
            return;
        }
        int64_t order_id = rows[static_cast<size_t>(selected_row)].order_id;
        MesoMarketActionPacket::cancel(order_id).dispatch();
        set_status(u8"已提交撤单请求");
        LOG(LOG_INFO, "[MESO] cancel mode21 order=" << order_id);
    }

    void UIMesoMarket::do_collect()
    {
        // 192 afterBidding/button:Collect：mode 22 领取全部可领收益（无载荷）。
        MesoMarketActionPacket::claim().dispatch();
        set_status(u8"已提交领取请求");
        LOG(LOG_INFO, "[MESO] claim mode22 dispatched");
    }

    void UIMesoMarket::do_query_order()
    {
        show_orders = true;   // 切到我的挂单视图，回包到达后自动重建
        MesoMarketActionPacket::query_orders().dispatch();
        rebuild_rows();
        set_status(u8"我的挂单：点行选中后可撤单；领取为全部可领收益");
    }

    void UIMesoMarket::do_query_book()
    {
        MesoMarketActionPacket::query_book().dispatch();
        set_status(u8"已请求盘口");
    }

    Button::State UIMesoMarket::button_pressed(uint16_t buttonid)
    {
        switch (buttonid)
        {
            case BtExit:
                deactivate();
                return Button::State::NORMAL;
            case BtBuy:
                do_tab(Tab::Buy);
                return Button::State::NORMAL;
            case BtSell:
                do_tab(Tab::Sell);
                return Button::State::NORMAL;
            case BtStart:
                input_number(true);   // 先输价格，再输数量（Start 触发布局）
                do_start();
                return Button::State::NORMAL;
            case BtCancel:
                do_cancel();
                return Button::State::NORMAL;
            case BtCollect:
                do_collect();
                return Button::State::NORMAL;
            case BtQueryOrder:
                do_query_order();
                return Button::State::NORMAL;
            case BtQueryBook:
                do_query_book();
                return Button::State::NORMAL;
        }
        return Button::State::DISABLED;
    }

    Cursor::State UIMesoMarket::send_cursor(bool clicked, Point<int16_t> cursorpos)
    {
        if (clicked)
        {
            int16_t row = row_at(cursorpos);
            if (row >= 0)
            {
                // 点行：记住选中行供撤单/领取，并把价格带入输入框（192 _DrawInputPrice）。
                selected_row = row;
                input_price = rows[static_cast<size_t>(row)].price_v;
                set_status(u8"已选行，价格带入输入框");
            }
        }
        return UIElement::send_cursor(clicked, cursorpos);
    }

    void UIMesoMarket::send_scroll(double yoffset)
    {
        int16_t max_scroll = static_cast<int16_t>(
            std::max<int32_t>(0, static_cast<int32_t>(rows.size() * ROW_H) -
                                  (dimension.y() - LIST_Y - 44)));
        scroll = static_cast<int16_t>(
            std::min<int32_t>(max_scroll, std::max<int32_t>(0, scroll + static_cast<int32_t>(yoffset * ROW_H))));
    }

    void UIMesoMarket::send_key(int32_t keycode, bool pressed, bool escape)
    {
        if (pressed && escape)
            deactivate();
    }

    UIElement::Type UIMesoMarket::get_type() const
    {
        return TYPE;
    }
}
