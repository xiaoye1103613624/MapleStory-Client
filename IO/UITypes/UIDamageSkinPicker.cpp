//////////////////////////////////////////////////////////////////////////////////
// UIDamageSkinPicker.cpp — 见 .h。430x360 原生 sprite UI（DamageSkinUI.img），
// 资源缺失时回退自绘灰框；双栏 MY/SHOP + 预览 + 翻页 + 暴击切换 + 购买确认。
// 数据流（DamageSkinState）与 opcode（Apply/Purchase Packet）完全不变。
//////////////////////////////////////////////////////////////////////////////////
#include "UIDamageSkinPicker.h"

#include "../UI.h"
#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h"
#include "../../Net/Packets/DamageSkinPackets.h"
#include "../../Graphics/Geometry.h"
#include "../../MapleStory.h"   // LOG：开窗里程碑（上线级 INFO）
#include "../../Util/UiAssetResolve.h"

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
		// —— 原生资源加载：独立 DamageSkinUI.img/DamageSkin（§3.1 转 key + probe 已落位）——
		// 43 个 canvas 全 ARGB8888，含 backgrnd 430x360 / 四态按钮 / PageArrow /
		// PreviewBackground/0-2 / check0/check1（orange-wz get_node_tree_json 实测）。
#ifdef USE_NX
		nl::node skin = nl::nx::UI["DamageSkinUI.img"]["DamageSkin"];
		nl::node bg = skin["backgrnd"];
		if (UiAssetResolve::usable(bg))
		{
			backgrnd = Texture(bg);
			has_native_assets = backgrnd.is_valid();
			if (has_native_assets)
			{
				// 以贴图真实尺寸为准（430x360），保持既有拖动/关闭行为。
				dimension = backgrnd.get_dimensions();
				dragarea = Point<int16_t>(dimension.x(), TITLE_H);
			}
		}
		if (!has_native_assets)
			LOG(LOG_WARN, "[DamageSkinPicker] DamageSkinUI.img/DamageSkin/backgrnd unavailable — gray-box fallback");

		if (has_native_assets)
		{
			// 预览底 3 帧（404x67）与暴击复选框（12x12）。
			for (int8_t i = 0; i < 3; ++i)
			{
				nl::node pb = skin["PreviewBackground"][std::to_string(i)];
				if (UiAssetResolve::usable(pb)) preview_bg[i] = Texture(pb);
			}
			nl::node c0 = skin["check0"], c1 = skin["check1"];
			if (UiAssetResolve::usable(c0)) check_off = Texture(c0);
			if (UiAssetResolve::usable(c1)) check_on = Texture(c1);

			// 翻页箭头：PageArrow/enabled/prev0-2 与 next0-2（13x15），缺帧用已有帧补齐。
			nl::node arrows = skin["PageArrow"]["enabled"];
			for (int8_t f = 0; f < 3; ++f)
			{
				nl::node p = arrows[std::string("prev") + std::to_string(f)];
				nl::node n = arrows[std::string("next") + std::to_string(f)];
				if (UiAssetResolve::usable(p)) arrow_prev[f] = Texture(p);
				if (UiAssetResolve::usable(n)) arrow_next[f] = Texture(n);
			}
			if (arrow_prev[0] && !arrow_prev[1]) arrow_prev[1] = arrow_prev[0];
			if (arrow_prev[0] && !arrow_prev[2]) arrow_prev[2] = arrow_prev[0];
			if (arrow_next[0] && !arrow_next[1]) arrow_next[1] = arrow_next[0];
			if (arrow_next[0] && !arrow_next[2]) arrow_next[2] = arrow_next[0];
		}
#endif

		if (!has_native_assets)
		{
			// 兜底：保留原 470x400 自绘灰框的尺寸策略，但常量改为 430x360 与文档对齐。
			dimension = Point<int16_t>(WIN_W, WIN_H);
			dragarea = Point<int16_t>(WIN_W, TITLE_H);
			window_bg = ColorBox(WIN_W, WIN_H, Color::Name::MINESHAFT, 0.95f);
			title_bar = ColorBox(WIN_W, TITLE_H, Color::Name::DARKGREY, 1.0f);
		}
		layout_policy = LayoutPolicy::SavedPosClamped;

		auto mk = [&](uint16_t id, int16_t x, int16_t y, int16_t w, int16_t h) {
			buttons[id] = std::make_unique<AreaButton>(Point<int16_t>(x, y), Point<int16_t>(w, h));
		};

		// —— 原生四态按钮：BtClose / BtApply / BtBuy / BtGo ——
		// try_maple_btn 传素材左上角，内部补 normal origin（MapleButton.cpp:45-50）。
		// 资源缺失时退回 AreaButton 命中区，保证按钮仍可点（不崩、不静默失效）。
		bool native_btns = false;
#ifdef USE_NX
		if (has_native_assets)
		{
			native_btns = true;
			// BtClose 12x12：标题条右上；BtApply/BtBuy 44x16、BtGo 31x16：底部操作带。
			auto place_btn = [&](uint16_t id, const char* name, int16_t x, int16_t y) {
				if (!try_maple_btn(buttons, id, skin[name], Point<int16_t>(x, y),
					std::string("[DamageSkinPicker] ") + name))
					native_btns = false;
			};
			place_btn(BtClose,  "BtClose", WIN_W - 18, 3);
			place_btn(BtApply,  "BtApply", MY_COLS[0], WIN_H - 30);
			place_btn(BtPurchase, "BtBuy", SHOP_COLS[0], WIN_H - 30);
			place_btn(BtGo,     "BtGo",   WIN_W / 2 - 16, WIN_H - 30);
		}
#endif
		if (!native_btns)
		{
			mk(BtClose, WIN_W - 20, 3, 16, 16);
			mk(BtApply, MY_COLS[0], WIN_H - 30, 44, 16);
			mk(BtPurchase, SHOP_COLS[0], WIN_H - 30, 44, 16);
			mk(BtGo, WIN_W / 2 - 16, WIN_H - 30, 31, 16);
		}

		// 暴击切换：check0/check1 贴图画在 BtCrit 命中区（AreaButton），draw 里按 crit_preview 选帧。
		mk(BtCrit, MY_COLS[0], ROWS[2] + CELL_H + 6, 12, 12);
		// MY/SHOP 各一组翻页箭头：13x15，AreaButton 命中 + 逐帧贴图。
		mk(BtMyPrev,  MY_COLS[0] - 18, ROWS[2] + CELL_H + 4, 13, 15);
		mk(BtMyNext,  MY_COLS[2] + CELL_W + 4, ROWS[2] + CELL_H + 4, 13, 15);
		mk(BtShopPrev, SHOP_COLS[0] - 18, ROWS[2] + CELL_H + 4, 13, 15);
		mk(BtShopNext, SHOP_COLS[2] + CELL_W + 4, ROWS[2] + CELL_H + 4, 13, 15);

		rebuild_lists();

		// 首次打开且未拖动过则按视口居中；用户手动摆位后不再干预。
		center_if_position_unset(dimension);
		LOG(LOG_INFO, "[DamageSkinPicker] opened; native_sprite=" << has_native_assets
			<< " dim=" << dimension.x() << "x" << dimension.y()
			<< " (430x360 target)");
	}

	void UIDamageSkinPicker::rebuild_lists()
	{
		my_ids.clear();
		shop_ids.clear();
		const auto& owned = DamageSkinState::owned();
		const auto& cat = DamageSkinState::catalog();
		for (int id : owned) if (id != 0) my_ids.push_back(id);
		for (const auto& e : cat) shop_ids.push_back(e.first);
		// 双栏各 9 个槽位按钮（点击选中 → 预览/应用/购买）；文档 40x44 3x3。
		for (int i = 0; i < PAGE_SIZE; ++i)
		{
			const int col = i % 3, row = i / 3;
			const int16_t mx = MY_COLS[col],   my = ROWS[row];
			const int16_t sx = SHOP_COLS[col], sy = ROWS[row];
			buttons[static_cast<uint16_t>(BtSlotMy + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(mx, my), Point<int16_t>(CELL_W, CELL_H));
			buttons[static_cast<uint16_t>(BtSlotShop + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(sx, sy), Point<int16_t>(CELL_W, CELL_H));
		}
	}

	void UIDamageSkinPicker::refresh_preview()
	{
		// 预览用 DamageSkin.img/<id>/NoRed0|NoCri0 的字形，draw() 里按 selected_id 现取。
	}

	static bool draw_preview(int32_t skin, bool crit, Point<int16_t> at, bool unit_only)
	{
#ifdef USE_NX
		nl::node dmg = nl::nx::Effect["DamageSkin.img"][std::to_string(skin)];
		if (!dmg) return false;
		nl::node glyph = crit ? dmg["NoCri0"] : dmg["NoRed0"];
		if (!glyph) return false;
		Charset cs(glyph, Charset::Alignment::LEFT);
		// 文档 §1.4：默认渲染 12345；单位筛选开则渲染 1.8K。
		cs.draw(unit_only ? "1.8K" : "12345", DrawArgument(at));
		return true;
#endif
		return false;
	}

	void UIDamageSkinPicker::draw(float inter) const
	{
		UIDragElement<PosDAMAGESKINPICKER>::draw(inter);

		if (has_native_assets)
		{
			// —— 原生 sprite 整窗底图（430x360 ARGB8888 真像素）——
			backgrnd.draw(DrawArgument(position));
			// 预览底 3 帧：默认取 0，暴击切换取 1，单位筛选取 2（均有则循环）。
			int pb = crit_preview ? 1 : (preview_unit ? 2 : 0);
			if (preview_bg[pb])
				preview_bg[pb].draw(DrawArgument(position + Point<int16_t>(13, 58)));
			// check0/check1：暴击切换复选框。
			const Point<int16_t> chk = position + Point<int16_t>(MY_COLS[0], ROWS[2] + CELL_H + 6);
			(crit_preview ? check_on : check_off).draw(DrawArgument(chk));
			// 翻页箭头逐帧：静止态取 frame 0（有动画帧时可扩展为按 tick 轮播）。
			auto arrow_at = [&](const Texture frames[3], int16_t x, int16_t y) {
				if (frames[0]) frames[0].draw(DrawArgument(position + Point<int16_t>(x, y)));
			};
			arrow_at(arrow_prev, MY_COLS[0] - 18, ROWS[2] + CELL_H + 4);
			arrow_at(arrow_next, MY_COLS[2] + CELL_W + 4, ROWS[2] + CELL_H + 4);
			arrow_at(arrow_prev, SHOP_COLS[0] - 18, ROWS[2] + CELL_H + 4);
			arrow_at(arrow_next, SHOP_COLS[2] + CELL_W + 4, ROWS[2] + CELL_H + 4);
		}
		else
		{
			// 兜底灰框（节点缺失不崩）。
			window_bg.draw(DrawArgument(position));
			title_bar.draw(DrawArgument(position));
			title.draw(position + Point<int16_t>(10, 2));
		}
		hint.draw(position + Point<int16_t>(10, TITLE_H + 2));

		// —— 预览字形（文档 12345 / 单位 1.8K）——
		const Point<int16_t> preview_at = position + Point<int16_t>(18, 60);
		if (selected_id != 0)
		{
			if (!draw_preview(selected_id, crit_preview, preview_at, preview_unit))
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

		my_label.draw(position + Point<int16_t>(MY_COLS[0], ROWS[0] - 18));
		shop_label.draw(position + Point<int16_t>(SHOP_COLS[0], ROWS[0] - 18));

		// 双栏 3x3 格：数字 + 使用中/选中标记。
		auto draw_col = [&](const std::vector<int32_t>& ids, int32_t page,
			const int16_t cols[3], bool shop) {
			const size_t begin = static_cast<size_t>(page) * PAGE_SIZE;
			for (int i = 0; i < PAGE_SIZE; ++i)
			{
				if (begin + i >= ids.size()) break;
				const int32_t id = ids[begin + i];
				const int16_t cx = cols[i % 3], cy = ROWS[i / 3];
				bool selected = (id == selected_id && shop == selected_is_shop);
				std::ostringstream os;
				os << (selected ? u8"▶" : u8"  ") << id;
				if (!shop && id == DamageSkinState::active()) os << u8" *";
				Text t(Text::Font::A11M, Text::Alignment::LEFT,
					selected ? Color::Name::YELLOW : Color::Name::WHITE, os.str());
				t.draw(position + Point<int16_t>(cx, cy));
			}
		};
		draw_col(my_ids, my_page, MY_COLS, false);
		draw_col(shop_ids, shop_page, SHOP_COLS, true);

		std::ostringstream pg;
		pg << u8"我的 " << (my_page + 1) << u8"/" << std::max<int32_t>(1, (static_cast<int32_t>(my_ids.size()) + PAGE_SIZE - 1) / PAGE_SIZE)
		   << u8"   商店 " << (shop_page + 1) << u8"/" << std::max<int32_t>(1, (static_cast<int32_t>(shop_ids.size()) + PAGE_SIZE - 1) / PAGE_SIZE);
		// 页码为 draw 期局部文本：draw() 是 const，不能在成员 Text 上调 change_text。
		Text page_text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, pg.str());
		page_text.draw(position + Point<int16_t>(WIN_W / 2 - 60, WIN_H - 26));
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
			case BtGo: rebuild_lists(); break; // 页码确认：仅重绘，无协议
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
