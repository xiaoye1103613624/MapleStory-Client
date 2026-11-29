//////////////////////////////////////////////////////////////////////////////////
// UIDamageSkinPicker.cpp — 见 .h。双栏 MY/SHOP + 预览 + 翻页 + 购买确认。
//////////////////////////////////////////////////////////////////////////////////
#include "UIDamageSkinPicker.h"

#include "../UI.h"
#include "../Components/AreaButton.h"
#include "../../Net/Packets/DamageSkinPackets.h"
#include "../../Graphics/Geometry.h"
#include "../../MapleStory.h"   // LOG：开窗里程碑（上线级 INFO）

#include <algorithm>
#include <sstream>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UIDamageSkinPicker::UIDamageSkinPicker()
		: title(Text::Font::A13M, Text::Alignment::LEFT, Color::Name::YELLOW, u8"伤害皮肤"),
		  hint(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, ""),
		  my_label(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, u8"我的皮肤"),
		  shop_label(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, u8"皮肤商店"),
		  page_label(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, "")
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 24);
		layout_policy = LayoutPolicy::SavedPosClamped;
		// A1 整改：CN_50100 实为「192 魔女森林抽奖窗」底图（orange-wz 实测 803×713），
		// 本窗无 DamageSkin 专属底图（UIWindow.img search 命中 0）；加载它会串入
		// 黑花纹边框/女立绘/「发现了神秘的魔文森林」烧字，故改纯色自绘底。
		window_bg = ColorBox(WIN_W, WIN_H, Color::Name::MINESHAFT, 0.95f);
		title_bar = ColorBox(WIN_W, TITLE_H, Color::Name::DARKGREY, 1.0f);

		auto mk = [&](uint16_t id, int16_t x, int16_t y, int16_t w, int16_t h) {
			buttons[id] = std::make_unique<AreaButton>(Point<int16_t>(x, y), Point<int16_t>(w, h));
		};
		mk(BtClose, WIN_W - 24, 4, 20, 18);
		mk(BtCrit, MY_X, 112, 90, 20);
		mk(BtMyPrev, MY_X, 128, 30, 18);
		mk(BtMyNext, MY_X + 40, 128, 30, 18);
		mk(BtShopPrev, SHOP_X, 128, 30, 18);
		mk(BtShopNext, SHOP_X + 40, 128, 30, 18);
		mk(BtApply, MY_X, WIN_H - 34, 90, 24);
		mk(BtPurchase, SHOP_X, WIN_H - 34, 90, 24);
		rebuild_lists();

		// 首次打开且未拖动过则按视口居中；用户手动摆位后不再干预。
		center_if_position_unset(dimension);
		LOG(LOG_INFO, "[DamageSkinPicker] opened; self-drawn bg " << WIN_W << "x" << WIN_H
			<< "; CN_50100 removed");
	}

	void UIDamageSkinPicker::rebuild_lists()
	{
		my_ids.clear();
		shop_ids.clear();
		const auto& owned = DamageSkinState::owned();
		const auto& cat = DamageSkinState::catalog();
		for (int id : owned) if (id != 0) my_ids.push_back(id);
		for (const auto& e : cat) shop_ids.push_back(e.first);
		// 双栏各 9 个槽位按钮（点击选中 → 预览/应用/购买）。
		for (int i = 0; i < PAGE_SIZE; ++i)
		{
			const int16_t mx = MY_X + static_cast<int16_t>((i % 3) * (CELL + 8));
			const int16_t my = GRID_Y + static_cast<int16_t>((i / 3) * (CELL + 8));
			buttons[static_cast<uint16_t>(BtSlotMy + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(mx, my), Point<int16_t>(CELL, CELL));
			const int16_t sx = SHOP_X + static_cast<int16_t>((i % 3) * (CELL + 8));
			const int16_t sy = GRID_Y + static_cast<int16_t>((i / 3) * (CELL + 8));
			buttons[static_cast<uint16_t>(BtSlotShop + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(sx, sy), Point<int16_t>(CELL, CELL));
		}
	}

	void UIDamageSkinPicker::refresh_preview()
	{
		// 预览用 DamageSkin.img/<id>/NoRed0|NoCri0 的字形，draw() 里按 selected_id 现取。
	}

	static bool draw_preview(int32_t skin, bool crit, Point<int16_t> at)
	{
#ifdef USE_NX
		nl::node dmg = nl::nx::Effect["DamageSkin.img"][std::to_string(skin)];
		if (!dmg) return false;
		nl::node glyph = crit ? dmg["NoCri0"] : dmg["NoRed0"];
		if (!glyph) return false;
		Charset cs(glyph, Charset::Alignment::LEFT);
		cs.draw("12345", DrawArgument(at));
		return true;
#endif
		return false;
	}

	void UIDamageSkinPicker::draw(float inter) const
	{
		UIDragElement<PosDAMAGESKINPICKER>::draw(inter);
		// 自绘深色底板 + 标题条替代被移除的 CN_50100 美术，避免串窗烧字。
		window_bg.draw(DrawArgument(position));
		title_bar.draw(DrawArgument(position));
		title.draw(position + Point<int16_t>(10, 4));
		hint.draw(position + Point<int16_t>(10, 20));

		// 预览区
		const Point<int16_t> preview_at = position + Point<int16_t>(MY_X, 46);
		if (selected_id != 0)
		{
			if (!draw_preview(selected_id, crit_preview, preview_at))
			{
				Text unavailable(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::DARKGREY, u8"该皮肤无预览字形");
				unavailable.draw(preview_at);
			}
		}
		else
		{
			Text idle(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::DARKGREY, u8"选中一个皮肤预览");
			idle.draw(preview_at);
		}

		my_label.draw(position + Point<int16_t>(MY_X, GRID_Y - 18));
		shop_label.draw(position + Point<int16_t>(SHOP_X, GRID_Y - 18));

		// 双栏 3x3 格：数字 + 使用中/价格标记
		auto draw_col = [&](const std::vector<int32_t>& ids, int32_t page, int16_t x0, bool shop) {
			const size_t begin = static_cast<size_t>(page) * PAGE_SIZE;
			for (int i = 0; i < PAGE_SIZE; ++i)
			{
				if (begin + i >= ids.size()) break;
				const int32_t id = ids[begin + i];
				const int16_t cx = x0 + static_cast<int16_t>((i % 3) * (CELL + 8));
				const int16_t cy = GRID_Y + static_cast<int16_t>((i / 3) * (CELL + 8));
				bool selected = (id == selected_id && shop == selected_is_shop);
				std::ostringstream os;
				os << (selected ? u8"▶" : u8"  ") << id;
				if (!shop && id == DamageSkinState::active()) os << u8" *";
				Text t(Text::Font::A11M, Text::Alignment::LEFT,
					selected ? Color::Name::YELLOW : Color::Name::WHITE, os.str());
				t.draw(position + Point<int16_t>(cx, cy));
			}
		};
		draw_col(my_ids, my_page, MY_X, false);
		draw_col(shop_ids, shop_page, SHOP_X, true);

		std::ostringstream pg;
		pg << u8"我的 " << (my_page + 1) << u8"/" << std::max<int32_t>(1, (static_cast<int32_t>(my_ids.size()) + PAGE_SIZE - 1) / PAGE_SIZE)
		   << u8"   商店 " << (shop_page + 1) << u8"/" << std::max<int32_t>(1, (static_cast<int32_t>(shop_ids.size()) + PAGE_SIZE - 1) / PAGE_SIZE);
		Text page_text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, pg.str());
		page_text.draw(position + Point<int16_t>(WIN_W / 2 - 60, WIN_H - 56));
	}

	void UIDamageSkinPicker::update()
	{
		UIDragElement<PosDAMAGESKINPICKER>::update();
		int32_t op = 0, skin = 0, mesos = 0; bool ok = false;
		if (DamageSkinState::take_last_result(op, ok, skin, mesos))
		{
			const char* what = op == 1 ? u8"应用" : u8"购买";
			hint.change_text(std::string(what) + " " + std::to_string(skin) + u8"：" + (ok ? u8"成功" : u8"失败"));
			purchase_armed = false;
			rebuild_lists();
		}
	}

	void UIDamageSkinPicker::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed) return;
		if (escape) deactivate();
	}

	Button::State UIDamageSkinPicker::button_pressed(uint16_t id)
	{
		switch (id)
		{
			case BtClose: deactivate(); break;
			case BtCrit: crit_preview = !crit_preview; break;
			case BtMyPrev: my_page = std::max<int32_t>(0, my_page - 1); break;
			case BtMyNext: my_page += 1; break;
			case BtShopPrev: shop_page = std::max<int32_t>(0, shop_page - 1); break;
			case BtShopNext: shop_page += 1; break;
			case BtApply:
				if (selected_id != 0) DamageSkinApplyPacket(selected_id).dispatch();
				break;
			case BtPurchase:
				if (selected_id == 0) break;
				if (!purchase_armed) { purchase_armed = true; hint.change_text(u8"再点一次确认购买"); }
				else DamageSkinPurchasePacket(selected_id).dispatch();
				break;
			default:
				if (id >= BtSlotMy && id < BtSlotMy + PAGE_SIZE) {
					const size_t idx = (id - BtSlotMy) + static_cast<size_t>(my_page) * PAGE_SIZE;
					if (idx < my_ids.size()) { selected_id = my_ids[idx]; selected_is_shop = false; purchase_armed = false; }
				} else if (id >= BtSlotShop && id < BtSlotShop + PAGE_SIZE) {
					const size_t idx = (id - BtSlotShop) + static_cast<size_t>(shop_page) * PAGE_SIZE;
					if (idx < shop_ids.size()) { selected_id = shop_ids[idx]; selected_is_shop = true; purchase_armed = false; }
				} else return Button::State::DISABLED;
				break;
		}
		return Button::State::NORMAL;
	}

	UIElement::Type UIDamageSkinPicker::get_type() const { return TYPE; }
}
