////////////////////////////////////////////////////////////////////////////////
//  UIMesoMarket — 192 CUIMesoMarketDlg 金币市场窗口（完整移植）
//
//  逻辑权威：192 IDA 反编译实证（HARD-EVIDENCE.md）——
//   · 单例 ms_pInstance（本项目由 UI::emplace<Type::MESOMARKET> 保证单实例）
//   · Buy/Sell 两个 Tab（CMesoMarketTabBuy / CMesoMarketTabSell）
//   · 税率 m_nTaxRateBuy / m_nTaxRateSell
//   · 均价 / 最高价 / 最低价 / 自动买卖价（_CalcPrice / _DrawApplyTaxPrice）
//   · CreateDlgOnCenter(L"UI/UIMesoMarket.img/bidding/backgrnd")
//   · 字符串 /mesomarket /mesomarketbuylist /mesomarketsetting
//
//  资源：live Data/UI/UIMesoMarket.img（真 PNG 源 Data\UIMesoMarket.img，
//       285KB / 53 canvas 全 ARGB4444 真像素，经 orange-wz 跨 key 转 GMS，
//       2026-12-01 probe：backgrnd 610x446 + 53/53 canvas 通过）。
//       节点含 bidding(backgrnd 610x446 / BuyMain/SellMain / button:Buy/Sell/
//       Exit/Start、edit:Point/Count)、afterBidding(Cancel/Collect)、
//       popup_alertBox、Number.0-9。本类直接加载真 canvas 作背景与按钮；
//       万一节点缺失仍走通用壳（程序化文本），不崩、不落 (0,0)。
//
//  协议：C→S MESO_MARKET_ACTION 0x3763（Net/Packets/MesoMarketPackets.h），
//        mode 3 上架 / 21 撤单 / 22 领取(无载荷) / 23 查询订单 / 24 查询 book；
//        S→C BOOK 0x3763 / RESULT 0x3764 / ORDERS 0x3765 由 UIMesoMarketState
//        落地（字段序对齐服务端 MesoMarketPacket.java）。语义：枫币↔点券交易所，
//        Buy/Sell 是买/卖点券，非物品上架。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"

#include "../../Data/ItemData.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"

#include <cstdint>
#include <string>
#include <vector>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
    class UIMesoMarket : public UIElement
    {
    public:
        static constexpr Type TYPE = UIElement::Type::MESOMARKET;
        static constexpr bool FOCUSED = false;
        static constexpr bool TOGGLED = true;

        UIMesoMarket();

        void draw(float inter) const override;
        void send_key(int32_t keycode, bool pressed, bool escape) override;
        Button::State button_pressed(uint16_t buttonid) override;
        Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
        void send_scroll(double yoffset) override;
        UIElement::Type get_type() const override;

        // 状态栏提示（成功/失败/异常码），由 handler 的 result 回填。
        void set_status(const std::string& text);

    private:
        enum Buttons : uint16_t
        {
            BtExit = 1100,      // 对齐资源 button:Exit id=1000（加 100 偏移避让系统按钮）
            BtBuy = 1101,       // 资源 button:Buy id=1010
            BtSell = 1102,      // 资源 button:Sell id=1011
            BtStart = 1103,     // 资源 button:Start（上架/确认）
            BtCancel = 1104,    // afterBidding/button:Cancel（撤单）
            BtCollect = 1105,   // afterBidding/button:Collect（领取）
            BtQueryOrder = 1106,// mode 23 查询我的订单
            BtQueryBook = 1107, // mode 24 查询盘口
        };

        // 192 双 Tab：0=Buy（买单簿），1=Sell（卖单簿）。
        // 192 CMesoMarketTabBuy / CMesoMarketTabSell 的 UI 语义。
        enum class Tab : uint8_t { Buy = 0, Sell = 1 };

        struct Row
        {
            Text price;
            Text detail;
            int64_t order_id = 0;
            int64_t price_v = 0;
        };

        Tab tab = Tab::Buy;
        bool show_orders = false;    // true=我的挂单视图（ORDERS），false=盘口档位视图（BOOK）
        int16_t scroll = 0;
        int16_t selected_row = -1;   // send_cursor 记住的点选行；撤单取该行 order_id

        // 192 价格/数量输入（edit:Point / edit:Count）。
        // 资源 canvas 无像素，采用程序化输入面板 + SoftKey 弹窗。
        int64_t input_price = 0;
        int64_t input_count = 1;

        Sprite background;
        bool has_background = false;
        Text title;
        Text status;
        Text quotes;        // 均价/最高/最低/自动价/税率摘要
        Text empty_hint;
        std::vector<Row> rows;
        uint32_t last_seq = 0;

        void rebuild_rows();
        int16_t row_at(Point<int16_t> cursorpos) const;
        void do_tab(Tab t);
        void do_start();       // mode 3 上架（按当前 tab 决定买/卖）
        void do_cancel();      // mode 21 撤单（选中行 order_id）
        void do_collect();     // mode 22 领取（选中行 order_id）
        void do_query_order(); // mode 23
        void do_query_book();  // mode 24
        void input_number(bool is_price); // SoftKey 输入价格/数量
    };
}
