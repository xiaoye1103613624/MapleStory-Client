////////////////////////////////////////////////////////////////////////////////
//  UIInheritance.cpp — 装备继承（传承卷轴 2538000）窗口
//
//  资源：优先 nl::nx::UI["UIWindow3.img"]["Inheritance"]（192 UI_004.wz）；
//  orange-wz MCP 2026-11-26 实测 live Data/UI 根无此节点，故降级通用壳
//  （默认尺寸 + AreaButton + diag_once），不静默落 (0,0)、绝不崩。
//  Bt_X/BtClose 与 Complete 按钮从资源加载，缺节点则 AreaButton 隐形按钮。
//
//  数据：src/dec 两件装备从 EQUIP 背包拖入（send_icon），或 SoftKey '1'/'2'
//  从 UIItemInventory 选中 EQUIP 槽（UIEnhance.cpp:365 E 键同款做法）。
//  发包：Complete → InheritActionPacket::execute(scrollSlot, srcSlot, decSlot)。
//////////////////////////////////////////////////////////////////////////////
#include "UIInheritance.h"

#include "UIItemInventory.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../Components/AreaButton.h"
#include "../../Gameplay/Stage.h"
#include "../../Character/Inventory/InventoryType.h"
#include "../../Data/ItemData.h"
#include "../../Net/Packets/InheritPackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
    namespace
    {
        // 传承卷轴 id（192 原生：2538000「额外属性传承卷轴」，live String/Consume.img 有名字）。
        constexpr int32_t INHERIT_SCROLL_ID = 2538000;

        // 通用壳默认尺寸：资源缺失时仍能选槽 + 发包。
        constexpr int16_t DEFAULT_W = 360;
        constexpr int16_t DEFAULT_H = 260;

        // 返回槽位展示串（无悬垂指针：直接返回 std::string 值）。
        std::string slot_text(int32_t slot)
        {
            return slot > 0 ? std::to_string(slot) : std::string("-");
        }
    }

    UIInheritance::UIInheritance(int32_t scroll_slot)
        : scroll_slot(scroll_slot),
          title(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, u8"装备继承"),
          status(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR,
                 u8"拖入两件装备 或 数字键1/2选槽 · Enter继承 · Esc关闭"),
          scroll_line(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, ""),
          src_line(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW, ""),
          dec_line(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW, ""),
          notice(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
    {
        dimension = Point<int16_t>(DEFAULT_W, DEFAULT_H);

#ifdef USE_NX
        // 192 分卷 UI_004.wz：原生壳 UIWindow3.img/Inheritance。
        // live 客户端 UI 根缺此节点（orange-wz MCP 2026-11-26 取证），判空降级通用壳。
        nl::node root = nl::nx::UI["UIWindow3.img"]["Inheritance"];
        if (root)
        {
            nl::node bg = root["backgrnd"];
            if (bg)
            {
                background = bg;
                has_background = true;
                dimension = background.get_dimensions();
            }
            // 原生按钮名 Bt_X(关闭) / Complete(执行)；缺件走 AreaButton 降级。
            if (!try_maple_btn(buttons, BtClose, root["Bt_X"],
                               Point<int16_t>(dimension.x() - 24, 6), "inherit Bt_X"))
            {
                buttons[BtClose] = std::make_unique<AreaButton>(
                    Point<int16_t>(dimension.x() - 24, 6), Point<int16_t>(20, 20));
            }
            if (!try_maple_btn(buttons, BtComplete, root["Complete"],
                               Point<int16_t>(dimension.x() / 2 - 40, dimension.y() - 40),
                               "inherit Complete"))
            {
                buttons[BtComplete] = std::make_unique<AreaButton>(
                    Point<int16_t>(dimension.x() / 2 - 40, dimension.y() - 40),
                    Point<int16_t>(80, 28));
            }
            nl::node n = root["Notice"];
            if (n)
                notice = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
                              n.get_string());
        }
        else
        {
            UiAssetResolve::diag_once("inherit.no_img",
                "UIWindow3.img/Inheritance missing; using generic shell (192 UI_004.wz)");
        }
#endif
        // 非 USE_NX 或资源缺按钮时也要创建隐形按钮，保证功能可达。
        if (buttons.find(BtClose) == buttons.end())
            buttons[BtClose] = std::make_unique<AreaButton>(
                Point<int16_t>(dimension.x() - 24, 6), Point<int16_t>(20, 20));
        if (buttons.find(BtComplete) == buttons.end())
            buttons[BtComplete] = std::make_unique<AreaButton>(
                Point<int16_t>(dimension.x() / 2 - 40, dimension.y() - 40),
                Point<int16_t>(80, 28));

        layout_policy = LayoutPolicy::Center;
        center_on_screen();
        refresh_lines();
    }

    void UIInheritance::refresh_lines()
    {
        // 卷轴名走 ItemData（live String/Consume.img/2538000/name），缺名不造。
        std::string scroll_name = u8"传承卷轴";
        const auto& scroll_data = ItemData::get(INHERIT_SCROLL_ID);
        if (scroll_data && !scroll_data.get_name().empty())
            scroll_name = scroll_data.get_name();

        scroll_line.change_text(u8"卷轴: " + scroll_name + " (槽 " + std::to_string(scroll_slot) + ")");
        src_line.change_text(u8"源装备槽: " + slot_text(src_slot) + u8"  (拖入/按1)");
        dec_line.change_text(u8"目标装备槽: " + slot_text(dec_slot) + u8"  (拖入/按2)");
    }

    bool UIInheritance::send_icon(const Icon& icon, Point<int16_t> cursor)
    {
        Rectangle<int16_t> win{ position, position + dimension };
        if (!win.contains(cursor))
            return true; // 窗口外不吞图标

        if (icon.get_inventory_tab() != InventoryType::Id::EQUIP)
        {
            set_status(u8"请拖入 EQUIP 背包装备（源/目标）");
            return true;
        }

        const int32_t slot = icon.get_inventory_slot();
        if (src_slot <= 0)
        {
            src_slot = slot;
            src_icon = ItemData::get(icon.get_item_id()).get_icon(false);
            set_status(u8"已选源装备，再拖入目标装备");
        }
        else if (dec_slot <= 0 && slot != src_slot)
        {
            dec_slot = slot;
            dec_icon = ItemData::get(icon.get_item_id()).get_icon(false);
            set_status(u8"源/目标已选，点 Complete 继承");
        }
        else
        {
            // 两个槽都满或拖到同槽：覆盖源，目标清空，避免误选难撤销。
            src_slot = slot;
            src_icon = ItemData::get(icon.get_item_id()).get_icon(false);
            dec_slot = 0;
            dec_icon = Texture();
            set_status(u8"已重选源装备，请再拖入目标装备");
        }
        refresh_lines();
        LOG(LOG_DEBUG, "[DBG-INHERIT] drop icon slot=" << slot << " src=" << src_slot << " dec=" << dec_slot);
        return true;
    }

    void UIInheritance::try_select(bool src)
    {
        int32_t from_inv = 0;
        if (auto inv = UI::get().get_element<UIItemInventory>())
        {
            if (inv->get_tab() == InventoryType::Id::EQUIP)
                from_inv = inv->get_selected_slot();
        }
        if (from_inv <= 0)
        {
            set_status(u8"请先在 EQUIP 背包点选一件装备");
            return;
        }
        const int32_t item_id = Stage::get().get_player().get_inventory()
            .get_item_id(InventoryType::Id::EQUIP, static_cast<int16_t>(from_inv));
        if (item_id <= 0)
        {
            set_status(u8"选中的槽位没有装备");
            return;
        }
        if (src)
        {
            src_slot = from_inv;
            src_icon = ItemData::get(item_id).get_icon(false);
            set_status(u8"已选源装备槽 " + std::to_string(from_inv));
        }
        else
        {
            if (from_inv == src_slot)
            {
                set_status(u8"源与目标不能是同一件装备");
                return;
            }
            dec_slot = from_inv;
            dec_icon = ItemData::get(item_id).get_icon(false);
            set_status(u8"已选目标装备槽 " + std::to_string(from_inv));
        }
        refresh_lines();
        LOG(LOG_DEBUG, "[DBG-INHERIT] softkey select " << (src ? "src=" : "dec=") << from_inv);
    }

    void UIInheritance::send_execute()
    {
        if (scroll_slot <= 0 || src_slot <= 0 || dec_slot <= 0)
        {
            set_status(u8"请先选择源装备与目标装备");
            return;
        }
        InheritActionPacket::execute(scroll_slot, src_slot, dec_slot).dispatch();
        set_status(u8"已发送继承请求，等待服务端结果");
        LOG(LOG_DEBUG, "[DBG-INHERIT] execute scroll=" << scroll_slot
            << " src=" << src_slot << " dec=" << dec_slot);
    }

    void UIInheritance::draw(float inter) const
    {
        if (has_background)
            background.draw(position, inter);

        title.draw(position + Point<int16_t>(dimension.x() / 2, 6));
        scroll_line.draw(position + Point<int16_t>(14, 28));
        src_line.draw(position + Point<int16_t>(14, 48));
        dec_line.draw(position + Point<int16_t>(14, 68));
        status.draw(position + Point<int16_t>(14, dimension.y() - 60));

        if (src_icon)
            src_icon.draw(position + Point<int16_t>(48, 100));
        if (dec_icon)
            dec_icon.draw(position + Point<int16_t>(148, 100));

        // Notice 节点文案（资源缺则构造期为空串，不画）。
        if (!notice.get_text().empty())
            notice.draw(position + Point<int16_t>(14, 120));

        UIElement::draw(inter); // sprites + buttons
    }

    Button::State UIInheritance::button_pressed(uint16_t buttonid)
    {
        switch (buttonid)
        {
            case BtComplete:
                send_execute();
                return Button::State::NORMAL;
            case BtClose:
                deactivate();
                return Button::State::NORMAL;
        }
        return Button::State::DISABLED;
    }

    void UIInheritance::send_key(int32_t keycode, bool pressed, bool escape)
    {
        if (pressed && escape)
        {
            deactivate();
            return;
        }
        if (!pressed)
            return;

        if (keycode == '1')
            try_select(true);
        else if (keycode == '2')
            try_select(false);
        else if (keycode == 13) // Enter
            send_execute();
    }

    void UIInheritance::set_status(const std::string& text)
    {
        status.change_text(text);
    }

    UIElement::Type UIInheritance::get_type() const
    {
        return TYPE;
    }
}
