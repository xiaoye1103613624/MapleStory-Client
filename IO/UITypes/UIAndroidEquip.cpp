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
		// 2026-12-13 坐标系重构（orange-wz live 实测 7 槽 origin 全量对死）：
		// 引擎事实：Texture::draw 视觉左上 = draw_pos - origin（DrawArgument.h:134）。
		// 槽位画布应画在锚点 so 指定的板内位置，即视觉左上 = position - so。
		// 令 draw_pos = position + cells[i]，则 cells[i] = co - so：
		//   视觉左上 = position + (co - so) - co = position - so ✓
		// 旧实现 cells[i]=shell_o-so（历史"87,6 局部格点"）又在 draw 期加
		// compensation=co-so，再被引擎减 co，三重 origin 混算 → 槽位飞出板外
		// （1206 落点 y=384 > 板高 256，散落草地）。
		// 实测验算：1200 co-so=(0,0)、1201=(-41,0)、1206=(0,0)，全落回板内。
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

			resolved_frame[i] = false;
			const Point<int16_t> dim = slot_frames[i].get_dimensions();
			Point<int16_t> canvas_o = so;	// 默认：1×1 锚点自身 origin（resolve 失败/1206 都用 so）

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
						canvas_o = frame.get_origin();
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

			// cells[i] = co - so + SLOT_OFFSET：贴图 draw_pos 相对面板原点的偏移。
			// 2026-12-13 真机微调：整体装备格上移一格(39)、左移半格(20)。
			cells[i] = Point<int16_t>(
				static_cast<int16_t>(canvas_o.x() - so.x() + SLOT_OFFSET_X),
				static_cast<int16_t>(canvas_o.y() - so.y() + SLOT_OFFSET_Y)
			);
			// 图标/命中格 = 底图 draw_pos + 凹槽局部偏移(4,15)，落进 32x32 凹槽。
			icon_cells[i] = Point<int16_t>(
				static_cast<int16_t>(cells[i].x() + ICON_INSET_X),
				static_cast<int16_t>(cells[i].y() + ICON_INSET_Y)
			);
		}

		// 上线级可观测日志：一次性汇总 7 槽的 resolve 结果，便于线上排障资源缺失。
		LOG(LOG_INFO, "[ANDROIDEQUIP] slot frames resolved="
			<< resolved_count << " fallback=" << fallback_count
			<< " (1200..1205 = 1x1 inlink anchors, 1206 = native canvas)");

		// 心脏（167xxxx）：收敛为第 2 个真实槽，放机器人本体槽正下方一格高。
		// 原实现把它丢在色板底栏左侧 (12, h-47)，与只剩2格的布局不符。
		cells[HEART_INDEX] = Point<int16_t>(
			static_cast<int16_t>(cells[0].x()),
			static_cast<int16_t>(cells[0].y() + CELL_H)
		);
		icon_cells[HEART_INDEX] = Point<int16_t>(
			static_cast<int16_t>(cells[HEART_INDEX].x() + ICON_INSET_X),
			static_cast<int16_t>(cells[HEART_INDEX].y() + ICON_INSET_Y)
		);

		load_icons();
	}

	void UIAndroidEquip::draw(float alpha) const
	{
		draw_sprites(alpha);

		// 官方形态底框渲染（2026-12-13 坐标重构）：
		//  - cells[i] = co - so 已在构造期算定；draw 直接 position+cells[i]，
		//    引擎内部减 co ⇒ 视觉左上 = position - so，恰落板内锚点位置。
		//  - 不再有 draw 期 compensation（旧三重 origin 混算已删除）。
		//  - 空槽底图本身就是灰底（原生语义，见 Equip/Equip/Slots/1「帽子」画布），
		//    有装备时由下方 icons 叠图标 —— 无需另造"不可用置灰"判据。
		for (size_t i = 0; i < ANDROID_COUNT; ++i)
		{
			if (!slot_frames[i].is_valid())
				continue;

			const Point<int16_t> dim = slot_frames[i].get_dimensions();

			if (dim.x() <= 1 && dim.y() <= 1)
			{
				// 资源缺失兜底：ColorBox 无 origin 减除，直接画在板内锚点格点 position - so。
				ColorBox fallback(CELL_W, CELL_H, Color::Name::GRAY, 0.35f * alpha * fade_alpha());
				fallback.draw(DrawArgument(
					position - anchor_origin[i] + Point<int16_t>(SLOT_OFFSET_X, SLOT_OFFSET_Y)));
				continue;
			}

			// resolved 画布 / 1206 原生真画布：统一 position+cells[i]。
			slot_frames[i].draw(DrawArgument(position + cells[i], alpha * fade_alpha()));
		}

		for (size_t i = 0; i < SLOT_COUNT; ++i)
		{
			if (!icons[i])
				continue;

			// 图标落进 40x39 底图的 32x32 凹槽（ICON_INSET），不是画布左上角。
			icons[i]->set_cell(icon_cells[i]);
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
			// 命中与图标同源：以 32x32 凹槽格位为准（与 Icon::draw_at 一致），
			// 不再用 40x39 画布 draw_pos（那会让命中区偏离图标一截）。
			Point<int16_t> lt = position + icon_cells[i];
			Rectangle<int16_t> rect(lt, lt + Point<int16_t>(Icon::cell_width, Icon::cell_height));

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
