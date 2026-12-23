//////////////////////////////////////////////////////////////////////////////////
// UIDamageSkinPicker.cpp — 见 .h。430x360 原生 sprite UI（DamageSkinUI.img），
// 资源缺失时回退自绘灰框；双栏 MY/SHOP + 预览 + 翻页 + 暴击切换 + 购买确认。
// 数据流（DamageSkinState）与 opcode（Apply/Purchase Packet）完全不变。
//////////////////////////////////////////////////////////////////////////////////
#include "UIDamageSkinPicker.h"

#include "../UI.h"
#include "UINotice.h"   // UIYesNo：购买二次确认弹窗（对齐文档 damageskinpicker.cpp 的 CUtilDlg_YesNo）
#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h"
#include "../../Net/Packets/DamageSkinPackets.h"
#include "../../Graphics/Geometry.h"
#include "../../MapleStory.h"   // LOG：开窗里程碑（上线级 INFO）
#include "../../Util/UiAssetResolve.h"

#include <algorithm>
#include <map>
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
			// 全部用原版 ComputeHitRects 实测坐标（damageskinpicker.cpp:426,455-461）。
			auto place_btn = [&](uint16_t id, const char* name, int16_t x, int16_t y) {
				if (!try_maple_btn(buttons, id, skin[name], Point<int16_t>(x, y),
					std::string("[DamageSkinPicker] ") + name))
					native_btns = false;
			};
			place_btn(BtClose,  "BtClose", 411, 9);
			place_btn(BtApply,  "BtApply", APPLY_X, BTN_Y);
			place_btn(BtPurchase, "BtBuy", BUY_X, BTN_Y);
			place_btn(BtGo,     "BtGo",   GO_MY_X, GO_Y);
		}
#endif
		if (!native_btns)
		{
			mk(BtClose, 411, 9, 12, 12);
			mk(BtApply, APPLY_X, BTN_Y, 44, 16);
			mk(BtPurchase, BUY_X, BTN_Y, 44, 16);
			mk(BtGo, GO_MY_X, GO_Y, 31, 17);
		}
		// SHOP 侧 GO 按钮（原版 m_rcShopGo{219,330}）；native 资源只有一套 BtGo，复用。
		mk(BtShopGo, GO_SHOP_X, GO_Y, 31, 17);

		// 暴击切换（原版 m_rcCheck {37,41,14,14}）。
		mk(BtCrit, CHECK_X, CHECK_Y, 14, 14);
		// 单位皮肤筛选：原版两侧各一 {192,311}/{404,311} 12x12。
		mk(BtUnit, MY_CUSTOM_X, CUSTOM_Y, 12, 12);
		mk(BtShopUnit, SHOP_CUSTOM_X, CUSTOM_Y, 12, 12);
		// 预览背景循环箭头（原版 m_rcPrevBgArrow{169,37,13,15} / m_rcNextBgArrow{251,37}）。
		mk(BtPrevBg, PREV_BG_ARROW_X, PREV_BG_ARROW_Y, 13, 15);
		mk(BtNextBg, NEXT_BG_ARROW_X, PREV_BG_ARROW_Y, 13, 15);
		// MY/SHOP 翻页箭头：原版 m_rc*Prev/Next {..,311,13,15}。
		mk(BtMyPrev,  MY_PREV_X,  ARROW_Y, 13, 15);
		mk(BtMyNext,  MY_NEXT_X,  ARROW_Y, 13, 15);
		mk(BtShopPrev, SHOP_PREV_X, ARROW_Y, 13, 15);
		mk(BtShopNext, SHOP_NEXT_X, ARROW_Y, 13, 15);

		// 页码输入框（照 UIItemInventory.cpp:498-511 的验证方案）：数字输入 + 回车跳页。
		auto init_field = [&](Textfield& f, int16_t x) {
			f = Textfield(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::BLACK,
				Rectangle<int16_t>(Point<int16_t>(x, INPUT_Y), Point<int16_t>(x + INPUT_W, INPUT_Y + INPUT_H)), 2);
			f.set_digits_only(true);
			// 原版页码输入框初始为空（damageskinpicker.cpp:988-1014），只接收玩家输入；
			// 当前页码由 draw_page 画在翻页箭头中点，二者是两个独立控件，不可混用。
			f.change_text("");
			f.set_text_shift(Point<int16_t>(INPUT_W / 2, 0));
			f.center_text_vertically(INPUT_H);
		};
		init_field(my_page_input, MY_INPUT_X);
		init_field(shop_page_input, SHOP_INPUT_X);
		my_page_input.set_enter_callback([this](std::string) { apply_page_input(false); });
		shop_page_input.set_enter_callback([this](std::string) { apply_page_input(true); });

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
		// 单位皮肤筛选（原版 keep():529-552）：仅保留带 NoCustom 的皮肤。
		// 本端 DamageSkin.img 多数无 NoCustom 节点 → 若严格过滤会整栏空，故仅在
		// "该栏存在至少一个 NoCustom 皮肤"时才过滤，否则保持全量（宽容降级，不造假数据）。
		auto has_unit = [](int32_t id) -> bool {
#ifdef USE_NX
			nl::node dmg = nl::nx::Effect["DamageSkin.img"][std::to_string(id)];
			return dmg && dmg["NoCustom"];
#else
			return false;
#endif
		};
		auto any_unit = [&](const std::vector<int32_t>& ids) {
			for (int id : ids) if (id != 0 && has_unit(id)) return true;
			return false;
		};
		bool my_filter = preview_unit, shop_filter = shop_unit;
		// 先用未过滤集合判断该栏是否有 NoCustom，避免误清空。
		{
			std::vector<int32_t> tmpMy, tmpShop;
			for (int id : owned) if (id != 0) tmpMy.push_back(id);
			for (const auto& e : cat) tmpShop.push_back(e.first);
			if (!any_unit(tmpMy)) my_filter = false;
			if (!any_unit(tmpShop)) shop_filter = false;
		}
		for (int id : owned) if (id != 0 && (!my_filter || has_unit(id))) my_ids.push_back(id);
		for (const auto& e : cat) if (!shop_filter || has_unit(e.first)) shop_ids.push_back(e.first);
		last_owned_sig = owned.size();
		// 双栏各 9 个槽位按钮（点击选中 → 预览/应用/购买）；文档 40x44 3x3。
		for (int i = 0; i < PAGE_SIZE; ++i)
		{
			buttons[static_cast<uint16_t>(BtSlotMy + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(GRID_MY[i][0], GRID_MY[i][1]), Point<int16_t>(CELL_W, CELL_H));
			buttons[static_cast<uint16_t>(BtSlotShop + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(GRID_SHOP[i][0], GRID_SHOP[i][1]), Point<int16_t>(CELL_W, CELL_H));
		}
	}

	void UIDamageSkinPicker::refresh_preview()
	{
		// 预览用 DamageSkin.img/<id>/NoRed0|NoCri0 的字形，draw() 里按 selected_id 现取，
		// 因此这里无需缓存——无状态函数，保留仅为语义完整（契约 §1.4 的 RefreshPreview 对应点）。
	}

	void UIDamageSkinPicker::sync_page_fields()
	{
		// 原版：输入框是"跳转目标"输入控件，跳页/翻页后清空，不显示当前页。
		// 当前页码由 draw_page 画在翻页箭头中点（独立控件）。
		my_page_input.change_text("");
		shop_page_input.change_text("");
	}

	void UIDamageSkinPicker::apply_page_input(bool shop)
	{
		Textfield& f = shop ? shop_page_input : my_page_input;
		const std::string s = f.get_text();
		if (s.empty()) { sync_page_fields(); return; }
		int n = 0;
		try { n = std::stoi(s); } catch (...) { sync_page_fields(); return; }
		const size_t total = shop ? shop_ids.size() : my_ids.size();
		const int pages = std::max<int32_t>(1, (static_cast<int32_t>(total) + PAGE_SIZE - 1) / PAGE_SIZE);
		if (n > pages) n = pages;
		if (n > 0) {
			if (shop) shop_page = n - 1; else my_page = n - 1;
		}
		sync_page_fields();
	}

	namespace
	{
		// 格子缩略图（文档 damageskinpicker.cpp:779-807 DrawSkinGrid）：
		// 取 Effect/DamageSkin.img/<id>/NoRed0/8 那张字形当缩略图，缓存避免每帧构造。
		bool draw_thumb(int32_t skin, Point<int16_t> at, const Point<int16_t>& cell)
		{
#ifdef USE_NX
			static std::map<int32_t, Texture> cache;
			auto it = cache.find(skin);
			if (it == cache.end())
			{
				nl::node digit = nl::nx::Effect["DamageSkin.img"][std::to_string(skin)]["NoRed0"]["8"];
				if (!digit) return false;
				Texture tex(digit);
				if (!tex.is_valid()) return false;
				// 关键：Texture::draw 用 get_rectangle(origin,dim) 会按字形 origin 偏移
				// （伤害数字 origin 在底部），而本函数把坐标当"格子左上角"算。
				// 清零 origin 使其变成纯左上角贴图，对齐原版 BlitAt/CopyEx(x,y) 语义，
				// 否则缩略图被 origin 推向左上、画不到白格中心。
				tex.shift(tex.get_origin());
				it = cache.emplace(skin, std::move(tex)).first;
			}
			const Texture& tex = it->second;
			Point<int16_t> dim = tex.get_dimensions();
			if (dim.x() <= 0 || dim.y() <= 0) return false;
			// 按格子等比缩放并居中（格 40x44），留 2px 边距避免压线。
			float sx = static_cast<float>(cell.x() - 4) / dim.x();
			float sy = static_cast<float>(cell.y() - 4) / dim.y();
			float s = std::min(sx, sy);
			if (s > 1.0f) s = 1.0f; // 原版 :818 不放大，避免溢出压边框
			Point<int16_t> centered(at.x() + (cell.x() - static_cast<int16_t>(dim.x() * s)) / 2,
				at.y() + (cell.y() - static_cast<int16_t>(dim.y() * s)) / 2);
			tex.draw(DrawArgument(centered, s, s, 1.0f));
			return true;
#else
			return false;
#endif
		}
	}

	static bool draw_preview(int32_t skin, bool crit, Point<int16_t> at, bool unit_only)
	{
#ifdef USE_NX
		nl::node dmg = nl::nx::Effect["DamageSkin.img"][std::to_string(skin)];
		if (!dmg) return false;
		nl::node glyph = crit ? dmg["NoCri0"] : dmg["NoRed0"];
		if (!glyph) return false;
		// 本端 Charset::CENTER 有隐藏 bug：shift-=total/2 在绘制循环之后才执行，
		// 实际绘制仍从 args 起点向右（等同 LEFT）→ 字符串左上、被裁切。
		// 因此这里用 LEFT 逐字符自绘，自己算总宽并把起点左移半个串宽，实现真居中。
		// 与缩略图同理：Charset 内部 Texture::draw 会按字形 origin 偏移。
		// 逐字符从 node 构造 Texture 并 shift(origin) 清零，改成纯左上角逐字贴，
		// 自己算总宽居中——这样预览不再被 origin 往上推、也不再被裁切。
		struct G { Point<int16_t> origin; Point<int16_t> dim; Texture tex; };
		std::vector<G> glyphs;
		const std::string text = unit_only ? "1.8K" : "12345";
		int16_t total = 0;
		for (char c : text)
		{
			nl::node node = glyph[std::string(1, c)];
			if (!node) continue;
			Texture tex(node);
			if (!tex.is_valid()) continue;
			Point<int16_t> o = tex.get_origin();
			Point<int16_t> d = tex.get_dimensions();
			tex.shift(o); // 清零 origin → 纯左上角定位
			glyphs.push_back({ o, d, std::move(tex) });
			total += d.x() + 2;
		}
		if (glyphs.empty()) return false;
		int16_t px = at.x() - total / 2;
		for (auto& g : glyphs)
		{
			g.tex.draw(DrawArgument(Point<int16_t>(px, at.y()), 1.0f, 1.0f, 1.0f));
			px += g.dim.x() + 2;
		}
		return true;
#endif
		return false;
	}

	void UIDamageSkinPicker::draw(float inter) const
	{
		if (has_native_assets)
		{
			// —— 原生 sprite 整窗底图（430x360 ARGB8888 真像素）——
			backgrnd.draw(DrawArgument(position));
			// 预览底 3 帧由背景循环箭头切换（原版 m_nPreviewBg）；unwrap 用 crit/unit 兜底。
			int pb = preview_bg_frame;
			if (preview_bg[pb])
				preview_bg[pb].draw(DrawArgument(position + Point<int16_t>(PREVIEW_BG_X, PREVIEW_BG_Y)));
			// check0/check1：暴击切换复选框（原版 m_rcCheck {37,41}）。
			const Point<int16_t> chk = position + Point<int16_t>(CHECK_X, CHECK_Y);
			(crit_preview ? check_on : check_off).draw(DrawArgument(chk));
			// 单位筛选复选框（原版 MY {192,311}），用 check 帧表现开关态。
			(preview_unit ? check_on : check_off).draw(
				DrawArgument(position + Point<int16_t>(MY_CUSTOM_X, CUSTOM_Y)));
			// SHOP 侧单位筛选复选框（原版 {404,311}）。
			(shop_unit ? check_on : check_off).draw(
				DrawArgument(position + Point<int16_t>(SHOP_CUSTOM_X, CUSTOM_Y)));
			// 预览背景循环箭头（原版 m_rcPrevBgArrow{169,37}/m_rcNextBgArrow{251,37}），复用 PageArrow。
			if (arrow_prev[0]) arrow_prev[0].draw(DrawArgument(position + Point<int16_t>(PREV_BG_ARROW_X, PREV_BG_ARROW_Y)));
			if (arrow_next[0]) arrow_next[0].draw(DrawArgument(position + Point<int16_t>(NEXT_BG_ARROW_X, PREV_BG_ARROW_Y)));
			// 翻页箭头逐帧：静止态取 frame 0，坐标用原版 hitrect。
			auto arrow_at = [&](const Texture frames[3], int16_t x, int16_t y) {
				if (frames[0]) frames[0].draw(DrawArgument(position + Point<int16_t>(x, y)));
			};
			arrow_at(arrow_prev, MY_PREV_X, ARROW_Y);
			arrow_at(arrow_next, MY_NEXT_X, ARROW_Y);
			arrow_at(arrow_prev, SHOP_PREV_X, ARROW_Y);
			arrow_at(arrow_next, SHOP_NEXT_X, ARROW_Y);
		}
		else
		{
			// 兜底灰框（节点缺失不崩）。
			window_bg.draw(DrawArgument(position));
			title_bar.draw(DrawArgument(position));
			title.draw(position + Point<int16_t>(10, 2));
		}
		hint.draw(position + Point<int16_t>(10, TITLE_H + 2));

		// —— 预览字形：水平居中于预览区 ((22+408)/2=215)，垂直取预览底中线 —
		// 原版 DrawPreview :709-712 以 m_rcPreview 中心定位；draw_preview 内部自算字形总宽居中。
		const Point<int16_t> preview_at = position + Point<int16_t>(
			PREVIEW_X + PREVIEW_W / 2, PREVIEW_BG_Y + 67 / 2 - 8);
		if (selected_id != 0)
		{
			if (!draw_preview(selected_id, crit_preview, preview_at, preview_unit))
			{
				Text unavailable(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::DARKGREY, u8"该皮肤无预览字形");
				unavailable.draw(preview_at);
			}
		}
		else
		{
			Text idle(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::DARKGREY, u8"选中一个皮肤预览");
			idle.draw(preview_at);
		}

		// 底图 backgrnd 已烘焙英文栏标题（MY DAMAGE SKINS / DAMAGE SKIN SHOP），
		// 不再叠加中文 my_label/shop_label，否则两行字重叠成白色糊块（真机图2反馈）。

		// 双栏 3x3 格：皮肤缩略图（DamageSkin.img/<id>/NoRed0/8）+ 使用中/选中标记。
		auto draw_col = [&](const std::vector<int32_t>& ids, int32_t page,
			const int16_t (&grid)[9][2], bool shop) {
			const size_t begin = static_cast<size_t>(page) * PAGE_SIZE;
			for (int i = 0; i < PAGE_SIZE; ++i)
			{
				if (begin + i >= ids.size()) break;
				const int32_t id = ids[begin + i];
				const int16_t cx = grid[i][0], cy = grid[i][1];
				bool selected = (id == selected_id && shop == selected_is_shop);
				const Point<int16_t> cellpos = position + Point<int16_t>(cx, cy);
				if (!draw_thumb(id, cellpos, Point<int16_t>(CELL_W, CELL_H)))
				{
					// 无字形：最小回退，画 id 文本（不再铺满黄字价格）。
					Text t(Text::Font::A11M, Text::Alignment::CENTER,
						Color::Name::GRAY, std::to_string(id));
					t.draw(cellpos + Point<int16_t>(0, CELL_H / 2 - 8));
				}
				// 选中标记：放格子右上角小三角，不再用大号黄字"▶"压住缩略图（真机图2反馈）。
				if (selected || (!shop && id == DamageSkinState::active()))
				{
					Text mark(Text::Font::A11M, Text::Alignment::RIGHT,
						Color::Name::DARKGREY, selected ? u8"◀" : u8"·");
					mark.draw(cellpos + Point<int16_t>(CELL_W - 10, -2));
				}
			}
		};
		draw_col(my_ids, my_page, GRID_MY, false);
		draw_col(shop_ids, shop_page, GRID_SHOP, true);

		// —— 页码：原版每侧独立画在 prev/next 箭头中点 (:950-986)，不是底部合成一行 ——
		auto draw_page = [&](int32_t shown, size_t total, int16_t prevx, int16_t nextx) {
			const int32_t pages = std::max<int32_t>(1, (static_cast<int32_t>(total) + PAGE_SIZE - 1) / PAGE_SIZE);
			// 原版白字+黑描边，本端 Text 无描边 API；浅色底图用 BLACK 保证可见。
			Text pt(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::BLACK,
				std::to_string(shown) + "/" + std::to_string(pages));
			// midX = 两箭头中心的中点（Text CENTER 以传入 x 为文本中心）。
			// y：箭头贴图 y=311 高15 → 视觉中心 318.5；本端 Text 传入 y 是基线，
			// 墨迹在 y-bt（A11M bt≈9）→ 基线取 318+4=322 使墨迹中心落在箭头中线，
			// 与箭头同水平（真机反馈旧值 311 偏下，实为两套定位语义差）。
			const int16_t midx = static_cast<int16_t>((prevx + nextx + 13) / 2);
			pt.draw(position + Point<int16_t>(midx, ARROW_Y + 7 + 4));
		};
		draw_page(my_page + 1, my_ids.size(), MY_PREV_X, MY_NEXT_X);
		draw_page(shop_page + 1, shop_ids.size(), SHOP_PREV_X, SHOP_NEXT_X);

		// 页码输入框（原版 [id][GO] 的 [id]）：直接画在底图烘焙的白框内，
		// 数字来自 Textfield（含聚焦光标），回车跳页由 set_enter_callback 处理。
		// bounds 已在 update() 刷成绝对坐标，draw 传 0 避免二次叠加 position。
		my_page_input.draw(Point<int16_t>(0, 0));
		shop_page_input.draw(Point<int16_t>(0, 0));

		// 关键：按钮必须在整窗底图/预览/页码之后画。
		// 之前先调父类 draw（=draw_buttons）再画 backgrnd，不透明底图把按钮全盖住，
		// 导致 APPLY/PURCHASE/GO/翻页箭头看得见命中却看不见贴图。
		// 这里手动只推进 sprites + 画 buttons（父类 draw 的等价，但顺序正确）。
		draw_buttons(inter);
	}

	void UIDamageSkinPicker::update()
	{
		UIDragElement<PosDAMAGESKINPICKER>::update();
		// 带参 update：把 bounds 刷新到输入框当前的绝对屏幕位置（窗口可拖动），
		// 同时推进光标闪烁；否则 send_cursor 用绝对坐标判相对 bounds 会错位。
		my_page_input.update(position + Point<int16_t>(MY_INPUT_X, INPUT_Y), Point<int16_t>(INPUT_W, INPUT_H));
		shop_page_input.update(position + Point<int16_t>(SHOP_INPUT_X, INPUT_Y), Point<int16_t>(INPUT_W, INPUT_H));
		int32_t op = 0, skin = 0, mesos = 0; bool ok = false;
		if (DamageSkinState::take_last_result(op, ok, skin, mesos))
		{
			const char* what = op == 1 ? u8"应用" : u8"购买";
			hint.change_text(std::string(what) + " " + std::to_string(skin) + u8"：" + (ok ? u8"成功" : u8"失败"));
			purchase_armed = false;
			rebuild_lists();
		}
		// 数据驱动刷新：服务端购买成功先发 RESULT 再发 INVENTORY（DamageSkinPurchaseHandler:38-40），
		// 上面的 rebuild 用的是旧 owned。这里每帧检测 owned 数量签名变化，
		// INVENTORY 包晚到（set_inventory 更新 DamageSkinState）时自动重建 → 新皮肤即时进 MY 栏。
		const size_t sig = DamageSkinState::owned().size();
		if (sig != last_owned_sig)
		{
			last_owned_sig = sig;
			rebuild_lists();
		}
	}

	void UIDamageSkinPicker::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed) return;
		if (escape) deactivate();
	}

	Cursor::State UIDamageSkinPicker::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 页码输入框优先命中（照 UIItemInventory.cpp:1575）：点击设焦点，
		// Textfield::set_state(FOCUSED) 内部已调 UI::focus_textfield，字符键由全局通道写入。
		if (Cursor::State s = my_page_input.send_cursor(cursorpos, clicked); s != Cursor::State::IDLE)
			return s;
		if (Cursor::State s = shop_page_input.send_cursor(cursorpos, clicked); s != Cursor::State::IDLE)
			return s;
		return UIDragElement<PosDAMAGESKINPICKER>::send_cursor(clicked, cursorpos);
	}

	Button::State UIDamageSkinPicker::button_pressed(uint16_t id)
	{
		switch (id)
		{
			case BtClose: deactivate(); break;
			case BtCrit: crit_preview = !crit_preview; break;
			case BtUnit: preview_unit = !preview_unit; break; // 单位皮肤 12345↔1.8K
			case BtShopUnit: shop_unit = !shop_unit; rebuild_lists(); break; // SHOP 侧单位筛选
			case BtPrevBg: preview_bg_frame = (preview_bg_frame + 2) % 3; break; // 背景 0←2 循环
			case BtNextBg: preview_bg_frame = (preview_bg_frame + 1) % 3; break; // 背景 0→1→2
			case BtMyPrev: my_page = std::max<int32_t>(0, my_page - 1); sync_page_fields(); break;
			case BtMyNext: my_page += 1; sync_page_fields(); break;
			case BtShopPrev: shop_page = std::max<int32_t>(0, shop_page - 1); sync_page_fields(); break;
			case BtShopNext: shop_page += 1; sync_page_fields(); break;
			case BtGo: apply_page_input(false); break;      // MY 页码跳页
			case BtShopGo: apply_page_input(true); break;   // SHOP 页码跳页
			case BtApply:
				if (selected_id != 0) DamageSkinApplyPacket(selected_id).dispatch();
				break;
			case BtPurchase:
				if (selected_id == 0) break;
			{
				// 对齐文档：购买先查目录价、弹 YesNo 二次确认，YES 才发包；服务端 gainMeso 扣款。
				// UIYesNo 回调延迟触发——只捕获取 id 值发包，绝不碰 this 成员（避 UAF）。
				const int32_t sid = selected_id;
				auto pit = DamageSkinState::catalog().find(sid);
				const int64_t price = (pit == DamageSkinState::catalog().end()) ? 10000000LL : pit->second;
				std::ostringstream msg;
				msg << u8"购买伤害皮肤 " << sid << u8"，花费 " << price << u8" 游戏币？";
				UI::get().emplace<UIYesNo>(msg.str(), [sid](bool yes) {
					if (yes) DamageSkinPurchasePacket(sid).dispatch();
				});
				purchase_armed = false;
				break;
			}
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
