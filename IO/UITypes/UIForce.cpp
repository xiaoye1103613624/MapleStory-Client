////////////////////////////////////////////////////////////////////////////////
//  UIForce.cpp — 197 TMS280 神秘之力 / 奥术之力面板
//
//  视觉：本项目通用壳风格，两块面板文字/按钮坐标为通用壳占位（非像素级对齐），
//        视觉待精修；未做真机联调，仅保证编译与资源缺件降级可操作。
//  资源：神秘之力取 UIArcaneForce.img/ArcEquip，奥术之力取
//        UIAuthenticForce.img/AutEquip 的 backgrnd 作背景；
//        按钮从对应根下 BtClose / BtUpgradeArcane / BtUpgradeAuthentic 加载，
//        缺节点则不创建原生按钮 + diag_once，改用通用壳 MapleButton
//        （Basic.img::BtOK / close_btn）定位，注明通用壳。
//  数据：UIForceState 单例由 0x3781 handler 落地；draw 前比对 seq 重建文本行。
//        per-slot：每个已装备符文一行「符文名 Lv.X (Exp Y/Z) 消耗 N 金币」，
//        名字从 String/Eqp.img（force-assets 导入）读；无符文显示提示。
//  交互：BtClose 关窗；升级钮对选中行发装备级 action（mode1 ARC / mode2 AUT，带
//        dst+itemId 12B，服务端 12B 分支走装备级、4B 旧包走角色级兼容）；点击行选中；
//        Esc 关窗。查询(mode0)仅在打开时按约定由入口发包。
//  Exp 上限 Z：服务端 0x3781 摘要只下发 exp 当前值，未下发 needExp；本文件按 PLAN
//        附录C 权威公式本地算（ARC l²+11 / AUT 9l²+20l），满级显示 MAX，非拍脑袋。
////////////////////////////////////////////////////////////////////////////////
#include "UIForce.h"
#include "UIForceState.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../../Net/Packets/ForcePackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"

#include <algorithm>
#include <string>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
    namespace
    {
        // 通用壳默认尺寸：资源缺失时仍能显示文字 + 按钮，可操作。
        constexpr int16_t DEFAULT_W = 320;
        constexpr int16_t DEFAULT_H = 220;
        // 奥术面板在通用壳下叠在神秘面板下方的偏移。
        constexpr int16_t DEFAULT_AUT_OFFSET_Y = 110;

        // 升级 EXP 门槛（PLAN 附录C 权威公式；level 为当前等级，升下一级所需）。
        // ARC: l²+11（PLAN §1.4.1 单参版，handler 实际用此版）；AUT: 9l²+20l（附录C :548）。
        int32_t exp_need(int32_t lv, bool arcane)
        {
            if (lv <= 0)
                lv = 1;
            int64_t need = arcane
                ? static_cast<int64_t>(lv) * lv + 11
                : 9LL * lv * lv + 20LL * lv;
            if (need > INT32_MAX)
                need = INT32_MAX;
            return static_cast<int32_t>(need);
        }
    }

    UIForce::UIForce()
        : title(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, u8"神秘 / 奥术之力"),
          status(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
                 u8"点击符文行选中 · 升级按钮发包 · Esc 关闭")
    {
        dimension = Point<int16_t>(DEFAULT_W, DEFAULT_H);

#ifdef USE_NX
        // 197 TMS280 资源已由 lead 导入 live Data/UI/UIArcaneForce.img（ArcEquip）
        // 与 UIAuthenticForce.img（AutEquip），均经转 key + resource-probe 验证。
        nl::node arc_root = nl::nx::UI["UIArcaneForce.img"];
        nl::node aut_root = nl::nx::UI["UIAuthenticForce.img"];
        nl::node arc = arc_root ? arc_root["ArcEquip"] : nl::node();
        nl::node aut = aut_root ? aut_root["AutEquip"] : nl::node();

        if (arc)
        {
            if (arc["backgrnd"])
            {
                arc_bg = arc["backgrnd"];
                has_arc_bg = true;
                dimension = arc_bg.get_dimensions();
            }
        }
        else
        {
            UiAssetResolve::diag_once("force.no_arc_img",
                "UIArcaneForce.img/ArcEquip missing; using generic shell");
        }

        if (aut)
        {
            if (aut["backgrnd"])
            {
                aut_bg = aut["backgrnd"];
                has_aut_bg = true;
                // 奥术面板叠在神秘面板下方；神秘背景缺失时用通用壳偏移兜底。
                aut_offset_y = has_arc_bg
                    ? arc_bg.get_dimensions().y()
                    : DEFAULT_AUT_OFFSET_Y;
            }
        }
        else
        {
            UiAssetResolve::diag_once("force.no_aut_img",
                "UIAuthenticForce.img/AutEquip missing; using generic shell");
        }

        // 通用壳关闭钮：优先面板自带 BtClose，缺则复用 close_btn。
        bool has_close = false;
        if (arc)
            has_close = try_maple_btn(buttons, BtClose, arc["BtClose"],
                                      Point<int16_t>(dimension.x() - 21, 6), "force BtClose");
        if (!has_close)
        {
            nl::node close = UiAssetResolve::close_btn();
            if (close)
            {
                buttons[BtClose] = std::make_unique<MapleButton>(
                    close, Point<int16_t>(dimension.x() - 21, 6));
                UiAssetResolve::diag_once("force.BtClose.generic",
                    "using generic close_btn shell for force BtClose");
            }
        }

        // 升级钮：优先面板自带按钮；缺节点则通用壳 Basic.img::BtOK 定位（注明通用壳）。
        nl::node basic = nl::nx::UI["Basic.img"];
        bool has_arc_up = false;
        bool has_aut_up = false;
        if (arc)
            has_arc_up = try_maple_btn(buttons, BtUpgradeArcane, arc["BtUpgradeArcane"],
                                       Point<int16_t>(16, 48), "force BtUpgradeArcane");
        if (aut)
            has_aut_up = try_maple_btn(buttons, BtUpgradeAuthentic, aut["BtUpgradeAuthentic"],
                                       Point<int16_t>(16, 48 + aut_offset_y), "force BtUpgradeAuthentic");
        if (!has_arc_up && basic && basic["BtOK"])
        {
            buttons[BtUpgradeArcane] = std::make_unique<MapleButton>(
                basic["BtOK"], Point<int16_t>(16, 48));
            UiAssetResolve::diag_once("force.BtUpgradeArcane.generic",
                "using generic Basic.img::BtOK shell for BtUpgradeArcane");
        }
        if (!has_aut_up && basic && basic["BtOK"])
        {
            buttons[BtUpgradeAuthentic] = std::make_unique<MapleButton>(
                basic["BtOK"], Point<int16_t>(16, 48 + aut_offset_y));
            UiAssetResolve::diag_once("force.BtUpgradeAuthentic.generic",
                "using generic Basic.img::BtOK shell for BtUpgradeAuthentic");
        }
#else
        (void)DEFAULT_AUT_OFFSET_Y;
#endif

        layout_policy = LayoutPolicy::Center;
        center_on_screen();

        // 打开即查询一次（mode0）：服务端回 0x3781 填充两力数值、等级与装备级摘要。
        ForceActionPacket::query().dispatch();
        last_seq = 0;

        // 先建一次文本，避免首帧空行。
        rebuild_text();
    }

    std::string UIForce::rune_name(int32_t item_id)
    {
#ifdef USE_NX
        if (item_id > 0)
        {
            const char* folder = is_arcane(item_id) ? "ArcaneForce" : "AuthenticForce";
            nl::node n = nl::nx::String["Eqp.img"]["Eqp"][folder][std::to_string(item_id)]["name"];
            if (n)
            {
                const std::string s = n.get_string();
                if (!s.empty())
                    return s;
            }
        }
#endif
        // 无名回退道具号文本（force-assets 未导入或旧包），不崩。
        return u8"符文#" + std::to_string(item_id);
    }

    bool UIForce::is_arcane(int32_t item_id)
    {
        return item_id / 1000 == 1712;
    }

    bool UIForce::is_authentic(int32_t item_id)
    {
        // 197 isAuthenticForce 只认 1713；按 282 补 1714（豪華真實符文，PLAN §1.2/R1）。
        int32_t family = item_id / 1000;
        return family == 1713 || family == 1714;
    }

    void UIForce::rebuild_text()
    {
        const auto& st = UIForceState::get();
        const auto& equips = st.equip_data;

        if (equips.empty())
        {
            // 无符文（旧 16/24B 包或服务端无装备符文）：单行提示，不崩。
            slot_texts[0].change_text(u8"未装备符文（神秘/奥术）");
            for (size_t i = 1; i < MAX_SLOT_LINES; ++i)
                slot_texts[i].change_text("");
            selected_line = 0;
            selected_dst = 0;
            selected_itemId = 0;
        }
        else
        {
            // 逐槽一行：符文名 Lv.X (Exp Y/Z) 消耗 N 金币。超出容量截断，不越界。
            size_t lines = std::min(equips.size(), MAX_SLOT_LINES);
            for (size_t i = 0; i < lines; ++i)
            {
                const auto& e = equips[i];
                bool arcane = is_arcane(e.itemId);
                int32_t need = exp_need(e.lv, arcane);
                std::string z = (e.lv >= (arcane ? 20 : 11))
                    ? std::string(u8"MAX")
                    : std::to_string(need);
                int64_t meso = e.needMeso < 0 ? 0 : e.needMeso; // 防御溢出错包：负数钳 0
                slot_texts[i].change_text(
                    rune_name(e.itemId)
                    + u8" Lv." + std::to_string(e.lv)
                    + u8" (Exp " + std::to_string(e.exp) + "/" + z + u8")"
                    + u8" 消耗 " + std::to_string(meso) + u8" 金币");
            }
            for (size_t i = lines; i < MAX_SLOT_LINES; ++i)
                slot_texts[i].change_text("");

            // 选中行钳制在有效范围内，并同步 dst/itemId 供升级按钮发包。
            if (selected_line >= lines)
                selected_line = 0;
            selected_dst = equips[selected_line].slotBodypart;
            selected_itemId = equips[selected_line].itemId;
        }

        last_seq = st.seq;
    }

    void UIForce::draw(float inter) const
    {
        if (has_arc_bg)
            arc_bg.draw(position, inter);
        if (has_aut_bg)
            aut_bg.draw(position + Point<int16_t>(0, aut_offset_y), inter);

        title.draw(position + Point<int16_t>(dimension.x() / 2, 8));
        status.draw(position + Point<int16_t>(12, dimension.y() - 20));

        // const 路径：与 UIAuction/UIVMatrix::draw 同口径，本线程绘制局部可控。
        auto& self = const_cast<UIForce&>(*this);
        if (UIForceState::get().seq != last_seq)
            self.rebuild_text();

        for (size_t i = 0; i < MAX_SLOT_LINES; ++i)
        {
            int16_t y = static_cast<int16_t>(48 + i * SLOT_LINE_STEP);
            slot_texts[i].draw(position + Point<int16_t>(16, y));
        }

        UIElement::draw_buttons(inter);
    }

    Cursor::State UIForce::send_cursor(bool pressed, Point<int16_t> cursorpos)
    {
        // 点击文字行选中（用于升级按钮定位到具体装备槽）；按钮/其它交互交回基类。
        if (pressed)
        {
            // Point 无 operator-（Template/Point.h），手动算局部坐标。
            int16_t lx = static_cast<int16_t>(cursorpos.x() - position.x());
            int16_t ly = static_cast<int16_t>(cursorpos.y() - position.y());
            for (size_t i = 0; i < MAX_SLOT_LINES; ++i)
            {
                int16_t y0 = static_cast<int16_t>(48 + i * SLOT_LINE_STEP);
                if (lx >= 16 && lx <= dimension.x() - 16
                    && ly >= y0 && ly < y0 + SLOT_LINE_STEP)
                {
                    const auto& equips = UIForceState::get().equip_data;
                    if (i < equips.size())
                    {
                        selected_line = i;
                        selected_dst = equips[i].slotBodypart;
                        selected_itemId = equips[i].itemId;
                        set_status(u8"已选中第 " + std::to_string(i + 1)
                                   + u8" 行：" + rune_name(equips[i].itemId));
                    }
                    break;
                }
            }
        }
        return UIElement::send_cursor(pressed, cursorpos);
    }

    Button::State UIForce::button_pressed(uint16_t buttonid)
    {
        switch (buttonid)
        {
            case BtClose:
                deactivate();
                return Button::State::NORMAL;
            case BtUpgradeArcane:
            case BtUpgradeAuthentic:
            {
                // 装备级升级：按选中行发 mode1/mode2 带 dst+itemId（12B）。
                bool want_arcane = (buttonid == BtUpgradeArcane);
                if (selected_itemId == 0 || selected_dst == 0)
                {
                    set_status(u8"未选中符文，无法升级");
                    return Button::State::NORMAL;
                }
                bool actually_arcane = is_arcane(selected_itemId);
                if (want_arcane != actually_arcane)
                {
                    set_status(u8"选中符文与按钮系统不符，请选对应行");
                    return Button::State::NORMAL;
                }
                if (want_arcane)
                {
                    ForceActionPacket::upgradeArcaneEquip(selected_dst, selected_itemId).dispatch();
                    set_status(u8"已发送 ARC 装备级升级请求（mode=1, dst+itemId）");
                }
                else
                {
                    ForceActionPacket::upgradeAuthenticEquip(selected_dst, selected_itemId).dispatch();
                    set_status(u8"已发送 AUT 装备级升级请求（mode=2, dst+itemId）");
                }
                return Button::State::NORMAL;
            }
        }
        return Button::State::DISABLED;
    }

    void UIForce::send_key(int32_t keycode, bool pressed, bool escape)
    {
        (void)keycode;
        // 本窗只处理 Esc 关闭；不消费其它按键。
        if (pressed && escape)
            deactivate();
    }

    void UIForce::set_status(const std::string& text)
    {
        status.change_text(text);
    }

    UIElement::Type UIForce::get_type() const
    {
        return TYPE;
    }
}
