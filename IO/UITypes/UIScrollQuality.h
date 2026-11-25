////////////////////////////////////////////////////////////////////////////////
//  UIScrollQuality — 197 强化卷品质面板
//
//  资源：192 原生壳 UIWindow2.img/EnchantSkill（UI_004.wz，已随 UIWindow2Enh
//        入库），取 backgrnd 作背景；按钮 BtApply/BtClose 优先从资源加载，
//        缺节点则用 AreaButton 降级（通用壳，视觉待精修）。
//  协议：C→S SCROLL_QUALITY_ACTION 0x3794（Net/Packets/ScrollQualityPackets.h）；
//        S→C 由 ScrollQualityState（ScrollQualityState.h）落地，本类只渲染 + 交互。
//  交互：ctor 发 mode0 查列表；点行选中 index；BtApply 发 mode1(scrollIndex,
//        equipSlot=0)；BtClose / Esc 关闭。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"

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
    class UIScrollQuality : public UIElement
    {
    public:
        static constexpr Type TYPE = UIElement::Type::SCROLLQUALITY;
        static constexpr bool FOCUSED = false;
        static constexpr bool TOGGLED = true;

        UIScrollQuality();

        void draw(float inter) const override;
        void send_key(int32_t keycode, bool pressed, bool escape) override;
        Button::State button_pressed(uint16_t buttonid) override;
        Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
        void send_scroll(double yoffset) override;
        UIElement::Type get_type() const override;

        // 状态栏提示（查询结果/操作反馈 code），由交互与 result_seq 回填。
        void set_status(const std::string& text);

    private:
        enum Buttons : uint16_t
        {
            BtApply = 1200,
            BtClose = 1201,
        };

        struct Row
        {
            Text label;         // 序号 / 名字 / 成功率 / 需求痕迹 / 属性（一行文本）
            uint8_t index = 0;  // 对应 ScrollEntry.index，点行选中后作为 scrollIndex 发包
        };

        int16_t scroll = 0;
        int16_t selected_index = -1;   // 当前选中的卷轴 index（-1 未选）
        static constexpr int16_t ROW_H = 30;
        static constexpr int16_t LIST_X = 24;
        static constexpr int16_t LIST_Y = 60;
        static constexpr int16_t LIST_W = 400;

        Sprite background;
        bool has_background = false;
        Text title;
        Text status;
        Text empty_hint;
        Text selected_mark;         // 行首 "*" 选中标记
        std::vector<Row> rows;      // draw 前按 state.list_seq 重建
        uint32_t last_seq = 0;
        uint32_t last_result_seq = 0;

        void rebuild_rows();
        int16_t row_at(Point<int16_t> cursorpos) const;
        void send_query();
        void send_apply();
    };
}
