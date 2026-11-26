////////////////////////////////////////////////////////////////////////////////
//  UIInheritance — 装备继承（传承卷轴 2538000）窗口
//
//  2026-11-26 依据：192 原生资源 UI_004.wz / UIWindow3.img/Inheritance
//  （子节点 backgrnd/backgrnd2/backgrnd3/Bt_X/CheckBox0/Complete/Notice/backgrndcn）。
//  orange-wz MCP 实测 live 客户端 Data/UI 根无 UIWindow3.img/Inheritance，
//  故 ctor 判空降级通用壳（SoftKey + AreaButton），绝不崩。
//
//  协议：C→S INHERIT_ACTION 0x3797（Net/Packets/InheritPackets.h）；
//        S→C INHERIT_RESULT 0x3798 由 Net/Handlers/InheritHandlers.cpp 落地。
//
//  交互（选稳的方案：拖放为主 + SoftKey 兜底，均不引入 Textfield）：
//   · 从 EQUIP 背包拖两件装备进窗口：第一件=源(src)，第二件=目标(dec)；
//     同槽重复拖入视为覆盖当前待填位，防止误选。
//   · SoftKey '1'/'2'：从 UIItemInventory 当前选中的 EQUIP 槽取 src/dec
//     （参考 UIEnhance.cpp:365 的 E 键实现）。Enter=确认，Esc/Close=关窗。
//   · Bt_X/BtClose → 关窗；Complete → src/dec 均已选时发
//     InheritActionPacket::execute(scrollSlot, srcSlot, decSlot)。
//////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"

#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"

#include <cstdint>
#include <string>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
    class UIInheritance : public UIElement
    {
    public:
        static constexpr Type TYPE = UIElement::Type::INHERITANCE;
        static constexpr bool FOCUSED = false;
        static constexpr bool TOGGLED = true;

        // scrollSlot：双击 USE 背包 2538000 时其所在槽，execute 时回传服务端。
        explicit UIInheritance(int32_t scroll_slot);

        void draw(float inter) const override;
        void send_key(int32_t keycode, bool pressed, bool escape) override;
        bool send_icon(const Icon& icon, Point<int16_t> cursorpos) override;
        Button::State button_pressed(uint16_t buttonid) override;
        UIElement::Type get_type() const override;

        void set_status(const std::string& text);

    private:
        enum Buttons : uint16_t
        {
            BtComplete = 1300,
            BtClose = 1301,
        };

        int32_t scroll_slot = 0;    // 卷轴槽（USE 背包）
        int32_t scroll_itemid = 0;  // 2538000（用于取名字展示）
        int32_t src_slot = 0;       // 源装备 EQUIP 槽（成功后服务端 remove）
        int32_t dec_slot = 0;       // 目标装备 EQUIP 槽

        Sprite background;          // 192 原生 backgrnd（缺则空）
        bool has_background = false;
        Texture src_icon;
        Texture dec_icon;
        Text title;
        Text status;
        Text scroll_line;
        Text src_line;
        Text dec_line;
        Text notice;                // Notice 节点文案（缺则用通用提示）

        void refresh_lines();
        void try_select(bool src);  // SoftKey：从 UIItemInventory 选中 EQUIP 槽
        void send_execute();
    };
}
