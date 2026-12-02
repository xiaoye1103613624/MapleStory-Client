//////////////////////////////////////////////////////////////////////////////////
//	UIAndroidEquip — 192 原生机器人栏
//////////////////////////////////////////////////////////////////////////////////
#include "UIAndroidEquip.h"

#include "../UI.h"
#include "UIEquipInventory.h"
#include "UIItemInventory.h"

#include "../../Audio/Audio.h"
#include "../../Data/ItemData.h"
#include "../../Gameplay/Stage.h"
#include "../../Graphics/DrawArgument.h"
#include "../../Graphics/Geometry.h"
#include "../../Net/Packets/InventoryPackets.h"
#include "../../Util/UiAssetResolve.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

#include <string>

namespace ms
{
	UIAndroidEquip::UIAndroidEquip(const Inventory& invent)
		: UIElement(Point<int16_t>(0, 0), Point<int16_t>(0, 0), true), inventory(invent)
	{
		set_layout_policy(LayoutPolicy::None);

		nl::node native = UiAssetResolve::equip_native_root();
		nl::node src = native["Android"];
		nl::node shell_n = native["backgrnd2"];
		nl::node bg = src["backgrnd"];

		// Android/backgrnd 是低透明人影叠层（与 192 同源），须落在 Equip/backgrnd2 色板上。
		if (!UiAssetResolve::usable(src) || !UiAssetResolve::usable(bg)
			|| !UiAssetResolve::usable(shell_n))
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		shell = Texture(shell_n);
		backgrnd = Texture(bg);
		const Point<int16_t> shell_o = shell.get_origin();
		const Point<int16_t> bg_o = backgrnd.get_origin();
		dimension = shell.get_dimensions();

		// 原生同窗原点系：shell_tl=P-shell_o，android_tl=P-bg_o → 相对色板 TL 偏移。
		overlay_off = Point<int16_t>(
			static_cast<int16_t>(-bg_o.x() + shell_o.x()),
			static_cast<int16_t>(-bg_o.y() + shell_o.y())
		);

		// DrawArgument(origin) 钉 TL：色板 TL=position，叠层 TL=position+overlay_off。
		sprites.emplace_back(shell_n, DrawArgument(shell_o));
		sprites.emplace_back(bg, DrawArgument(overlay_off + bg_o));

		nl::node slots_node = src["Slots"];

		// 官方形态（权威证据三层交叉）：
		//  1) IDA 192 CAndroidTab::InitEquipItem @0x1202cb9 遍历 bodypart 1200..1206；
		//  2) orange-wz probe live UIWindow4.img：1200..1205 是 1x1 CANVAS_PROPERTY，
		//     各带 _inlink=Equip/Equip/Slots/{1,9,2,5,6,7}，目标为真实 40x39 画布；
		//  3) 1206 是唯一 >1x1（40x39）真画布，无 _inlink，保持原路径。
		// 旧实现把 1x1 锚点当 Texture 后在 draw() 里 continue 跳过 → 6 槽无底框。
		// 修复：1x1 锚点按 _inlink（img 内相对路径，用 nl::nx::UI.resolve 以 '/'
		// 分段，[] 不拆斜杠——见 UIShop.cpp:75/UISkillBook.cpp:295）取真画布绘制。
		// 坐标系：cells/图标/命中框统一以【锚点 origin】为基准（源码历史行为，
		// 文档 RESEARCH-PLAN :9 的 1200=(87,6)…1206=(46,170) 即由此算出），
		// 因此 resolved 槽在 draw() 期补偿「真画布 origin - 锚点 origin」差值，
		// 否则 1201（锚点 origin=-137，画布 origin=-178，X 差 41px）底框会与图标错位。
		int resolved_count = 0;
		int fallback_count = 0;

		for (size_t i = 0; i < ANDROID_COUNT; ++i)
		{
			const int16_t bp = static_cast<int16_t>(1200 + i);
			nl::node slotn = slots_node[std::to_string(bp)];
			slot_frames[i] = Texture(slotn);

			// 锚点 origin 是坐标基准，必须从节点直接读；真画布 origin 可能不同（1201）。
			nl::node origin_n = slotn["origin"];
			const Point<int16_t> so = Point<int16_t>(
				static_cast<int16_t>(origin_n.x()),
				static_cast<int16_t>(origin_n.y()));
			anchor_origin[i] = so;

			// 槽位相对色板 TL = overlay_off + (android 局部格点) —— 保持历史公式零回归。
			cells[i] = Point<int16_t>(
				static_cast<int16_t>(overlay_off.x() - so.x() + bg_o.x()),
				static_cast<int16_t>(overlay_off.y() - so.y() + bg_o.y())
			);

			resolved_frame[i] = false;
			const Point<int16_t> dim = slot_frames[i].get_dimensions();

			// 仅 1x1 锚点需要 resolve；>1x1（1206 真画布）保持 slot_frames 原样。
			if (dim.x() <= 1 && dim.y() <= 1)
			{
				const std::string inlink = slotn["_inlink"].get_string();

				if (!inlink.empty())
				{
					// 根为装备页签所在 img：equip_native_root() 来自 UIWindow4.img/Equip。
					// inlink 是 img 内相对路径，拼 "UIWindow4.img/" 后 resolve 到真画布。
					const std::string path = "UIWindow4.img/" + inlink;
					nl::node target = nl::nx::UI.resolve(path);
					Texture frame(target);

					if (frame.is_valid() && frame.get_dimensions().x() > 1)
					{
						slot_frames[i] = frame;
						resolved_frame[i] = true;
						++resolved_count;
					}
					else
					{
						// 资源缺失：保留 1x1 锚点纹理，draw() 按灰框兜底，绝不崩。
						++fallback_count;
					}
				}
				else
				{
					++fallback_count;
				}
			}
		}

		// 上线级可观测日志：一次性汇总 7 槽的 resolve 结果，便于线上排障资源缺失。
		LOG(LOG_INFO, "[ANDROIDEQUIP] slot frames resolved="
			<< resolved_count << " fallback=" << fallback_count
			<< " (1200..1205 = 1x1 inlink anchors, 1206 = native canvas)");

		// 心脏：色板底栏左侧空格（Addon 分流；192 主栏 35 水印贴近机器人区）。
		cells[HEART_INDEX] = Point<int16_t>(
			12,
			static_cast<int16_t>(dimension.y() - CELL_H - 8)
		);

		load_icons();
	}

	void UIAndroidEquip::draw(float alpha) const
	{
		draw_sprites(alpha);

		// 官方形态底框渲染：
		//  - resolved 槽（1200..1205 由 _inlink 取到真 40x39 画布）：按锚点 origin
		//    定位并补偿真画布 origin 差（1201 X 差 41px），底框与图标严格对齐。
		//  - 1206 原生真画布：origin 与锚点一致，补偿为 0，走同一路径零回归。
		//  - 资源缺失兜底：1x1 锚点无法 resolve 时画 40x39 灰框占位，不崩、可见空态。
		for (size_t i = 0; i < ANDROID_COUNT; ++i)
		{
			if (resolved_frame[i])
			{
				const Point<int16_t> canvas_o = slot_frames[i].get_origin();
				const Point<int16_t> compensation = Point<int16_t>(
					static_cast<int16_t>(canvas_o.x() - anchor_origin[i].x()),
					static_cast<int16_t>(canvas_o.y() - anchor_origin[i].y())
				);
				slot_frames[i].draw(DrawArgument(
					position + cells[i] + compensation, alpha * fade_alpha()));
				continue;
			}

			if (!slot_frames[i].is_valid())
				continue;

			const Point<int16_t> dim = slot_frames[i].get_dimensions();

			if (dim.x() <= 1 && dim.y() <= 1)
			{
				// 灰框兜底：ColorBox 无 origin 减除，左上角直接 = 锚点格点。
				ColorBox fallback(CELL_W, CELL_H, Color::Name::GRAY, 0.35f * alpha * fade_alpha());
				fallback.draw(DrawArgument(position + cells[i]));
				continue;
			}

			// 未 resolve 的原生 >1x1 画布（正常仅 1206 走此路）：保留绘制。
			slot_frames[i].draw(DrawArgument(position + cells[i], alpha * fade_alpha()));
		}

		for (size_t i = 0; i < SLOT_COUNT; ++i)
		{
			if (!icons[i])
				continue;

			icons[i]->set_cell(cells[i]);
			icons[i]->draw_at(position);
		}

		draw_buttons(alpha);
	}

	void UIAndroidEquip::load_icons()
	{
		for (auto& icon : icons)
			icon.reset();

		for (EquipSlot::Id slot : SLOTS)
			update_slot(slot);
	}

	void UIAndroidEquip::update_slot(EquipSlot::Id slot)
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
				std::make_unique<AndroidIcon>(slot),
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

	void UIAndroidEquip::modify(int16_t pos, int8_t mode, int16_t arg)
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

	EquipSlot::Id UIAndroidEquip::slot_by_position(Point<int16_t> cursorpos) const
	{
		for (size_t i = 0; i < SLOT_COUNT; ++i)
		{
			Point<int16_t> lt = position + cells[i];
			Rectangle<int16_t> rect(lt, lt + Point<int16_t>(CELL_W, CELL_H));

			if (rect.contains(cursorpos))
				return SLOTS[i];
		}

		return EquipSlot::Id::NONE;
	}

	Cursor::State UIAndroidEquip::send_cursor(bool pressed, Point<int16_t> cursorpos)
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

		clear_tooltip();
		return Cursor::State::IDLE;
	}

	void UIAndroidEquip::close_with_host()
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

	void UIAndroidEquip::send_key(int32_t keycode, bool pressed, bool escape)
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

	void UIAndroidEquip::doubleclick(Point<int16_t> cursorpos)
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

	bool UIAndroidEquip::is_in_range(Point<int16_t> cursorpos) const
	{
		return Rectangle<int16_t>(position, position + dimension).contains(cursorpos);
	}

	bool UIAndroidEquip::send_icon(const Icon& icon, Point<int16_t> cursorpos)
	{
		if (EquipSlot::Id slot = slot_by_position(cursorpos))
			icon.drop_on_equips(slot);

		return true;
	}

	void UIAndroidEquip::toggle_active()
	{
		// 2026-11-26：机器人栏改由角色装备栏底部按钮开合，侧窗自身点击/ESC
		// 不再转发关主窗（原来点侧窗会连带关掉角色装备栏）。
		clear_tooltip();
		UIElement::toggle_active();
	}

	void UIAndroidEquip::show_equip(EquipSlot::Id slot)
	{
		UI::get().show_equip(Tooltip::Parent::EQUIPINVENTORY, slot);
	}

	void UIAndroidEquip::clear_tooltip()
	{
		UI::get().clear_tooltip(Tooltip::Parent::EQUIPINVENTORY);
	}

	Button::State UIAndroidEquip::button_pressed(uint16_t buttonid)
	{
		if (buttonid == 0)
			close_with_host();

		return Button::State::NORMAL;
	}

	UIElement::Type UIAndroidEquip::get_type() const
	{
		return TYPE;
	}

	UIAndroidEquip::AndroidIcon::AndroidIcon(EquipSlot::Id s) : source(s) {}

	void UIAndroidEquip::AndroidIcon::drop_on_equips(EquipSlot::Id slot) const
	{
		if (source == slot)
			Sound(Sound::Name::DRAGEND).play();
	}

	bool UIAndroidEquip::AndroidIcon::drop_on_items(InventoryType::Id tab, EquipSlot::Id eqslot, int16_t slot, bool equip) const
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

	Icon::IconType UIAndroidEquip::AndroidIcon::get_type()
	{
		return Icon::IconType::EQUIP;
	}
}
