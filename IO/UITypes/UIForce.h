////////////////////////////////////////////////////////////////////////////////
//  UIForce — 197 TMS280 神秘之力 / 奥术之力客户端 UI
//
//  资源：nl::nx::UI["UIArcaneForce.img"]["ArcEquip"]（神秘之力面板）
//        nl::nx::UI["UIAuthenticForce.img"]["AutEquip"]（奥术之力面板）
//        两块背景 + 四态按钮由 MapleButton 读取；判空降级 + diag_once，
//        缺件则用通用壳按钮（Basic.img::BtOK / close_btn）保证可操作。
//  协议：C→S FORCE_ACTION 0x3780（Net/Packets/ForcePackets.h，装备级 action）；
//        S→C FORCE_INFO 0x3781 由 UIForceState 落地，本类只渲染 + 交互。
//  显示：2026-12-02 PLAN-FULL-FORCE §4 —— 每个已装备符文一行：
//        「符文名 Lv.X (Exp Y/Z) 消耗 N 金币」；无符文则提示。名字从
//        String/Eqp.img/Eqp/{ArcaneForce|AuthenticForce}/{itemId}/name 读取（force-assets 导入）。
//  视觉：本项目通用壳风格（注明待精修），坐标非像素级对齐，未真机联调。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"

#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"

#include <array>
#include <cstdint>
#include <string>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
    class UIForce : public UIElement
    {
    public:
        static constexpr Type TYPE = UIElement::Type::FORCE;
        static constexpr bool FOCUSED = false;
        static constexpr bool TOGGLED = true;

        UIForce();

        void draw(float inter) const override;
        Cursor::State send_cursor(bool pressed, Point<int16_t> cursorpos) override;
        void send_key(int32_t keycode, bool pressed, bool escape) override;
        Button::State button_pressed(uint16_t buttonid) override;
        UIElement::Type get_type() const override;

        // 状态栏提示（发包反馈），由交互回填。
        void set_status(const std::string& text);

    private:
        enum Buttons : uint16_t
        {
            BtClose = 1400,
            BtUpgradeArcane = 1401,   // 升级选中 ARC 符文（mode=1 带 dst+itemId）
            BtUpgradeAuthentic = 1402 // 升级选中 AUT 符文（mode=2 带 dst+itemId）
        };

        // per-slot 显示容量：ARC 6 槽 + AUT 4 槽 = 10 行（超出的截断，不崩）。
        static constexpr size_t MAX_SLOT_LINES = 10;
        static constexpr int16_t SLOT_LINE_STEP = 16; // 每行 y 间隔（通用壳占位，非像素级）

        Sprite arc_bg;
        Sprite aut_bg;
        bool has_arc_bg = false;
        bool has_aut_bg = false;
        int16_t aut_offset_y = 0;     // 奥术面板相对 position 的 y 偏移

        Text title;
        std::array<Text, MAX_SLOT_LINES> slot_texts; // 每槽一行：符文名 Lv/Exp/消耗
        Text status;
        uint32_t last_seq = 0;        // 上次重建文本对应的 UIForceState.seq
        size_t selected_line = 0;     // 当前选中行（升级按钮作用于此行），默认首行
        int32_t selected_dst = 0;     // 选中槽 wire bodypart
        int32_t selected_itemId = 0;  // 选中符文 itemId（0=无，升级按钮不发包）

        void rebuild_text();

        // 从 String/Eqp.img 读符文名（force-assets 导入的 15 道具节点）；缺名回退道具号文本。
        static std::string rune_name(int32_t item_id);
        // 段位判定：1712xxx=ARC，1713xxx/1714xxx=AUT（197 isAuthenticForce 不识别 1714，按 282 补）。
        static bool is_arcane(int32_t item_id);
        static bool is_authentic(int32_t item_id);
    };
}
