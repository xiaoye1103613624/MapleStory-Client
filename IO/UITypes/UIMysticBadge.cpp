//////////////////////////////////////////////////////////////////////////////////
//	UIMysticBadge — 神秘徽章装备栏
//////////////////////////////////////////////////////////////////////////////////
#include "UIMysticBadge.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "UIEquipInventory.h"
#include "UIItemInventory.h"
#include "UIForceState.h"
#include "UIChatBar.h"

#include "../../Audio/Audio.h"
#include "../../Data/ItemData.h"
#include "../../Gameplay/Stage.h"
#include "../../Net/Packets/InventoryPackets.h"
#include "../../Net/Packets/ForcePackets.h"
#include "../../Util/UiAssetResolve.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UIMysticBadge::UIMysticBadge(const Inventory& invent)
		: UIElement(Point<int16_t>(0, 0), Point<int16_t>(0, 0), true), inventory(invent)
	{
		set_layout_policy(LayoutPolicy::None);

		nl::node src = UiAssetResolve::window4("MysticBadge");

		if (!UiAssetResolve::usable(src))
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		nl::node bg = src["backgrnd"];

		if (!UiAssetResolve::usable(bg))
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		backgrnd = Texture(bg);
		dimension = backgrnd.get_dimensions();

		if (bg)
			sprites.emplace_back(bg);

		// 2026-12-02 PLAN-ARCANE：官方 ArcEquip 节点（本端 live 已有真像素）
		// 直接读 UIArcaneForce.img/ArcEquip，不走通用壳；缺节点 diag_once 降级。
#ifdef USE_NX
		nl::node arc = nl::nx::UI["UIArcaneForce.img"]["ArcEquip"];
		load_arcaneforce_nodes(arc);
#else
		UiAssetResolve::diag_once("mysticbadge.no_arc_cpp",
			"non-NX build: ArcEquip box/disablebox/guage/enchant unavailable");
#endif

		// 门槛文案（参考图「200级可解锁」，Text 渲染，避免额外资源导入）
		gate_text = Text(Text::Font::A11M, Text::Alignment::CENTER,
			Color::Name::WHITE, u8"200级可解锁");

		// 从 UIForceState 同步解锁状态（服务端权威），并发查询一次（mode 3）
		refresh_mystic_state();
		ForceActionPacket::queryMystic().dispatch();

		// 官方 button:enchant 四态升级/解锁按钮；缺节点则 diag_once 不创建（不走通用壳）
#ifdef USE_NX
		if (arc)
		{
			if (!try_maple_btn(buttons, BtEnchant, arc["button:enchant"],
				Point<int16_t>(18, 149 + CELL_H * 2 + 8), "mystic badge button:enchant"))
			{
				UiAssetResolve::diag_once("mysticbadge.BtEnchant.missing",
					"ArcEquip/button:enchant missing; enchant button not created");
			}
		}
#endif

		load_icons();
	}

	// 从 ArcEquip 读 box/disablebox/guage（复用已入库真像素，缺件 diag_once 降级）
	void UIMysticBadge::load_arcaneforce_nodes(nl::node arc)
	{
		if (!arc)
		{
			UiAssetResolve::diag_once("mysticbadge.no_arc_img",
				"UIArcaneForce.img/ArcEquip missing; box/disablebox/guage unavailable");
			return;
		}
		if (arc["box"])
		{
			box = Texture(arc["box"]);
			has_box = true;
		}
		else
		{
			UiAssetResolve::diag_once("mysticbadge.no_box", "ArcEquip/box missing");
		}
		if (arc["disablebox"])
		{
			disablebox = Texture(arc["disablebox"]);
			has_disablebox = true;
		}
		else
		{
			UiAssetResolve::diag_once("mysticbadge.no_disablebox", "ArcEquip/disablebox missing");
		}
		// guage 3 帧逐格填充
		bool any_guage = false;
		for (size_t i = 0; i < guage.size(); ++i)
		{
			nl::node frame = arc["guage"][i];
			if (frame)
			{
				guage[i] = Texture(frame);
				any_guage = true;
			}
		}
		has_guage = any_guage;
		if (!any_guage)
			UiAssetResolve::diag_once("mysticbadge.no_guage", "ArcEquip/guage missing");
	}

	// 从 UIForceState 同步解锁状态（服务端权威）
	void UIMysticBadge::refresh_mystic_state()
	{
		const auto& info = UIForceState::get().data;
		unlock_mask = info.mysticUnlockMask;
		level_gate = info.mysticLevelGate;
	}

	// 本地等级门 + 服务端解锁掩码：服务端未下发旧包时 mask=0（全锁），保守不误开
	bool UIMysticBadge::slot_unlocked(size_t index) const
	{
		if (index >= SLOT_COUNT)
			return false;
		return (unlock_mask & (1 << index)) != 0;
	}

	// 等级不足/锁槽提示（聊天栏系统消息）
	void UIMysticBadge::show_gate_hint()
	{
		if (auto chat = UI::get().get_element<UIChatBar>())
		{
			std::string hint = u8"神秘徽章宝珠栏需达到 "
				+ std::to_string(level_gate > 0 ? level_gate : 200) + u8" 级并解锁对应槽位后方可穿戴";
			chat->show_message(hint, UIChatBar::MessageType::YELLOW);
		}
	}

	void UIMysticBadge::draw(float alpha) const
	{
		// 每帧同步服务端解锁态（UIForceState 为轻量 POD，const 路径写局部，
		// 与 UIForce.cpp:165 const_cast 同口径）。
		const_cast<UIMysticBadge*>(this)->refresh_mystic_state();

		draw_sprites(alpha);

		// 本地等级门（仅影响显示；服务端 unlock 时二次校验 200 级，双重保险）
		const bool level_ok = level_gate <= 0
			|| static_cast<int32_t>(Stage::get().get_player().get_level()) >= level_gate;

		for (size_t i = 0; i < SLOT_COUNT; ++i)
		{
			const Point<int16_t>& cell = CELLS[i];
			const bool unlocked = level_ok && slot_unlocked(i);

			// 官方 ArcEquip 槽框：锁槽 disablebox，解锁槽 box（48×84）。
			if (unlocked && has_box)
				box.draw(DrawArgument(position + cell, alpha));
			else if (!unlocked && has_disablebox)
				disablebox.draw(DrawArgument(position + cell, alpha));

			if (!icons[i])
				continue;

			icons[i]->set_cell(cell);
			icons[i]->draw_at(position);
		}

		// 深蓝区「200级可解锁」文案（等级不足时显示；参考图位置约底部条上方）
		if (!level_ok)
		{
			gate_text.draw(position + Point<int16_t>(dimension.x() / 2, dimension.y() - 42));
		}

		// 解锁进度 guage：按 progress(0..6) 逐格填充，画在槽区下方
		if (has_guage)
		{
			for (size_t i = 0; i < guage.size(); ++i)
			{
				if (!guage[i])
					continue;
				// 三帧宽度不同（2/1/2px），按帧横向排列做逐格进度指示。
				guage[i].draw(DrawArgument(position + Point<int16_t>(18 + static_cast<int16_t>(i * 6), 149 + CELL_H * 2 + 2), alpha));
			}
		}

		UIElement::draw_buttons(alpha);
	}

	void UIMysticBadge::load_icons()
	{
		for (auto& icon : icons)
			icon.reset();

		for (EquipSlot::Id slot : SLOTS)
			update_slot(slot);
	}

	void UIMysticBadge::update_slot(EquipSlot::Id slot)
	{
		size_t index = 0;

		while (index < SLOT_COUNT && SLOTS[index] != slot)
			++index;

		if (index >= SLOT_COUNT)
			return;

		if (int32_t item_id = inventory.get_item_id(InventoryType::Id::EQUIPPED, slot))
		{
			const Texture& texture = ItemData::get(item_id).get_icon(false);

			icons[index] = std::make_unique<Icon>(
				std::make_unique<MysticIcon>(slot),
				texture,
				-1
				);
		}
		else
		{
			icons[index].reset();
		}

		clear_tooltip();
	}

	void UIMysticBadge::modify(int16_t pos, int8_t mode, int16_t arg)
	{
		EquipSlot::Id eqpos = EquipSlot::from_wire_bodypart(pos);
		EquipSlot::Id eqarg = EquipSlot::from_wire_bodypart(arg);

		switch (mode)
		{
		case 0:
		case 3:
			update_slot(eqpos);
			break;
		case 2:
			update_slot(eqpos);
			update_slot(eqarg);
			break;
		default:
			break;
		}
	}

	EquipSlot::Id UIMysticBadge::slot_by_position(Point<int16_t> cursorpos) const
	{
		for (size_t i = 0; i < SLOT_COUNT; ++i)
		{
			Point<int16_t> lt = position + CELLS[i];
			Rectangle<int16_t> rect(lt, lt + Point<int16_t>(CELL_W, CELL_H));

			if (rect.contains(cursorpos))
				return SLOTS[i];
		}

		return EquipSlot::Id::NONE;
	}

	Cursor::State UIMysticBadge::send_cursor(bool pressed, Point<int16_t> cursorpos)
	{
		EquipSlot::Id slot = slot_by_position(cursorpos);

		if (slot == EquipSlot::Id::NONE)
		{
			clear_tooltip();
			return UIElement::send_cursor(pressed, cursorpos);
		}

		selected_slot = slot;

		size_t index = 0;

		while (index < SLOT_COUNT && SLOTS[index] != slot)
			++index;

		if (index >= SLOT_COUNT)
			return Cursor::State::IDLE;

		if (auto icon = icons[index].get())
		{
			// 已穿戴物品：卸下始终允许（零回归红线：门控只拦穿戴，不拦卸下）。
			if (pressed)
			{
				icon->start_drag_at(position, cursorpos);
				UI::get().drag_icon(icon);
				clear_tooltip();
				return Cursor::State::GRABBING;
			}

			show_equip(slot);
			return Cursor::State::CANGRAB;
		}

		// 空槽且锁定：点击弹门控提示，不进入拖拽。
		if (pressed && !slot_unlocked(index))
			show_gate_hint();

		clear_tooltip();
		return Cursor::State::IDLE;
	}

	void UIMysticBadge::close_with_host()
	{
		clear_tooltip();

		if (auto host = UI::get().get_element<UIEquipInventory>())
		{
			if (host->is_active())
				host->toggle_active();
			return;
		}

		UIElement::deactivate();
	}

	void UIMysticBadge::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed)
			return;

		if (escape)
		{
			close_with_host();
			return;
		}

		if (keycode == 'U' || keycode == 'u' || keycode == 'S' || keycode == 's')
		{
			if (selected_slot != EquipSlot::Id::NONE
				&& inventory.get_item_id(InventoryType::Id::EQUIPPED, selected_slot) > 0)
			{
				if (int16_t freeslot = inventory.find_free_slot(InventoryType::Id::EQUIP))
					UnequipItemPacket(selected_slot, freeslot).dispatch();
			}
		}
		else if (keycode == 'I' || keycode == 'i')
		{
			if (auto ui = UI::get().get_element<UIItemInventory>())
			{
				if (!ui->is_active())
					ui->makeactive();
			}
		}
	}

	void UIMysticBadge::doubleclick(Point<int16_t> cursorpos)
	{
		EquipSlot::Id slot = slot_by_position(cursorpos);

		if (slot == EquipSlot::Id::NONE)
			return;

		size_t index = 0;

		while (index < SLOT_COUNT && SLOTS[index] != slot)
			++index;

		if (index < SLOT_COUNT && icons[index])
			if (int16_t freeslot = inventory.find_free_slot(InventoryType::Id::EQUIP))
				UnequipItemPacket(slot, freeslot).dispatch();
	}

	bool UIMysticBadge::is_in_range(Point<int16_t> cursorpos) const
	{
		return Rectangle<int16_t>(position, position + dimension).contains(cursorpos);
	}

	bool UIMysticBadge::send_icon(const Icon& icon, Point<int16_t> cursorpos)
	{
		if (EquipSlot::Id slot = slot_by_position(cursorpos))
		{
			// 2026-12-02 PLAN-ARCANE：锁槽拒绝穿戴（等级门 + 服务端解锁掩码）。
			size_t index = 0;
			while (index < SLOT_COUNT && SLOTS[index] != slot)
				++index;
			if (index < SLOT_COUNT && !slot_unlocked(index))
			{
				show_gate_hint();
				return false; // 拒绝 drop，物品回背包
			}
			icon.drop_on_equips(slot);
		}

		return true;
	}

	void UIMysticBadge::toggle_active()
	{
		// 2026-11-26：神秘栏改由角色装备栏底部按钮开合，侧窗自身点击/ESC
		// 不再转发关主窗（原来点侧窗会连带关掉角色装备栏）。
		clear_tooltip();
		UIElement::toggle_active();
	}

	void UIMysticBadge::show_equip(EquipSlot::Id slot)
	{
		UI::get().show_equip(Tooltip::Parent::EQUIPINVENTORY, slot);
	}

	void UIMysticBadge::clear_tooltip()
	{
		UI::get().clear_tooltip(Tooltip::Parent::EQUIPINVENTORY);
	}

	Button::State UIMysticBadge::button_pressed(uint16_t buttonid)
	{
		if (buttonid == 0)
		{
			close_with_host();
			return Button::State::NORMAL;
		}

		// 2026-12-02 PLAN-ARCANE：官方 button:enchant 解锁/升级下一个槽。
		// 2026-12-02 PLAN-FULL-FORCE §4.4：若选中槽穿的是 ARC/AUT 符文，改走装备级升级；
		// 否则保留徽章槽解锁原语义（零回归：普通装备/空槽解锁完全不变）。
		if (buttonid == BtEnchant)
		{
			if (selected_slot != EquipSlot::Id::NONE)
			{
				const int32_t itemId = inventory.get_item_id(InventoryType::Id::EQUIPPED, selected_slot);
				const bool arcane = (itemId / 1000 == 1712);
				const bool authentic = (itemId / 1000 == 1713 || itemId / 1000 == 1714); // 197 不认 1714，按 282 补
				if (arcane || authentic)
				{
					// 徽章槽 wire 是 70–75（MYSTIC1–6），与 ARC -1600..-1605 / AUT -1700..-1703
					// 不是同一体系，禁止本地换算。dst 从服务端权威摘要按 itemId 反查。
					int32_t dst = 0;
					for (const auto& e : UIForceState::get().equip_data)
					{
						if (e.itemId == itemId)
						{
							dst = e.slotBodypart;
							break;
						}
					}
					if (dst != 0)
					{
						if (arcane)
							ForceActionPacket::upgradeArcaneEquip(dst, itemId).dispatch();
						else
							ForceActionPacket::upgradeAuthenticEquip(dst, itemId).dispatch();
					}
					else
					{
						// 摘要未到或未匹配：请求回包刷新，提示稍后重试；不误发解锁包。
						ForceActionPacket::query().dispatch();
						show_gate_hint();
					}
					return Button::State::NORMAL;
				}
			}

			// 原徽章解锁逻辑：找第一个未解锁槽（1..6），发 mode=slot+3，服务端二次校验 200 级。
			int target_slot = 0;
			for (size_t i = 0; i < SLOT_COUNT; ++i)
			{
				if (!slot_unlocked(i))
				{
					target_slot = static_cast<int>(i) + 1;
					break;
				}
			}
			if (target_slot > 0)
			{
				ForceActionPacket::unlockMysticSlot(target_slot).dispatch();
				ForceActionPacket::queryMystic().dispatch(); // 请求回包刷新解锁态
			}
			else
			{
				show_gate_hint(); // 全解锁时提示（文案复用，可后续细化）
			}
			return Button::State::NORMAL;
		}

		return Button::State::NORMAL;
	}

	UIElement::Type UIMysticBadge::get_type() const
	{
		return TYPE;
	}

	UIMysticBadge::MysticIcon::MysticIcon(EquipSlot::Id s) : source(s) {}

	void UIMysticBadge::MysticIcon::drop_on_equips(EquipSlot::Id slot) const
	{
		if (source == slot)
			Sound(Sound::Name::DRAGEND).play();
	}

	bool UIMysticBadge::MysticIcon::drop_on_items(InventoryType::Id tab, EquipSlot::Id eqslot, int16_t slot, bool equip) const
	{
		if (tab != InventoryType::Id::EQUIP)
			return false;

		if (equip)
		{
			if (eqslot == source)
				EquipItemPacket(slot, eqslot).dispatch();
		}
		else
		{
			UnequipItemPacket(source, slot).dispatch();
		}

		return true;
	}

	Icon::IconType UIMysticBadge::MysticIcon::get_type()
	{
		return Icon::IconType::EQUIP;
	}
}
