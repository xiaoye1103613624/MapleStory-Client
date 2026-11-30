////////////////////////////////////////////////////////////////////////////////
//  UIBagWindow 实现 — 见 .h
////////////////////////////////////////////////////////////////////////////////
#include "UIBagWindow.h"
#include "../Components/AreaButton.h"

#include "../../Graphics/Geometry.h"   // ColorBox 兜底背景
#include "../../Data/ItemData.h"
#include "../../Net/Packets/BagPackets.h"
#include "../../Util/Locale.h"
#include "../UI.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

#include <algorithm>
#include <cctype>
#include <functional>

namespace ms
{
	namespace
	{
		// 中英文模糊匹配：UTF-8 字节串上的 ASCII 不区分大小写子串 + itemid 兜底。
		// 中文按字节子串匹配（UTF-8 多字节序列连续，子串匹配成立）。
		std::string fold_ascii(const std::string& s)
		{
			std::string out = s;
			for (char& ch : out)
				ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
			return out;
		}

		bool name_matches(int32_t itemid, const std::string& query)
		{
			if (query.empty())
				return true;
			const std::string& name = ItemData::get(itemid).get_name();
			const std::string q = fold_ascii(query);
			if (fold_ascii(name).find(q) != std::string::npos)
				return true;
			return std::to_string(itemid).find(query) != std::string::npos;
		}

		const char* TAB_KEYS[UIBagWindow::KINDS] = {
			"storagebag.tab.equip", "storagebag.tab.use", "storagebag.tab.setup",
			"storagebag.tab.etc", "storagebag.tab.cash"
		};
	}

	UIBagWindow::UIBagWindow()
	{
		nl::node Item = nl::nx::UI["Item"];
		// 背景：优先收纳/背包通用底板候选，缺失则 draw() 里用 ColorBox 兜底。
		nl::node bg = Item["backgrnd"];
		if (!bg) bg = nl::nx::UI["UIWindow.img"]["Item"]["backgrnd"];
		if (bg) backgrnd = Texture(bg);

		// Tab plate：复用主背包 New/Tab0(灰)/Tab1(粉) 0..4。
		nl::node New = Item["New"];
		for (int i = 0; i < KINDS; ++i)
		{
			const std::string k = std::to_string(i);
			if (New["Tab0"][k]) tab_plate_normal[i] = Texture(New["Tab0"][k]);
			if (New["Tab1"][k]) tab_plate_pressed[i] = Texture(New["Tab1"][k]);
		}

		// 5 tab 按钮（plate 全格可点）。
		for (int i = 0; i < KINDS; ++i)
		{
			buttons[static_cast<uint16_t>(BT_TAB0 + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(5 + i * 34, 24), Point<int16_t>(34, 18));
		}
		buttons[BT_SORT] = std::make_unique<AreaButton>(Point<int16_t>(8, 220), Point<int16_t>(28, 16));
		buttons[BT_MERGE] = std::make_unique<AreaButton>(Point<int16_t>(40, 220), Point<int16_t>(28, 16));
		buttons[BT_CLOSE] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 20, 3), Point<int16_t>(16, 16));
		buttons[BT_PAGE_UP] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 26, 60), Point<int16_t>(18, 16));
		buttons[BT_PAGE_DOWN] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 26, 200), Point<int16_t>(18, 16));

		// 底部搜索框（207×248，y≈222..242）。
		search_field = Textfield(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
		                         Rectangle<int16_t>(8, 224, 190, 242), 32, 10);
		search_field.set_text_callback([&]() { page = 0; rebuild_icons(); });

		count_label = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE);
		page_label = Text(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::WHITE);

		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 20);
		center_if_position_unset(dimension);
		clamp_drag_position();

		request_open();
	}

	UIBagWindow::~UIBagWindow()
	{
		BagWindowSync::clear();
	}

	void UIBagWindow::request_open()
	{
		BagWindowPacket::open(static_cast<int8_t>(kind)).dispatch();
	}

	void UIBagWindow::apply_snapshot(const BagWindowSnapshot& snap)
	{
		if (snap.kind < 0 || snap.kind >= KINDS)
			return;
		items[snap.kind] = snap.items;
		slot_limits[snap.kind] = snap.slotLimit;
		has_data[snap.kind] = true;
		if (snap.kind == kind)
			rebuild_icons();
	}

	void UIBagWindow::rebuild_icons()
	{
		for (auto& ic : icons)
			ic.reset();

		// 按搜索过滤（保留 slot），再按页切割。
		std::vector<const BagSlotItem*> filtered;
		for (const auto& it : items[kind])
		{
			if (name_matches(it.itemId, search_field.get_text()))
				filtered.push_back(&it);
		}
		const int16_t pages = static_cast<int16_t>(
			(filtered.size() + VISIBLE - 1) / VISIBLE);
		if (pages > 0 && page >= pages)
			page = pages - 1;
		if (page < 0)
			page = 0;

		for (int16_t i = 0; i < VISIBLE; ++i)
		{
			const size_t idx = static_cast<size_t>(page) * VISIBLE + i;
			if (idx >= filtered.size())
				break;
			const BagSlotItem* it = filtered[idx];
			const Texture& tex = ItemData::get(it->itemId).get_icon(it->cash);
			icons[i] = std::make_unique<Icon>(nullptr, tex, it->quantity);
			icons[i]->set_cash(it->cash);
		}
	}

	void UIBagWindow::draw(float inter) const
	{
		if (backgrnd.is_valid())
			backgrnd.draw(position);
		else
			ColorBox(WIN_W, WIN_H, Color::Name::GAUGEGREEN, 0.35f).draw(position);

		// tab plate + i18n 文字
		for (int i = 0; i < KINDS; ++i)
		{
			const Texture& plate = (i == kind && tab_plate_pressed[i]) ? tab_plate_pressed[i] : tab_plate_normal[i];
			if (plate.is_valid())
				plate.draw(position + Point<int16_t>(5 + i * 34, 24));
			Text label(Text::Font::A11M, Text::Alignment::CENTER,
			           i == kind ? Color::Name::WHITE : Color::Name::BLACK,
			           Locale::text(TAB_KEYS[i]));
			label.draw(position + Point<int16_t>(5 + i * 34 + 17, 28));
		}

		// 网格 + 图标 + 数量（Icon::set_count 已画 ItemNo）
		for (int16_t i = 0; i < VISIBLE; ++i)
		{
			const int16_t col = i % COLS;
			const int16_t row = i / COLS;
			const Point<int16_t> cp(position.x() + GRID_X + col * PITCH_X,
			                        position.y() + GRID_Y + row * PITCH_Y);
			ColorBox(CELL, CELL, Color::Name::WHITE, 0.18f).draw(cp);
			if (icons[i])
				icons[i]->draw(cp);
		}

		// N/M 上限 + 页码：draw 为 const，用局部 Text 绘制（不修改成员）。
		Text cnt(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
			Locale::text("storagebag.count") + " "
			+ std::to_string(items[kind].size()) + "/" + std::to_string(slot_limits[kind]));
		cnt.draw(position + Point<int16_t>(72, 220));
		const int16_t pages = std::max<int16_t>(1, static_cast<int16_t>(
			(items[kind].size() + VISIBLE - 1) / VISIBLE));
		Text pg(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::WHITE,
			std::to_string(page + 1) + "/" + std::to_string(pages));
		pg.draw(position + Point<int16_t>(WIN_W - 30, 220));

		search_field.draw(position);
	}

	void UIBagWindow::update()
	{
		BagWindowSnapshot snap;
		while (BagWindowSync::pump(snap))
			apply_snapshot(snap);
	}

	size_t UIBagWindow::slot_at(Point<int16_t> cursorpos) const
	{
		const int16_t x = cursorpos.x() - position.x() - GRID_X;
		const int16_t y = cursorpos.y() - position.y() - GRID_Y;
		if (x < 0 || y < 0)
			return VISIBLE;
		const int16_t col = static_cast<int16_t>(x / PITCH_X);
		const int16_t row = static_cast<int16_t>(y / PITCH_Y);
		if (col >= COLS || row >= ROWS)
			return VISIBLE;
		return static_cast<size_t>(row * COLS + col);
	}

	Cursor::State UIBagWindow::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		if (clicked)
		{
			const size_t s = slot_at(cursorpos);
			if (s < VISIBLE && icons[s])
			{
				// 双击取出：把可见格映射回真实 slot。
				const size_t idx = static_cast<size_t>(page) * VISIBLE + s;
				std::vector<const BagSlotItem*> filtered;
				for (const auto& it : items[kind])
					if (name_matches(it.itemId, search_field.get_text()))
						filtered.push_back(&it);
				if (idx < filtered.size())
				{
					BagWindowPacket::withdraw(static_cast<int8_t>(kind), filtered[idx]->slot).dispatch();
					return Cursor::State::IDLE;
				}
			}
		}
		return UIDragElement<PosBAGWINDOW>::send_cursor(clicked, cursorpos);
	}

	void UIBagWindow::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape)
		{
			UI::get().remove(TYPE);
			return;
		}
		search_field.send_key(KeyType::Id::ACTION, keycode, pressed);
	}

	UIElement::Type UIBagWindow::get_type() const
	{
		return TYPE;
	}
}
