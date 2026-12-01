////////////////////////////////////////////////////////////////////////////////
//  UIAuction.cpp — 192 UIAuction.img 拍卖行面板
//
//  视觉：通用壳风格（本项目 192 UI 惯例），列表面板不追求像素级对齐，视觉待精修。
//  资源：优先 UIAuction.img/main/backgrnd；按钮从 UIAuction.img/main 下同名节点加载，
//        缺节点则不创建对应按钮 + diag_once 记录，不静默落 (0,0)。
//  数据：UIAuctionState 单例由 5 个 S→C handler 落地；本类 draw 前比对 seq 重建文本行。
//  交互：列表点行=购买（首页/行情）或领取（完成视图），按钮 Sell/MarketPrice/
//        Complete 切视图并按需发包，Search 发搜索包，SlotUI/Help 提示预留。
////////////////////////////////////////////////////////////////////////////////
#include "UIAuction.h"
#include "UIAuctionState.h"
#include "UIItemInventory.h"
#include "UISoftKey.h"

#include "../UI.h"
#include "../KeyAction.h"
#include "../Components/MapleButton.h"
#include "../../Gameplay/Stage.h"
#include "../../Character/Player.h"
#include "../../Net/Packets/AuctionPackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"
#include "../../Util/Locale.h"

#include <algorithm>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
    namespace
    {
        // 通用壳默认尺寸：资源缺失时仍能显示列表 + 按钮，可操作。
        constexpr int16_t DEFAULT_W = 400;
        constexpr int16_t DEFAULT_H = 460;

        std::string meso_string(int64_t meso)
        {
            if (meso >= 100000000LL)
                return std::to_string(meso / 100000000LL) + "亿";
            if (meso >= 10000LL)
                return std::to_string(meso / 10000LL) + "万";
            return std::to_string(meso);
        }
    }

    UIAuction::UIAuction()
        : title(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, u8"拍卖行"),
          status(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR, u8"点按钮操作 / Esc 关闭"),
          empty_hint(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, u8"暂无数据")
    {
        dimension = Point<int16_t>(DEFAULT_W, DEFAULT_H);

#ifdef USE_NX
        // 192 原生在 UI_002.wz/UIAuction.img（不像 Maker 在 UIWindow.img），
        // 直接按 AGENTS 允许的方式索引 nl::nx::UI，并判空优雅降级。
        nl::node aucroot = nl::nx::UI["UIAuction.img"];
        if (aucroot)
        {
            nl::node main = aucroot["main"];
            nl::node panel = main ? main["backgrnd"] : nl::node();
            if (panel)
            {
                background = panel;
                has_background = true;
                dimension = background.get_dimensions();
            }

            if (main)
            {
                // 资源里的按钮名沿用原生 button:XXX；try_maple_btn 内部会判空 + diag。
                try_maple_btn(buttons, BtExit, main["button:Exit"],
                              Point<int16_t>(dimension.x() - 21, 6), "auction BtExit");
                try_maple_btn(buttons, BtSearch, main["button:Search"],
                              Point<int16_t>(dimension.x() - 88, 28), "auction BtSearch");
                try_maple_btn(buttons, BtSell, main["button:Sell"],
                              Point<int16_t>(16, 28), "auction BtSell");
                try_maple_btn(buttons, BtMarketPrice, main["button:MarketPrice"],
                              Point<int16_t>(88, 28), "auction BtMarketPrice");
                try_maple_btn(buttons, BtComplete, main["button:Complete"],
                              Point<int16_t>(160, 28), "auction BtComplete");
                try_maple_btn(buttons, BtSlotUI, main["button:SlotUI"],
                              Point<int16_t>(dimension.x() - 160, 28), "auction BtSlotUI");
                try_maple_btn(buttons, BtHelp, main["button:Help"],
                              Point<int16_t>(dimension.x() - 232, 28), "auction BtHelp");
            }
        }
        else
        {
            UiAssetResolve::diag_once("auction.no_img", "UIAuction.img missing; using generic shell");
        }
#endif

        // SideMenu/StatusBar 入口打开时不落 (0,0)；分辨率变化保持居中。
        layout_policy = LayoutPolicy::Center;
        center_on_screen();

        // 进入拍卖：服务端回 0x3750 + 0x3751(home) + 0x3751(quotes)。
        // 2026-12-01：构造函数只发 enter；离开（mode1）在 BtExit/Esc 关闭时发，
        // 避免刚打开就发 leave。last_seq 归零触发首次重建。
        AuctionActionPacket::enter().dispatch();
        last_seq = 0;
    }

    void UIAuction::rebuild_rows()
    {
        rows.clear();
        auto& state = UIAuctionState::get();
        scroll = 0;

        if (view == 2)
        {
            for (const auto& e : state.complete_list)
            {
                const std::string name = ItemData::get(e.itemId).get_name();
                Row r;
                r.inv_id = e.invId;
                r.item_id = e.itemId;
                r.meso_or_bid = e.bid;
                r.icon = ItemData::get(e.itemId).get_icon(false);
                r.name = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
                              name + " x" + std::to_string(e.qty));
                // 2026-12-01：status=4（下架待领回）显示「重新上架」提示，单击走 relist；其余走领取。
                const char* hint = (e.status == 4) ? u8"  [单击重新上架]" : u8"  [点此领取]";
                r.detail = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
                                u8"成交/标价 " + meso_string(e.bid) + hint);
                rows.push_back(std::move(r));
            }
            last_seq = state.complete_seq;
            return;
        }

        // 2026-12-01：view 3 = 出售窗口（模式 50 的 0x3752 独立列表）。
        // 合并两类「我的道具」：① 在售中（sell_list，status=0）；② 下架待领回
        // （complete_list 中 status=4，单击可重新上架）。二者分别带 seq，按 seq 之和重建。
        if (view == 3)
        {
            for (const auto& e : state.sell_list)
            {
                const std::string name = ItemData::get(e.itemId).get_name();
                Row r;
                r.inv_id = e.invId;
                r.item_id = e.itemId;
                r.meso_or_bid = e.meso;
                r.icon = ItemData::get(e.itemId).get_icon(false);
                r.name = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
                              name + " x" + std::to_string(e.qty));
                r.detail = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
                                meso_string(e.meso) + u8" | 出售中");
                rows.push_back(std::move(r));
            }
            // 下架待领回条目（status=4）：出售窗口内提供「重新上架」入口。
            for (const auto& e : state.complete_list)
            {
                if (e.status != 4)
                    continue;
                const std::string name = ItemData::get(e.itemId).get_name();
                Row r;
                r.inv_id = e.invId;
                r.item_id = e.itemId;
                r.meso_or_bid = e.bid;
                r.icon = ItemData::get(e.itemId).get_icon(false);
                r.name = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
                              name + " x" + std::to_string(e.qty));
                r.detail = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
                                u8"已下架  [单击重新上架]");
                rows.push_back(std::move(r));
            }
            last_seq = state.sell_seq + state.complete_seq;
            return;
        }

        const std::vector<AuctionEntry>& src = (view == 1) ? state.quotes_list : state.home_list;
        for (const auto& e : src)
        {
            const std::string name = ItemData::get(e.itemId).get_name();
            Row r;
            r.inv_id = e.invId;
            r.item_id = e.itemId;
            r.meso_or_bid = e.meso;
            r.icon = ItemData::get(e.itemId).get_icon(false);
            r.name = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
                          name + " x" + std::to_string(e.qty));
            r.detail = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
                            meso_string(e.meso) + u8" | " + e.owner);
            rows.push_back(std::move(r));
        }
        last_seq = (view == 1) ? state.quotes_seq : state.home_seq;
    }

    void UIAuction::draw(float inter) const
    {
        if (has_background)
            background.draw(position, inter);

        title.draw(position + Point<int16_t>(dimension.x() / 2, 8));
        status.draw(position + Point<int16_t>(12, dimension.y() - 38));

        // const 路径：用 mutable 缓存文本行（与 UIElement::draw_sprites 的 fade_in 同口径）。
        // 这里通过 const_cast 重建是局部可控的：UIAuction 只有本线程绘制。
        auto& self = const_cast<UIAuction&>(*this);

        // 2026-12-01：挂起的单击若已超过双击窗口（300ms 内无第二次点击），在此兑现 mode20，
        // 保证「单击购买」不因双击判定而丢失（每帧检查，最多延迟 300ms）。
        if (self.pending_click)
        {
            auto now = std::chrono::steady_clock::now();
            if (std::chrono::duration_cast<std::chrono::milliseconds>(now - self.pending_since).count()
                > DOUBLE_CLICK_MS)
            {
                AuctionActionPacket::buy(static_cast<int32_t>(self.pending_inv_id), self.pending_price).dispatch();
                self.pending_click = false;
                self.set_status(u8"已发送购买请求");
            }
        }

        auto& state = UIAuctionState::get();
        uint32_t seq = (view == 3) ? (state.sell_seq + state.complete_seq)
                     : ((view == 2) ? state.complete_seq
                     : ((view == 1) ? state.quotes_seq : state.home_seq));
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
            r.icon.draw(DrawArgument(base + Point<int16_t>(0, 4)));
            r.name.draw(base + Point<int16_t>(34, 2));
            r.detail.draw(base + Point<int16_t>(34, 16));
        }
    }

    int16_t UIAuction::row_at(Point<int16_t> cursorpos) const
    {
        Point<int16_t> local = cursorpos - position - Point<int16_t>(LIST_X, LIST_Y) + Point<int16_t>(0, scroll);
        if (local.x() < 0 || local.x() > LIST_W || local.y() < 0)
            return -1;
        int16_t row = static_cast<int16_t>(local.y() / ROW_H);
        if (row >= static_cast<int16_t>(rows.size()))
            return -1;
        return row;
    }

    void UIAuction::do_home_search()
    {
        // 简化：搜索框文字输入未接 Textfield（原生 combo:search 需 IMG 皮肤 + 焦点管理），
        // 这里发一条空关键词搜索包，服务端返回全量在售列表。
        AuctionActionPacket::search(40, 0, "", "").dispatch();
        set_status(u8"已请求首页列表（搜索词简化为空）");
    }

    void UIAuction::do_market_search()
    {
        AuctionActionPacket::search(41, 0, "", "").dispatch();
        set_status(u8"已请求行情列表（搜索词简化为空）");
    }

    // 2026-12-01：模式 50 出售窗口——发 sell_window 包，服务端回 0x3752 独立 sell_list。
    void UIAuction::do_sell_window()
    {
        AuctionActionPacket::sell_window().dispatch();
        set_status(u8"出售窗口：列出我上架中的道具");
        LOG(LOG_INFO, "[AUC] sell_window dispatched");
    }

    // 2026-12-01：模式 21 数量购买——双击行后弹 SoftKey 输数量（复用上架计价同款 SoftKey），
    // 字段序 AuctionPackets.h buy_count: invId + count + unitPrice，严格对齐 handleBuyCount。
    void UIAuction::do_buy_count(int64_t inv_id, int64_t unit_price)
    {
        UI::get().emplace<UISoftKey>(
            [this, inv_id, unit_price](const std::string& entered)
            {
                long long count = 0;
                try { count = std::stoll(entered); } catch (...) { count = 0; }
                if (count <= 0)
                {
                    set_status(u8"数量购买失败：数量无效");
                    return;
                }
                AuctionActionPacket::buy_count(
                    static_cast<int32_t>(inv_id), static_cast<int32_t>(count),
                    static_cast<int64_t>(unit_price)).dispatch();
                set_status(u8"已发送数量购买请求");
                LOG(LOG_INFO, "[AUC] buy_count dispatched invId=" << inv_id << " count=" << count);
            },
            []() {}, u8"输入购买数量", UISoftKey::Mode::TextNoPanel);
    }

    // 2026-12-01：模式 11 重新上架——对下架待领回(status=4)的条目发 relist 包，
    // 服务端按 197 实证做「旧4→0复活 + 新插type9快照」并扣保证金。
    void UIAuction::do_relist(int64_t inv_id)
    {
        AuctionActionPacket::relist(static_cast<int32_t>(inv_id)).dispatch();
        set_status(u8"已发送重新上架请求");
        LOG(LOG_INFO, "[AUC] relist dispatched invId=" << inv_id);
    }

    // 2026-11-30：上架——复用背包选中态 + SoftKey 输入单价，字段序严格对齐
    // AuctionPackets.h:37-52 / 服务端 AuctionHandler.handleList:132-140。
    void UIAuction::do_list_selected()
    {
        auto inv_ui = UI::get().get_element<UIItemInventory>();
        if (!inv_ui)
        {
            set_status(u8"上架失败：背包未打开");
            return;
        }
        const int16_t slot = inv_ui->get_selected_slot();
        const InventoryType::Id tab = inv_ui->get_tab();
        if (slot <= 0 || tab < InventoryType::Id::EQUIP || tab > InventoryType::Id::CASH)
        {
            set_status(u8"上架失败：请先在背包选中一个道具（装备/消耗/设置/其他/现金）");
            return;
        }
        const Inventory& inv = Stage::get().get_player().get_inventory();
        const int32_t item_id = inv.get_item_id(tab, slot);
        const int16_t qty = inv.get_item_count(tab, slot);
        if (item_id <= 0 || qty <= 0)
        {
            set_status(u8"上架失败：选中格为空");
            return;
        }
        UI::get().emplace<UISoftKey>(
            [this, item_id, qty, slot, tab](const std::string& entered)
            {
                long long price = 0;
                try { price = std::stoll(entered); } catch (...) { price = 0; }
                if (price <= 0)
                {
                    set_status(u8"上架失败：价格无效");
                    return;
                }
                AuctionActionPacket::list(
                    0, item_id, static_cast<int32_t>(qty),
                    static_cast<int64_t>(price), 24,
                    static_cast<uint8_t>(tab), slot, 0).dispatch();
                set_status(u8"已发送上架请求");
            },
            []() {}, u8"输入单价", UISoftKey::Mode::TextNoPanel);
    }

    Button::State UIAuction::button_pressed(uint16_t buttonid)
    {
        switch (buttonid)
        {
            case BtExit:
                // 2026-12-01：模式 1 离开拍卖——单机语义仅回成功包；本地 deactivate 保留（原行为不回归）。
                AuctionActionPacket::leave().dispatch();
                deactivate();
                return Button::State::NORMAL;
            case BtSearch:
                if (view == 1) do_market_search();
                else do_home_search();
                return Button::State::NORMAL;
            case BtSell:
                // 2026-12-01：模式 50 出售窗口——切 view 3，发 sell_window(50) 拿在售条目，
                // 同时发 complete_window(51) 拿下架待领回(status=4)条目，合并成「我的出售管理」视图，
                // 使重新上架入口真正有数据可操作（重上架入口在出售窗口 view 内）。
                view = 3;
                scroll = 0;
                do_sell_window();
                AuctionActionPacket::complete_window().dispatch();
                rebuild_rows();
                set_status(u8"出售窗口：出售中 / [单击重新上架] 为下架待领回道具");
                return Button::State::NORMAL;
            case BtMarketPrice:
                view = 1;
                scroll = 0;
                rebuild_rows();
                do_market_search();
                return Button::State::NORMAL;
            case BtComplete:
                view = 2;
                scroll = 0;
                // 2026-12-01：模式 51 完成窗口——主动请求最新完成/历史列表（含下架待领回 status=4 可重新上架）。
                AuctionActionPacket::complete_window().dispatch();
                rebuild_rows();
                set_status(u8"完成列表：点行领取 / 下架道具可重新上架");
                return Button::State::NORMAL;
            case BtSlotUI:
                // 2026-11-30：上架接通——读背包选中道具 + SoftKey 输单价 → 发上架包。
                do_list_selected();
                return Button::State::NORMAL;
            case BtHelp:
                set_status(u8"帮助：点列表购买/领取；Sell/行情/完成切页；Esc 关闭。");
                return Button::State::NORMAL;
        }
        return Button::State::DISABLED;
    }

    Cursor::State UIAuction::send_cursor(bool clicked, Point<int16_t> cursorpos)
    {
        if (clicked)
        {
            int16_t row = row_at(cursorpos);
            if (row >= 0)
            {
                const Row& r = rows[static_cast<size_t>(row)];

                // 2026-12-01 完成/出售视图的即时单击（不涉及时延双击购买）：
                //  · status=4（下架待领回）→ 模式 11 重新上架；
                //  · 其余完成条目 → 领取（30/31）；
                //  · 出售窗口(view3)的在售行 → 无操作（仅供查看，避免误触发购买）。
                if (view == 2 || view == 3)
                {
                    auto& state = UIAuctionState::get();
                    int32_t st = 0;
                    if (view == 2)
                    {
                        for (const auto& e : state.complete_list)
                        {
                            if (e.invId == r.inv_id) { st = e.status; break; }
                        }
                    }
                    if (st == 4)
                    {
                        do_relist(r.inv_id); // 下架待领回：重新上架
                    }
                    else if (view == 2)
                    {
                        AuctionActionPacket::claim(static_cast<int32_t>(r.inv_id), st == 0).dispatch();
                        set_status(u8"已发送领取请求");
                    }
                    return UIElement::send_cursor(clicked, cursorpos);
                }

                // 首页/行情(view 0/1)：单击购买 mode20 的原语义完全保留。
                // 新增双击判定：同一行在 300ms 内第二次点击 → 取消单击，改弹数量输入走 mode21。
                auto now = std::chrono::steady_clock::now();
                bool is_double = pending_click && r.inv_id == pending_inv_id
                    && std::chrono::duration_cast<std::chrono::milliseconds>(now - pending_since).count()
                       <= DOUBLE_CLICK_MS;
                if (is_double)
                {
                    pending_click = false; // 消耗掉挂起的单击：不再发 mode20
                    do_buy_count(r.inv_id, r.meso_or_bid);
                    LOG(LOG_INFO, "[AUC] double-click -> buy_count invId=" << r.inv_id);
                }
                else
                {
                    // 先把上一笔挂起单击兑现（若不同行/超时）——保证「单击购买」不丢失。
                    if (pending_click)
                    {
                        AuctionActionPacket::buy(static_cast<int32_t>(pending_inv_id), pending_price).dispatch();
                        set_status(u8"已发送购买请求");
                    }
                    pending_click = true;
                    pending_inv_id = r.inv_id;
                    pending_price = r.meso_or_bid;
                    pending_since = now;
                }
            }
        }
        return UIElement::send_cursor(clicked, cursorpos);
    }

    void UIAuction::send_scroll(double yoffset)
    {
        scroll += static_cast<int16_t>(yoffset * ROW_H);
        int16_t maxscroll = std::max<int16_t>(
            0,
            static_cast<int16_t>(static_cast<int32_t>(rows.size()) * ROW_H) - (dimension.y() - LIST_Y - 44));
        if (scroll < 0) scroll = 0;
        if (scroll > maxscroll) scroll = maxscroll;
    }

    void UIAuction::send_key(int32_t keycode, bool pressed, bool escape)
    {
        if (pressed && escape)
        {
            // 2026-12-01：Esc 关闭同样发模式 1 离开包（单机语义仅回成功包）；本地关闭保留不回归。
            AuctionActionPacket::leave().dispatch();
            deactivate();
            return;
        }
        if (!pressed)
            return;

        // 搜索框文本输入简化：不接 Textfield，键盘仅保留列表滚动方向键。
        // 原生 combo:search 的文本态需 IMG 皮肤 + 全局焦点管理，本版不伪造。
        // UI.cpp 对未绑定方向键把 GLFW 键码直接当 action 下传，这里只比较
        // KeyAction::Id::UP/DOWN（与 Keyboard.cpp 映射一致），不引入 GLFW 头。
        if (keycode == KeyAction::Id::UP || keycode == KeyAction::Id::DOWN)
            send_scroll(keycode == KeyAction::Id::UP ? -1.0 : 1.0);
    }

    void UIAuction::set_status(const std::string& text)
    {
        status.change_text(text);
    }

    UIElement::Type UIAuction::get_type() const
    {
        return TYPE;
    }
}
