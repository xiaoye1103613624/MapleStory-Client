////////////////////////////////////////////////////////////////////////////////
//  UIScrollQuality.cpp — 197 强化卷品质面板
//
//  资源：优先 nl::nx::UI["UIWindow2.img"]["EnchantSkill"] 的 backgrnd；缺节点用
//        通用壳默认尺寸 + diag_once，不静默落 (0,0)。BtApply/BtClose 从资源
//        BtApply/BtClose 节点加载；缺件走 AreaButton 隐形按钮（视觉待精修）。
//  数据：ScrollQualityState 单例由 2 个 S→C handler 落地；draw 前比对 list_seq
//        重建文本行，比对 result_seq 回填反馈提示。
//  交互：点行选中 index（高亮行文本）；BtApply 发 mode1(scrollIndex, equipSlot=0)；
//        BtClose / Esc 关闭；方向键滚动（简化，不接 Textfield/装备槽拖拽）。
////////////////////////////////////////////////////////////////////////////////
#include "UIScrollQuality.h"
#include "ScrollQualityState.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../Components/AreaButton.h"
#include "../../Net/Packets/ScrollQualityPackets.h"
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
        // 通用壳默认尺寸：资源缺失时仍能显示列表 + 按钮，可操作。
        constexpr int16_t DEFAULT_W = 440;
        constexpr int16_t DEFAULT_H = 480;

        // 7 种结果码文案（0成功/1概率失败降星/2无装备/3越界/4痕迹不足/5无槽/6非法/7异常）。
        const char* result_text(int32_t code)
        {
            switch (code)
            {
                case 0: return u8"应用成功";
                case 1: return u8"概率失败，装备降星";
                case 2: return u8"无装备";
                case 3: return u8"卷轴越界";
                case 4: return u8"痕迹不足";
                case 5: return u8"无可用凹槽";
                case 6: return u8"非法请求";
                case 7: return u8"服务端异常";
                default: return u8"未知结果";
            }
        }
    }

    UIScrollQuality::UIScrollQuality()
        : title(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, u8"强化卷品质"),
          status(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
                 u8"点行选中 · BtApply 应用 · BtClose/Esc 关闭"),
          empty_hint(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, u8"暂无品质卷列表"),
          selected_mark(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW, "*")
    {
        dimension = Point<int16_t>(DEFAULT_W, DEFAULT_H);

#ifdef USE_NX
        // 192 原生壳 EnchantSkill 在 UIWindow2.img（UI_004.wz）下，随 UIWindow2Enh
        // 入库；按 lead 提供的路径索引并判空优雅降级。
        nl::node root = nl::nx::UI["UIWindow2.img"]["EnchantSkill"];
        if (root)
        {
            nl::node panel = root["backgrnd"];
            if (panel)
            {
                background = panel;
                has_background = true;
                dimension = background.get_dimensions();
            }

            // 原生按钮名沿用 BtApply/BtClose；try_maple_btn 内部判空 + diag_once。
            if (!try_maple_btn(buttons, BtApply, root["BtApply"],
                               Point<int16_t>(dimension.x() - 100, dimension.y() - 48),
                               "scrollquality BtApply"))
            {
                buttons[BtApply] = std::make_unique<AreaButton>(
                    Point<int16_t>(dimension.x() - 100, dimension.y() - 48), Point<int16_t>(88, 32));
            }
            if (!try_maple_btn(buttons, BtClose, root["BtClose"],
                               Point<int16_t>(dimension.x() - 40, 8),
                               "scrollquality BtClose"))
            {
                buttons[BtClose] = std::make_unique<AreaButton>(
                    Point<int16_t>(dimension.x() - 40, 8), Point<int16_t>(32, 28));
            }
        }
        else
        {
            UiAssetResolve::diag_once("scrollquality.no_img",
                                      "UIWindow2.img/EnchantSkill missing; using generic shell");
            // 资源缺失时仍创建隐形按钮，保证功能可达（通用壳交互不依赖美术）。
            buttons[BtApply] = std::make_unique<AreaButton>(
                Point<int16_t>(dimension.x() - 100, dimension.y() - 48), Point<int16_t>(88, 32));
            buttons[BtClose] = std::make_unique<AreaButton>(
                Point<int16_t>(dimension.x() - 40, 8), Point<int16_t>(32, 28));
        }
#endif
        // 非 USE_NX 构建下也要有可点按钮，避免空壳。
        if (buttons.find(BtApply) == buttons.end())
            buttons[BtApply] = std::make_unique<AreaButton>(
                Point<int16_t>(dimension.x() - 100, dimension.y() - 48), Point<int16_t>(88, 32));
        if (buttons.find(BtClose) == buttons.end())
            buttons[BtClose] = std::make_unique<AreaButton>(
                Point<int16_t>(dimension.x() - 40, 8), Point<int16_t>(32, 28));

        layout_policy = LayoutPolicy::Center;
        center_on_screen();

        // 进入即查列表：mode0(equipSlot=0)，服务端回 0x3795。
        send_query();
        last_seq = 0;
        last_result_seq = ScrollQualityState::get().result_seq;
    }

    void UIScrollQuality::send_query()
    {
        ScrollQualityActionPacket::query(0).dispatch();
    }

    void UIScrollQuality::send_apply()
    {
        if (selected_index < 0)
        {
            set_status(u8"请先点选一行卷轴");
            return;
        }
        // 需求指定：mode1(scrollIndex, equipSlot=0)。
        ScrollQualityActionPacket::apply(selected_index, 0).dispatch();
        set_status(u8"已发送应用请求，等待服务端结果");
        LOG(LOG_DEBUG, "[DBG-SQ] apply index=" << selected_index);
    }

    void UIScrollQuality::rebuild_rows()
    {
        rows.clear();
        scroll = 0;

        const auto& state = ScrollQualityState::get();
        for (const auto& e : state.list)
        {
            Row r;
            r.index = e.index;
            // 属性值简化：values 拼成 "v1,v2,..."（mask 原样展示十进制）。
            std::string values;
            for (size_t i = 0; i < e.values.size(); ++i)
            {
                if (i) values += ",";
                values += std::to_string(e.values[i]);
            }
            std::string text = "[" + std::to_string(static_cast<int>(e.index)) + "] "
                + e.name + u8"  成功"
                + std::to_string(e.successRate) + u8"%  需求"
                + std::to_string(e.need) + u8"  属性(" + values + ")";
            r.label = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, text);
            rows.push_back(std::move(r));
        }
        last_seq = state.list_seq;
    }

    void UIScrollQuality::draw(float inter) const
    {
        if (has_background)
            background.draw(position, inter);

        title.draw(position + Point<int16_t>(dimension.x() / 2, 8));
        status.draw(position + Point<int16_t>(12, dimension.y() - 28));

        auto& self = const_cast<UIScrollQuality&>(*this);
        const auto& state = ScrollQualityState::get();
        if (state.list_seq != last_seq)
            self.rebuild_rows();
        if (state.result_seq != last_result_seq)
        {
            self.last_result_seq = state.result_seq;
            self.set_status(result_text(state.last_code));
        }

        if (rows.empty())
        {
            empty_hint.draw(position + Point<int16_t>(LIST_X + LIST_W / 2, LIST_Y + 40));
        }
        else
        {
            const int16_t first = static_cast<int16_t>(scroll / ROW_H);
            const int16_t visible = static_cast<int16_t>(
                (dimension.y() - LIST_Y - 48) / ROW_H);
            for (int16_t i = first; i < first + visible && i < static_cast<int16_t>(rows.size()); ++i)
            {
                const Row& r = rows[static_cast<size_t>(i)];
                const Point<int16_t> base = position
                    + Point<int16_t>(LIST_X, LIST_Y + i * ROW_H - scroll);
                r.label.draw(base + Point<int16_t>(0, 2));
                // 选中态：在行首画一个 "*" 标记（Text 不便逐帧换色重建，状态栏也同步显示选中序号）。
                if (r.index == self.selected_index)
                    self.selected_mark.draw(base + Point<int16_t>(-12, 2));
            }
        }
        UIElement::draw(inter);
    }

    int16_t UIScrollQuality::row_at(Point<int16_t> cursorpos) const
    {
        const Point<int16_t> local = cursorpos - position
            - Point<int16_t>(LIST_X, LIST_Y) + Point<int16_t>(0, scroll);
        if (local.x() < 0 || local.x() > LIST_W || local.y() < 0)
            return -1;
        const int16_t row = static_cast<int16_t>(local.y() / ROW_H);
        if (row >= static_cast<int16_t>(rows.size()))
            return -1;
        return row;
    }

    Button::State UIScrollQuality::button_pressed(uint16_t buttonid)
    {
        switch (buttonid)
        {
            case BtApply:
                send_apply();
                return Button::State::NORMAL;
            case BtClose:
                deactivate();
                return Button::State::NORMAL;
        }
        return Button::State::DISABLED;
    }

    Cursor::State UIScrollQuality::send_cursor(bool clicked, Point<int16_t> cursorpos)
    {
        if (clicked)
        {
            const int16_t row = row_at(cursorpos);
            if (row >= 0)
            {
                selected_index = rows[static_cast<size_t>(row)].index;
                set_status(u8"已选中序号 " + std::to_string(static_cast<int>(selected_index)));
                LOG(LOG_DEBUG, "[DBG-SQ] select row=" << row << " index=" << selected_index);
            }
        }
        return UIElement::send_cursor(clicked, cursorpos);
    }

    void UIScrollQuality::send_scroll(double yoffset)
    {
        scroll += static_cast<int16_t>(yoffset * ROW_H);
        const int16_t maxscroll = std::max<int16_t>(
            0,
            static_cast<int16_t>(static_cast<int32_t>(rows.size()) * ROW_H)
                - (dimension.y() - LIST_Y - 48));
        if (scroll < 0) scroll = 0;
        if (scroll > maxscroll) scroll = maxscroll;
    }

    void UIScrollQuality::send_key(int32_t keycode, bool pressed, bool escape)
    {
        if (pressed && escape)
        {
            deactivate();
            return;
        }
        (void)keycode; // 其余按键不消费（方向键滚动由 UI 层 send_scroll 处理）。
    }

    void UIScrollQuality::set_status(const std::string& text)
    {
        status.change_text(text);
    }

    UIElement::Type UIScrollQuality::get_type() const
    {
        return TYPE;
    }
}
