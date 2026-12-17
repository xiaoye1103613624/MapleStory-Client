//////////////////////////////////////////////////////////////////////////////////
// 窗口内商城（方案 C）实现。见 UIWindowCashShop.h 顶部的证据来源说明。
//////////////////////////////////////////////////////////////////////////////////
#include "UIWindowCashShop.h"

#include "../UI.h"
#include "../Window.h"
#include "../KeyAction.h"
#include "../Components/AreaButton.h"
#include "UINotice.h"   // 2026-12-17：UIOk 购买结果弹窗

#include "../../Gameplay/Stage.h"
#include "../../Character/Player.h"
#include "../../Constants.h"
#include "../../Graphics/DrawArgument.h"
#include "../../Graphics/Geometry.h"
#include "../../Util/Locale.h"
#include "../../Util/Misc.h"

#include "../../Net/Packets/CashShopWindowPackets.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cctype>
#include <sstream>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// ---------- 上线级节点日志前缀（功能闭环后保留，无临时 DBG 标记） ----------
		constexpr const char* LOG_TAG = "[WindowCashShop]";

		std::string buy_code_text(int8_t code)
		{
			switch (static_cast<UIWindowCashShop::BuyCode>(code))
			{
			case UIWindowCashShop::BuyCode::OK:              return Locale::text("windowcashshop.buy_ok");
			case UIWindowCashShop::BuyCode::NO_CASH:         return Locale::text("windowcashshop.buy_no_cash");
			case UIWindowCashShop::BuyCode::UNKNOWN_ITEM:    return Locale::text("windowcashshop.buy_unknown");
			case UIWindowCashShop::BuyCode::INVENTORY_FULL:  return Locale::text("windowcashshop.buy_inv_full");
			case UIWindowCashShop::BuyCode::NOT_ON_SALE:     return Locale::text("windowcashshop.buy_not_on_sale");
			case UIWindowCashShop::BuyCode::BUSY:            return Locale::text("windowcashshop.buy_busy");
			case UIWindowCashShop::BuyCode::BAD_CART:        return Locale::text("windowcashshop.buy_bad_cart");
			default:                                         return Locale::text("windowcashshop.buy_failed");
			}
		}

		std::string format_cash(int32_t value)
		{
			std::ostringstream oss;
			oss << value;
			return oss.str();
		}

		// 2026-12-17："花费"前缀。live 部署常只换 exe、不同步 locale，
		// 新加的 windowcashshop.spent_prefix 键在旧 locale 里不存在会回显 key 名
		// （用户真机弹窗显示 "windowcashshop.spent_prefix" 即此因）。故优先查 locale，
		// 缺失时按当前语言回退字面量，彻底避免回显原始 key。
		std::string spent_prefix()
		{
			const std::string key = "windowcashshop.spent_prefix";
			if (Locale::get().has(key))
				return Locale::text(key);
			return Locale::get().language() == "zh-CN" ? std::string("花费") : std::string("Spent");
		}

		// 2026-12-17 用户真机：预览背景梯子整体再右移9px、下移3px；
		// 角色脚底 preview_feet_art 用同一 DX/DY 同步，保持梯子对齐。
		constexpr int16_t PREVIEW_BG_DX = 9;
		constexpr int16_t PREVIEW_BG_DY = 11;

		// 一级 tab 平铺：n 个 tab 均分整条 tab 带（横跨窗口），返回第 i 个的 {x, w}。
		// 2026-12-09 修复"皮肤 tab 点不到"：旧代码固定 134px 步进，7 个 tab 时第 6 个
		// x=682、右缘 814 超出 760 宽窗口 → 皮肤(9) tab 被裁、命中区也在窗口外。
		struct TabRect { int16_t x, w; };
		// 2026-12-09 二次校正：用户反馈"看着都模糊/名称重叠"。根因=整张 34px 贴图被拉伸到
		// 平分宽度(100+px)。参考包 cashshopwnd.cpp 一级 tab 是固定 kTabW=132、二级用 3-slice
		// （左右 cap 原样 + 中间 1px 填充列拉伸），不是整张拉。这里一级改固定宽 100、二级固定宽
		// 92，超出的 tab 不铺满（文档并未要求必须铺满整条）；贴图 1:1 画，不再模糊。
		static TabRect tab_strip(int i, int n, int16_t wnd_w)
		{
			// 2026-12-09 对齐图1最终方案：一级 tab 平铺整条带（8..wnd_w-8），
			// 不再固定 100 宽——固定宽使完整中文名被 clip 成省略号。
			if (n <= 0)
				return { 8, 100 };
			const int16_t avail = static_cast<int16_t>(wnd_w - 16);
			const int16_t w = static_cast<int16_t>(avail / n);
			return { static_cast<int16_t>(8 + i * w), w };
		}

		// 名称裁剪：按显示宽度估算，中文 A11M 约 12px/字、ASCII 约 7px。
		// 2026-12-09 对齐图1：一级 tab 名字多为 2-3 个中文字，平铺后宽度足够，
		// 不再按固定 34px 裁成省略号。
		static std::string clip_name(const std::string& s, int16_t maxw)
		{
			int16_t w = 0;
			size_t cut = s.size();
			for (size_t i = 0; i < s.size();)
			{
				const unsigned char c = static_cast<unsigned char>(s[i]);
				const size_t clen = (c < 0x80) ? 1 : ((c & 0xE0) == 0xC0 ? 2 : 3);
				const int16_t cw = (clen == 1) ? 7 : 12;
				if (w + cw > maxw) { cut = i; break; }
				w += cw;
				i += clen;
			}
			if (cut >= s.size()) return s;
			return s.substr(0, cut) + u8"…";
		}

		// 2026-12-10 图2对齐：一级 tab 名按 legacy_tab 映射（服务端 taxonomy 无 tab 父节点，
		// 只有平级 cat；旧代码错把第一个 cat 名当 tab 名 → 显示"帽子/传递/美容"而非图2的
		// "装备/消耗/设置/宠物/礼包/皮肤/玩法"）。DB 实测 7 组 tab 如下。
		static const char* tab_display_name(int8_t tab)
		{
			switch (tab)
			{
			case 2:  return u8"装备";
			case 3:  return u8"消耗";
			case 5:  return u8"设置";
			case 6:  return u8"宠物";
			case 7:  return u8"礼包";
			case 9:  return u8"皮肤";
			case 11: return u8"玩法";
			default: return nullptr;
			}
		}

		// 3-slice 拉伸 tab 板到任意宽度：左 cap 10px 原样 + 中间 x=20 的 1px 列重复
		// + 右 cap 6px 原样。来自参考包 DrawSubTab:2720-2734 / kSubCapL/R/FillX。
		// 不能用整张 34px 贴图直接拉到 100+px（会糊），也不能 1:1 只画 34px（名字不够宽）。
		static void draw_tabsliced(const Texture& t, const Point<int16_t>& pos, int16_t w)
		{
			// Range=(top,bottom)/(left,right) 裁源图两侧；stretch Point 指定目标绘制宽高。
			// 左 cap：裁掉右边只剩 CAP_L 列；中列：裁到只剩 FILL_X 那 1 列再 stretch 到 midw；
			// 右 cap：裁掉左边只剩 CAP_R 列。
			if (!t || w <= 16)
				return;
			constexpr int16_t CAP_L = 10, CAP_R = 6, FILL_X = 20;
			const int16_t srcw = t.width(), srch = t.height();
			// 左 cap：horizontal range 裁右 (srcw-CAP_L)
			t.draw(DrawArgument(pos), Range<int16_t>(0, 0), Range<int16_t>(0, srcw - CAP_L));
			// 中间填充列：只留 FILL_X 所在 1px，stretch 到 midw 宽
			const int16_t midw = static_cast<int16_t>(w - CAP_L - CAP_R);
			if (midw > 0 && FILL_X < srcw)
			{
				const int16_t left_cut = FILL_X;
				const int16_t right_cut = static_cast<int16_t>(srcw - FILL_X - 1);
				t.draw(DrawArgument(pos + Point<int16_t>(CAP_L, 0), Point<int16_t>(midw, srch)),
				       Range<int16_t>(0, 0), Range<int16_t>(left_cut, right_cut));
			}
			// 右 cap：裁左 (srcw-CAP_R)
			t.draw(DrawArgument(pos + Point<int16_t>(static_cast<int16_t>(w - CAP_R), 0)),
			       Range<int16_t>(0, 0), Range<int16_t>(srcw - CAP_R, 0));
		}

		// ASCII 大小写不敏感子串（搜索仅本地过滤，不发协议）。
		bool ascii_contains_ci(const std::string& haystack, const std::string& needle)
		{
			if (needle.empty())
				return true;
			if (haystack.size() < needle.size())
				return false;
			const auto lower = [](unsigned char c) -> unsigned char
			{
				return static_cast<unsigned char>(std::tolower(c));
			};
			return std::search(haystack.begin(), haystack.end(), needle.begin(), needle.end(),
			                   [&lower](char a, char b) { return lower(a) == lower(b); }) != haystack.end();
		}
	}

	// ============================================================
	// 构造 / 析构
	// ============================================================
	UIWindowCashShop::UIWindowCashShop()
	{
#ifdef USE_NX
		nl::node CashShop = nl::nx::UI["CashShop.img"];
		nl::node Base = CashShop["Base"];
		// WndBg 由用户 probe 确认 760×495，已导入 live CashShop.img。
		nl::node wndbg = Base["WndBg"];
		if (wndbg)
			wnd_bg = Texture(wndbg);
		else if (Base["backgrnd"])
			wnd_bg = Texture(Base["backgrnd"]);   // 退化：老包用 backgrnd

		// 活体预览三背景：Base/Preview/0..2（probe 212×165）。
		nl::node Preview = Base["Preview"];
		for (size_t i = 0; i < 3; ++i)
		{
			if (Preview[static_cast<int>(i)])
				preview_bg[i] = Texture(Preview[static_cast<int>(i)]);
		}

		// BtBuy/BtCart 四态 76×18（probe 已确认）。
		// 2026-12-10 修"按钮点击没效果"：旧用 MapleButton(src,x,y)（把(x,y)当anchor，
		// 命中区按 origin 偏移），与 bt_buy_tex 画在 top-left 错位，且 draw_buttons 会重复画。
		// 改用 AreaButton 作纯命中区（无贴图、top-left 精确），贴图只由 bt_buy_tex 画一次。
		auto make_btn = [&](uint16_t id, nl::node, int16_t x, int16_t y, const char* site)
		{
			(void)site;
			buttons[id] = std::make_unique<AreaButton>(Point<int16_t>(x, y), Point<int16_t>(76, 18));
		};
		// 2026-11-30 对齐参考包：Buy 按钮 y=469（footer band），x=583/665。
		make_btn(BT_BUY, Base["BtBuy"], 583, 469, "BtBuy");
		make_btn(BT_CART, Base["BtCart"], 665, 469, "BtCart");
		// 2026-12-09：同时保存 normal 帧 Texture，draw 里直接画（确保按钮真机可见）。
		if (Base["BtBuy"]["normal"])  bt_buy_tex = Texture(Base["BtBuy"]["normal"]);
		if (Base["BtCart"]["normal"]) bt_cart_tex = Texture(Base["BtCart"]["normal"]);

		// 2026-12-01 UI 纠偏：cashshop-window 文档规定关闭钮用 Basic.img/BtClose。
		// 旧代码读 Basic.img/close_btn —— orange-wz probe live 确认该节点不存在，
		// 导致关闭钮静默缺失（cpp:114 旧 LOG_WARN）。BtClose/normal/0 = 12×12 实测存在。
		nl::node close = nl::nx::UI["Basic.img"]["BtClose"];
		if (close)
			buttons[BT_CLOSE] = std::make_unique<MapleButton>(close, WND_W - 24, 4);
		else
			LOG(LOG_WARN, LOG_TAG << " Basic.img/BtClose unavailable");

		// 焦点灯两态：优先 CashShop.img/Base/FocusLight（如存在），否则纯色块兜底。
		nl::node focus = Base["FocusLight"];
		if (focus)
		{
			if (focus["Fill"])  focus_fill = Texture(focus["Fill"]);
			if (focus["Border"]) focus_border = Texture(focus["Border"]);
		}
		// 2026-11-30：现金道具角标。商城商品均为现金道具，图标右下叠 CashItem/0。
		if (CashShop["CashItem"]["0"])
			cash_badge = Texture(CashShop["CashItem"]["0"]);

		// 2026-12-01 窗口商城 UI 资源纠偏（README.md:91-94 / cashshopwnd.cpp:2157-2197）：
		// 已删除原生商城节点 CSList/ItemIcon(72×72 黄边井)、CSList/Base(200×80 价格条)、
		// CSTab/Tab/1..9(508×78 原生tab带) 的加载 —— 它们不属于窗口商城，是真机截图里
		// 「窗口商城错用原生商城UI」的直接来源。底板 WndBg 已烘焙白格井/价格条/tab带，
		// 一次 blit 即供全部 chrome，无需再叠加任何原生格子或tab素材。
		// 二级分类板改用文档规定节点：UIWindow.img/Item/New/Tab0|Tab1（orange-wz probe
		// live 实测 34×18 / 34×19 均存在）。
		nl::node item_new = nl::nx::UI["UIWindow.img"]["Item"]["New"];
		if (item_new["Tab0"]["0"]) subtab_bg[0] = Texture(item_new["Tab0"]["0"]);
		if (item_new["Tab1"]["0"]) subtab_bg[1] = Texture(item_new["Tab1"]["0"]);
		if (!subtab_bg[0] || !subtab_bg[1])
			LOG(LOG_WARN, LOG_TAG << " UIWindow.img/Item/New/Tab0|Tab1 unavailable; fallback to plate band");
#endif

		// 网格滚动条（参考包 VScr4 的客户端等价物）：本端 Slider 抽象掉贴图，
		// 用 DEFAULT_SILVER 类型即可；位置落在网格右缘。
		grid_slider = Slider(Slider::Type::DEFAULT_SILVER,
		                     Range<int16_t>(CELL_Y0, CELL_Y0 + GRID_ROWS * CELL_H),
		                     CELL_X0 + GRID_COLS * CELL_W + 2, GRID_ROWS, 1,
		                     [&](bool upwards)
		                     {
			                        const int16_t shift = upwards ? -1 : 1;
			                        const int16_t max_offset = static_cast<int16_t>(
				                        std::max<int>(0, static_cast<int>(visible_rows.size()) - GRID_SLOTS));
			                        scroll_offset = std::clamp<int16_t>(
				                        static_cast<int16_t>(scroll_offset + shift), 0, max_offset);
		                     });

		// 搜索框（本地 ASCII 子串过滤）。
		// 2026-12-14 命中区与可见凹陷框对齐：凹陷框 draw 在 (296,78) 254×15，
		// 旧命中区 (296,73)..(550,88) 与可见框 y78..93 错位 5px（点上半截不聚焦）。
		search_field = Textfield(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
		                         Rectangle<int16_t>(296, 78, 296 + 254, 78 + 15), 24, 12);
		search_field.set_text_callback([&]() { search_query = search_field.get_text(); rebuild_visible_rows(); });
		// 2026-12-14 回车本地搜索：实时过滤已有，回车把当前输入固化并重算、失焦。
		// Textfield::send_key(ACTION,RETURN) 调 onreturn（GraphicsGL/UI.cpp:346-351）。
		search_field.set_enter_callback([&](const std::string& t) {
			search_query = t;
			rebuild_visible_rows();
			search_field.set_state(Textfield::State::NORMAL);
		});

		// 文本。
		cash_label = Text(Text::Font::A11B, Text::Alignment::LEFT, Color::Name::MINESHAFT);
		status_label = Text(Text::Font::A11B, Text::Alignment::LEFT, Color::Name::MINESHAFT);
		cart_label = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::MINESHAFT);
		empty_label = Text(Text::Font::A11B, Text::Alignment::CENTER, Color::Name::MINESHAFT,
		                   Locale::text("windowcashshop.no_items"));
		loading_label = Text(Text::Font::A11B, Text::Alignment::CENTER, Color::Name::MINESHAFT,
		                     Locale::text("windowcashshop.loading"));

		// 底板尺寸 / 拖拽区（标题条 20px）。
		dimension = Point<int16_t>(WND_W, WND_H);
		dragarea = Point<int16_t>(WND_W, 20);
		center_if_position_unset(dimension);   // 首次打开居中；用户拖过则尊重保存位置
		clamp_drag_position();

		// 购物车槽位命中区（AreaButton 便于复用按钮状态机；逻辑双击 pin）。
		for (int16_t i = 0; i < CART_MAX; ++i)
		{
			const int16_t col = i % CART_COLS;
			const int16_t row = i / CART_COLS;
			buttons[BT_CART_SLOT0 + i] = std::make_unique<AreaButton>(
				Point<int16_t>(CART_X0 + col * (CART_BOX + CART_GAP),
				               CART_Y0 + row * (CART_BOX + CART_GAP)),
				Point<int16_t>(CART_BOX, CART_BOX));
		}

		// 预览背景切换三钮（小 AreaButton，落在预览井右上）。
		for (uint8_t i = 0; i < 3; ++i)
		{
			buttons[BT_PREVIEW_BG0 + i] = std::make_unique<AreaButton>(
				Point<int16_t>(PREVIEW_X + PREVIEW_W - 48 + i * 15, PREVIEW_Y - 12), // 2026-12-14 命中同步下移
				Point<int16_t>(14, 14));
		}

		// 焦点灯切换钮。
		buttons[BT_FOCUS] = std::make_unique<AreaButton>(
			Point<int16_t>(PREVIEW_X - 22, PREVIEW_Y + 4), Point<int16_t>(16, 16));

		// 预览沙盒（照搬 UICashShop 的 init_preview_sandbox）。
		init_preview_sandbox();

		status_message = Locale::text("windowcashshop.loading"); status_loading_ticks = SDL_GetTicks();

		// 开场请求：分类索引 + 余额（服务端回 RESP_INDEX + RESP_CASH）。
		CashShopWindowRequestCatalogPacket().dispatch();
		LOG(LOG_INFO, LOG_TAG << " window opened; REQUEST_CATALOG sent");
	}

	UIWindowCashShop::~UIWindowCashShop()
	{
		clear_tooltip();
		CashShopWindowSync::clear();
		LOG(LOG_DEBUG, LOG_TAG << " window destroyed");
	}

	// ============================================================
	// 数据落地（主线程，由 CashShopWindowSync::pump 调用）
	// ============================================================
	void UIWindowCashShop::apply_open(const int32_t in_cash[3])
	{
		for (int i = 0; i < 3; ++i)
			cash[i] = in_cash[i];
		LOG(LOG_INFO, LOG_TAG << " OPEN NX=" << cash[0] << " Maple=" << cash[1] << " Prepaid=" << cash[2]);
	}

	void UIWindowCashShop::apply_cash(const int32_t in_cash[3])
	{
		for (int i = 0; i < 3; ++i)
			cash[i] = in_cash[i];
		LOG(LOG_DEBUG, LOG_TAG << " CASH refreshed");
	}

	void UIWindowCashShop::rebuild_cat_buttons()
	{
		// 2026-12-09 对齐图1：二级命中区与 draw_index_tabs 同口径——粉红带(y46..68)内
		// 按当前 active_tab 的分类数平分全宽，不再是固定 92。
		for (uint16_t id = BT_CAT0; id < BT_CAT_MAX; ++id)
			buttons.erase(id);
		int16_t cat_count = 0;
		for (const auto& e : indices) if (e.tab == active_tab) ++cat_count;
		if (cat_count > 0)
		{
			const int16_t cw = static_cast<int16_t>((WND_W - 16) / cat_count);
			int16_t ri = 0;
			for (const auto& e : indices)
			{
				if (e.tab != active_tab || ri >= BT_CAT_MAX - BT_CAT0)
					continue;
				const int16_t x = static_cast<int16_t>(8 + ri * cw);
				buttons[static_cast<uint16_t>(BT_CAT0 + ri)] = std::make_unique<AreaButton>(
					Point<int16_t>(x, 46), Point<int16_t>(cw, 21));
				++ri;
			}
		}
	}

	void UIWindowCashShop::apply_index(const std::vector<CashShopWindowIndexRow>& rows)
	{
		// INDEX 到达即清 buckets 重建（参考包 :3388-3407 同语义）。
		buckets.clear();
		loaded_buckets.clear();
		indices.clear();
		indices.reserve(rows.size());
		for (const auto& r : rows)
		{
			IndexEntry e;
			e.tab = r.tab;
			e.cat = r.cat;
			e.count = r.count;
			// 2026-11-30：INDEX 协议无 name，从已到的 taxonomy 按 legacyTab/legacyCat 回填。
			for (const auto& tx : taxonomy)
			{
				if (tx.legacyTab == r.tab && tx.legacyCat == r.cat && !tx.name.empty())
				{
					e.name = tx.name;
					break;
				}
			}
			indices.push_back(std::move(e));
		}
		index_received = true;

		// 2026-11-30 P0：为每个一级 tab 创建可点击命中区（原实现只处理 button_pressed
		// 却从未创建 BT_INDEX0 按钮 → 无法点击切换分类）。tab 数量随服务端 INDEX 动态。
		for (uint16_t id = BT_INDEX0; id < BT_INDEX_MAX; ++id)
			buttons.erase(id);
		// 与 draw_index_tabs 一致：按不同 tab 数平铺整窗宽（修复皮肤 tab 命中区在窗口外）。
		int16_t tab_count = 0;
		int8_t seen_tab[32] = { 0 };
		for (const auto& e : indices)
		{
			bool dup = false;
			for (int16_t k = 0; k < tab_count; ++k) if (seen_tab[k] == e.tab) { dup = true; break; }
			if (!dup && tab_count < 32) seen_tab[tab_count++] = e.tab;
		}
		int8_t last_tab = -1;
		size_t ti = 0;
		for (const auto& e : indices)
		{
			if (e.tab == last_tab || ti >= BT_INDEX_MAX - BT_INDEX0)
				continue;
			last_tab = e.tab;
			const TabRect tr = tab_strip(static_cast<int>(ti), tab_count, WND_W);
			buttons[static_cast<uint16_t>(BT_INDEX0 + ti)] = std::make_unique<AreaButton>(
				Point<int16_t>(tr.x, 25), Point<int16_t>(tr.w, 17));
			++ti;
		}
		rebuild_cat_buttons();

		// 选第一个可用的分类作为默认活动分类。
		if (!indices.empty())
		{
			active_tab = indices.front().tab;
			active_cat = indices.front().cat;
			ensure_category_requested();
		}
		LOG(LOG_INFO, LOG_TAG << " INDEX rows=" << indices.size()
			<< " active=(" << static_cast<int>(active_tab) << "," << static_cast<int>(active_cat) << ")");
	}

	void UIWindowCashShop::apply_catalog(int8_t clear, int8_t tab, int8_t cat,
	                                      const std::vector<CashShopWindowCatalogRow>& rows)
	{
		const int32_t key = bucket_key(tab, cat);
		auto& bucket = buckets[key];
		if (clear != 0)
			bucket.clear();
		for (const auto& r : rows)
		{
			// 2026-12-14 去重：同一分类下同一 itemId 只保留一行。
			// 服务端按 itemId 全局去重且仅首包 clear=1，但重复请求/多包叠加仍可能
			// 在客户端 append 出重复项（真机"一个道具出现多次"）。
			if (std::any_of(bucket.begin(), bucket.end(), [&](const CatalogRow& e) {
				    return e.itemId == r.itemId;
			    }))
				continue;
			CatalogRow e;
			e.itemId = r.itemId;
			e.price = r.price;
			e.count = r.count;
			e.tab = r.tab;
			e.cat = r.cat;
			e.name = r.name;
			bucket.push_back(std::move(e));
		}
		loaded_buckets.insert(key);   // 空分类也标 loaded → 结束"加载中"
		if (tab == active_tab && cat == active_cat)
			rebuild_visible_rows();
		LOG(LOG_DEBUG, LOG_TAG << " CATALOG (" << static_cast<int>(tab) << ","
			<< static_cast<int>(cat) << ") +" << rows.size() << " rows");
	}

	int32_t UIWindowCashShop::find_price(int32_t itemId) const
	{
		// 先查已加载的可见格，再遍历所有分类桶（购买时商品可能已翻页/切分类）。
		for (const auto& r : visible_rows)
			if (r.itemId == itemId) return r.price;
		for (const auto& kv : buckets)
			for (const auto& r : kv.second)
				if (r.itemId == itemId) return r.price;
		for (const auto& e : cart)
			if (e.itemId == itemId) return e.price;
		return 0;
	}

	void UIWindowCashShop::apply_buy(int8_t code, int32_t itemId)
	{
		status_message = buy_code_text(code) + " (" + std::to_string(itemId) + ")";
		// 2026-12-17 用户要「购买后弹出UI显示花费点券数」。单件购买回包只给 code+itemId，
		// 价格从本地目录按 itemId 查（find_price）；成功时弹 UIOk，失败也弹具体原因。
		if (code == static_cast<int8_t>(BuyCode::OK))
		{
			std::ostringstream oss;
			oss << Locale::text("windowcashshop.buy_ok") << " "
			    << spent_prefix() << " "
			    << format_cash(find_price(itemId)) << " " << Locale::text("windowcashshop.currency");
			UI::get().emplace<UIOk>(oss.str(), [](bool) {});
		}
		else
		{
			UI::get().emplace<UIOk>(buy_code_text(code), [](bool) {});
		}
		LOG(LOG_INFO, LOG_TAG << " BUY result code=" << static_cast<int>(code) << " item=" << itemId);
	}

	void UIWindowCashShop::apply_buy_cart(int8_t code, int32_t itemId, int8_t delivered, int32_t spent)
	{
		if (code == static_cast<int8_t>(BuyCode::OK))
		{
			std::ostringstream oss;
			oss << Locale::text("windowcashshop.buy_ok") << " "
			    << static_cast<int>(delivered) << " " << Locale::text("windowcashshop.cart_bought") << " "
			    << spent_prefix() << " "
			    << format_cash(spent) << " " << Locale::text("windowcashshop.currency");
			status_message = oss.str();
			// 2026-12-17 用户要「弹出UI显示花费」+「买完清空购物车」。
			// 旧实现只置 cart_bought 让 update() 下一帧清，但 UI 上偶发未清（时序/回包覆盖）；
			// 改为此处立即清空，cart_bought 仅保留给 update() 复位预览。
			UI::get().emplace<UIOk>(oss.str(), [](bool) {});
			cart.clear();
			cart_bought = true;
		}
		else
		{
			status_message = buy_code_text(code);
			if (itemId != 0)
				status_message += " (" + std::to_string(itemId) + ")";
			status_message += " " + Locale::text("windowcashshop.cart_nothing");
			UI::get().emplace<UIOk>(status_message, [](bool) {});
		}
		LOG(LOG_INFO, LOG_TAG << " BUY_CART code=" << static_cast<int>(code)
			<< " delivered=" << static_cast<int>(delivered) << " spent=" << spent);
	}

	void UIWindowCashShop::apply_taxonomy(const std::vector<CashShopWindowTaxonomyRow>& rows)
	{
		taxonomy.clear();
		taxonomy.reserve(rows.size());
		for (const auto& r : rows)
		{
			TaxonomyEntry e;
			e.id = r.id; e.parentId = r.parentId; e.clickType = r.clickType;
			e.clickParam = r.clickParam; e.legacyTab = r.legacyTab; e.legacyCat = r.legacyCat;
			e.itemCount = r.itemCount; e.name = r.name;
			taxonomy.push_back(std::move(e));
		}
		if (!taxonomy.empty())
		{
			active_tab = taxonomy.front().legacyTab;
			active_cat = taxonomy.front().legacyCat;
			ensure_category_requested();
		}
		LOG(LOG_INFO, LOG_TAG << " TAXONOMY rows=" << taxonomy.size());
	}

	// ============================================================
	// 分类请求 / 过滤
	// ============================================================
	void UIWindowCashShop::ensure_category_requested()
	{
		const int32_t key = bucket_key(active_tab, active_cat);
		if (loaded_buckets.count(key))
			return;
		CashShopWindowRequestCategoryPacket(active_tab, active_cat).dispatch();
		LOG(LOG_DEBUG, LOG_TAG << " REQUEST_CATEGORY (" << static_cast<int>(active_tab)
			<< "," << static_cast<int>(active_cat) << ")");
	}

	void UIWindowCashShop::rebuild_visible_rows()
	{
		visible_rows.clear();
		const int32_t key = bucket_key(active_tab, active_cat);
		auto it = buckets.find(key);
		if (it == buckets.end())
			return;
		visible_rows.reserve(it->second.size());
		for (const auto& r : it->second)
		{
			if (ascii_contains_ci(r.name, search_query) ||
			    ascii_contains_ci(std::to_string(r.itemId), search_query))
				visible_rows.push_back(r);
		}
		scroll_offset = 0;
	}

	// ============================================================
	// 绘制
	// ============================================================
	void UIWindowCashShop::draw(float inter) const
	{
		if (wnd_bg.is_valid())
			wnd_bg.draw(DrawArgument(position, 1.0f, 1.0f, fade_alpha()));

		draw_index_tabs(inter);
		draw_grid(inter);
		draw_cash_bar(inter);
		draw_preview(inter);
		draw_cart(inter);
		draw_focus_light(inter);

		// 2026-12-09 修复"搜索框没有"：Textfield 本身无可见背景，真机看不到框。
		// 对照参考包 DrawGrid:2789 DrawSunken(kSearchX,kSearchY,254,15) 画凹陷框，hint 落在框内。
		ColorBox(254, 15, Color::Name::BLACK, 0.18f).draw(position + Point<int16_t>(296, 78)); // 2026-12-11 搜索框下5px
		// 2026-12-09 对齐图1：搜索框左侧画物品计数（"N items"/搜索时"N matches"），
		// 参考包 DrawGrid:2784-2792 StrRight(kSearchX-8)。
		{
			const bool filtering = !search_query.empty();
			std::ostringstream oss;
			oss << visible_rows.size() << (filtering ? " matches" : " items");
			Text cnt(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::MINESHAFT, oss.str());
			cnt.draw(position + Point<int16_t>(288, 73)); // 2026-12-14 再上移3px
		}
		// 2026-12-17：占位提示只在「未聚焦且为空」时画；聚焦后隐藏，露出文本光标，
		// 否则用户点进搜索框后仍看到占位字样，误以为「点不掉、不能输入」。
		if (search_field.get_text().empty() && search_field.get_state() != Textfield::State::FOCUSED)
		{
			Text hint(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::DARKGREY,
			          Locale::text("windowcashshop.search_hint"));
			hint.draw(position + Point<int16_t>(296 + 4, 73));
		}
		search_field.draw(position);

		// 2026-12-10 依参考包权威：按钮 = 烘焙好 BUY/BUY CART 文字的橙底贴图
		// （cashshopwnd.cpp:2180-2197，tools/make_cashshop_buttons.py 从 Shop/BtBuy 切片烘焙），
		// 不是自定义灰底中文。MapleButton 因 origin 真机不显示，故用 normal 帧 Texture 直画，
		// 坐标与 make_btn 命中区同位置 (583/665,469)。
		if (bt_buy_tex.is_valid())
			bt_buy_tex.draw(DrawArgument(position + Point<int16_t>(583, 469)));
		if (bt_cart_tex.is_valid())
			bt_cart_tex.draw(DrawArgument(position + Point<int16_t>(665, 469)));

		draw_buttons(inter);
		// 2026-12-10 修"商品列表没有滑动块"：构造时 setrows(4,1)→rowmax=0、rowheight=0，
		// draw 里 rowheight<=0 永远不画箭头/thumb，且全文件从未按商品数更新 → 滑块从不显示。
		// 按可见商品总数动态 setrows（三参数版：rowmax=总数-GRID_SLOTS），商品>24 时滑块出现。
		grid_slider.setrows(scroll_offset, GRID_SLOTS, static_cast<int16_t>(visible_rows.size()));
		grid_slider.draw(position);

		// 2026-12-14 修"加载中一直显示"：loading 是过程提示，2秒后自动隐去；
		// 其它提示(购买/回执/购物车)照常显示。
		if (!status_message.empty() &&
		    !(status_message == Locale::text("windowcashshop.loading") && SDL_GetTicks() - status_loading_ticks > 2000))
		{
			Text status_text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::MINESHAFT, status_message);
			status_text.draw(position + Point<int16_t>(WND_W / 2, 466));
		}
	}

	void UIWindowCashShop::draw_index_tabs(float inter) const
	{
		// 2026-12-17 按用户裁决「保留自绘但对齐原生背包色值」：状态色严格取原生
		// Item/New/Tab0(未选灰) / Tab1(选中粉) 贴图实测像素，不再用 Color 枚举近似。
		//   orange-wz/Pillow 实读 r18_tab_plate PNG（34×18/19）：
		//     Tab1 主色 = (238,102,136) #EE6688 玫瑰粉(ROSE)；高光(255,119,153)、边(221,85,119)
		//     Tab0 主色 = (187,187,187) #BBBBBB 浅灰；高光(204,204,204)、边(170,170,170)
		//   旧代码 SEL_FILL=PINK 枚举=(255,128,217)偏紫、UNSEL_FILL=LIGHTGREY=(128,128,128)过暗，
		//   与原生两态明显不符 —— 这是「激活/未激活样式没按原生背包」的直接根因。
		//   状态色只由背景板两态表达，禁止再额外画阴影线（12-14-2 裁决）。
		const Color SEL_FILL = Color(0xEE6688FFu);   // 原生 Tab1 ROSE #EE6688
		const Color UNSEL_FILL = Color(0xBBBBBBFFu); // 原生 Tab0 #BBBBBB
		const Color EDGE = Color(0xAAAAAAFFu);       // 原生贴图边色 #AAAAAA

		int16_t tab_count = 0;
		int8_t seen_tab[32] = { 0 };
		for (const auto& e : indices)
		{
			bool dup = false;
			for (int16_t k = 0; k < tab_count; ++k) if (seen_tab[k] == e.tab) { dup = true; break; }
			if (!dup && tab_count < 32) seen_tab[tab_count++] = e.tab;
		}
		int8_t last_tab = -1;
		int ti = 0;
		for (size_t i = 0; i < indices.size() && ti < tab_count; ++i)
		{
			if (indices[i].tab == last_tab)
				continue;
			last_tab = indices[i].tab;
			const bool selected = (indices[i].tab == active_tab);
			const TabRect tr = tab_strip(ti, tab_count, WND_W);
			// 2026-12-17 用户真机：一/二级 tab 整体下移 5px（一级 19→24）。
			const Point<int16_t> tp(tr.x, 24);
			// 自绘 tab 背景：选中粉色凸起、未选灰凹陷，1px 边框 + 右侧竖线分隔。
			ColorBox(tr.w, 17, selected ? SEL_FILL : UNSEL_FILL, 1.0f).draw(position + tp);
			ColorBox(tr.w, 1, EDGE, 1.0f).draw(position + tp);
			ColorBox(tr.w, 1, EDGE, 1.0f).draw(position + Point<int16_t>(tp.x(), tp.y() + 16));
			ColorBox(1, 17, EDGE, 1.0f).draw(position + tp);
			ColorBox(1, 17, Color(0x666666FFu), 1.0f).draw(position + Point<int16_t>(tp.x() + tr.w - 1, tp.y())); // 分类间竖线(原生贴图深色#666666)
			// 2026-12-17：删除额外玫红阴影线 —— 原生状态色在 Tab0/Tab1 贴图两态内，
			// 选中态由 SEL_FILL 背景板表达即可，另画一条线属自造、非原生（12-14-2 裁决）。
			const char* mapped = tab_display_name(indices[i].tab);
			const std::string raw = mapped ? mapped
				: (indices[i].name.empty() ? std::string("T") + std::to_string(static_cast<int>(indices[i].tab)) : indices[i].name);
			Text tab(selected ? Text::Font::A11B : Text::Font::A11M, Text::Alignment::CENTER, // 选中粗/未选常规
			         selected ? Color::Name::WHITE : Color::Name::MINESHAFT, // 粉底白字/灰底深字
			         clip_name(raw, static_cast<int16_t>(tr.w - 8)));
			// 2026-12-17 用户真机：一二级标题继续上移5px（一级 -1→-6）。
			tab.draw(position + Point<int16_t>(static_cast<int16_t>(tp.x() + tr.w / 2), tp.y() - 6));
			++ti;
		}

		// 二级：一排 cat tab，自绘两态（同一级配色），平铺、底对齐 kSubBot=66。
		int16_t cat_count = 0;
		for (const auto& e : indices) if (e.tab == active_tab) ++cat_count;
		if (cat_count > 0)
		{
			const int16_t avail = static_cast<int16_t>(WND_W - 16);
			const int16_t cw = static_cast<int16_t>(avail / cat_count);
			int16_t ri = 0;
			for (const auto& e : indices)
			{
				if (e.tab != active_tab)
					continue;
				const bool selected = (e.cat == active_cat);
				const int16_t x = static_cast<int16_t>(8 + ri * cw);
				const int16_t h = selected ? 19 : 18;
				const int16_t y = static_cast<int16_t>(65 - h); // 2026-12-17 二级随一级下移5px（60→65）
				ColorBox(cw, h, selected ? SEL_FILL : UNSEL_FILL, 1.0f).draw(position + Point<int16_t>(x, y));
				// 2026-12-17：同一级，删除额外玫红阴影线；状态色由两态背景板表达。
				ColorBox(cw, 1, EDGE, 1.0f).draw(position + Point<int16_t>(x, y));
				ColorBox(1, h, EDGE, 1.0f).draw(position + Point<int16_t>(x, y));
				ColorBox(1, h, Color(0x666666FFu), 1.0f).draw(position + Point<int16_t>(x + cw - 1, y)); // 二级分类间竖线(原生#666666)
				const std::string cat_name = e.name.empty()
					? ("[" + std::to_string(static_cast<int>(e.cat)) + "]") : e.name;
				Text chip(selected ? Text::Font::A11B : Text::Font::A11M, Text::Alignment::CENTER, // 选中粗
				          selected ? Color::Name::WHITE : Color::Name::MINESHAFT, // 粉底白字/灰底深字
				          clip_name(cat_name, static_cast<int16_t>(cw - 8)));
				// 2026-12-17 用户真机：二级标题继续上移5px（y→y-5）。
				chip.draw(position + Point<int16_t>(static_cast<int16_t>(x + cw / 2), static_cast<int16_t>(y - 5)));
				++ri;
			}
		}
	}

	void UIWindowCashShop::draw_grid(float inter) const
	{
		const int16_t count = static_cast<int16_t>(visible_rows.size());
		if (count == 0)
		{
			(loaded_buckets.count(bucket_key(active_tab, active_cat))
			 ? empty_label : loading_label).draw(position + Point<int16_t>(250, 240));
			return;
		}

		for (int16_t slot = 0; slot < GRID_SLOTS; ++slot)
		{
			const int16_t idx = scroll_offset + slot;
			if (idx >= count)
				break;
			const auto& row = visible_rows[static_cast<size_t>(idx)];
			const int16_t col = slot % GRID_COLS;
			const int16_t r = slot / GRID_COLS;
			const Point<int16_t> cell(position.x() + CELL_X0 + col * CELL_W,
			                          position.y() + CELL_Y0 + r * CELL_H);
			// 2026-12-01 UI 纠偏：底板 WndBg 已烘焙 6×4 白格井 + 价格灰条
			//（README.md:104-108、参考包 DrawGrid:2815「cell face, separators and icon
			// well are all painted into the plate」）。旧代码叠加的 CSList/ItemIcon
			// (72×72 黄边井) + CSList/Base 是原生商城素材，与窗口商城底板重复，
			// 也是真机截图「黄边大图标」的来源 —— 已删除（见构造函数与 .h）。
			// 图标直接居中画进底板白格井，不再叠任何原生格子贴图。
			const Texture& icon = ItemData::get(row.itemId).get_icon(false);
			if (icon.is_valid())
			{
				const Point<int16_t> dim = icon.get_dimensions();
				const float scale = std::min(1.0f, 32.0f / static_cast<float>(std::max(dim.x(), dim.y())));
				const Point<int16_t> origin = icon.get_origin();
				// 2026-12-01 对齐参考包：白格井 36×36 位于格子 (kCellBoxDX=25, kCellBoxDY=5)，
				// 其中心 y=5+18=23（cashshopwnd.cpp:888-890）。旧值 36 偏低 13px。
				const int16_t well_cy = 8 + 36 / 2; // 2026-12-11 图标下3px
				const Point<int16_t> icon_pos(cell.x() + static_cast<int16_t>(CELL_W / 2 - dim.x() * scale / 2 + origin.x() * scale),
				                              cell.y() + static_cast<int16_t>(well_cy - dim.y() * scale / 2 + origin.y() * scale));
				// 2026-12-11 物品阴影素材：图标底部画 2px 半透明投影（白格本身无阴影烘焙）。
				ColorBox(static_cast<int16_t>(dim.x() * scale), 2, Color::Name::GRAY, 0.35f).draw(
					Point<int16_t>(icon_pos.x(), icon_pos.y() + static_cast<int16_t>(dim.y() * scale) + 3));
				icon.draw(DrawArgument(icon_pos, scale, scale));
			}
			// 2026-12-17 现金标识：商城商品全部为现金/时装道具，无条件对每格绘制角标
			// （不再依赖图标是否加载成功）。落点按 live 底板 WndBg.png 实测像素重算：
			//   首格白井 x=38..72 / y=107..141（Pillow 逐行 profile），cell 起点(12,98)
			//   ⇒ 白井相对 cell = x26..60 / y9..43；角标 13×13 右下角相切于井右下内缘
			//   ⇒ 角标左上角 = (cell+48, cell+31)（60-13+1, 43-13+1，内缩1px不压边框）。
			//   旧值 (cell+45,cell+27) 来自两版文档的错值 x26..58/y8..40，偏左上 ≈3~4px。
			// Texture::draw 以贴图 origin 为锚（DrawArgument.h:134 rlt=pos-origin），
			// 故 draw 的 pos 补 +origin 才能让角标左上角精确落在 target。
			if (cash_badge.is_valid())
			{
				const Point<int16_t> bo = cash_badge.get_origin();
				const Point<int16_t> target(cell.x() + 48, cell.y() + 31);
				cash_badge.draw(target + bo);
			}

			// 2026-12-14 修"名称残缺"：商品格仅 86px 宽，服务端名最长 40 字。
			// 旧代码不裁剪直接 CENTER 画，长名左右溢出压到相邻格、看起来断字残缺。
			// 用 clip_name 按格宽裁到省略号，保证名称完整落在自己格内。
			Text name(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::MINESHAFT,
			          clip_name(u8"【" + row.name + u8"】", static_cast<int16_t>(CELL_W - 4)));
			name.draw(cell + Point<int16_t>(CELL_W / 2, 44));
			// 2026-12-14 修"售价后点券字没了"：把"数字+币种"整串按格宽裁剪，
			// 避免长数字(7位)+币种溢出被邻格覆盖；币种来自 locale(zh-CN=点券/en-US=NX)。
			Text price(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::MINESHAFT,
			           clip_name(format_cash(row.price) + " " + Locale::text("windowcashshop.currency"),
			                     static_cast<int16_t>(CELL_W - 4)));
			// 2026-12-09 对齐参考包 DrawGrid:2890 by+kCellBox+31 = 5+36+31 = 72（旧 62 偏上）。
			price.draw(cell + Point<int16_t>(CELL_W / 2, 70)); // 2026-12-13 售价上移2px

			// 2026-12-09 补画"商品数量"：参考包 DrawGrid:2839-2843 在图标井右下画 xN。
			// 旧代码完全没画 count（真机"数量位置不对"其实是缺失）。
			if (row.count > 1)
			{
				const int16_t well_x = static_cast<int16_t>(cell.x() + CELL_W / 2 - 18);
				const int16_t well_y = static_cast<int16_t>(cell.y() + 5);
				Text qty(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::MINESHAFT,
				         "x" + std::to_string(row.count));
				qty.draw(Point<int16_t>(well_x + 36, well_y + 21));
			}

			// 2026-12-09 修"绿色字重叠"：旧画 GREEN 文字"已在购物车"在 y=74 压价格(y=72)。
			// 对照参考包 DrawGrid:2833-2838 用图标格右上小色块角标，无文字、不重叠。
			if (std::find_if(cart.begin(), cart.end(), [&](const CartEntry& c) { return c.itemId == row.itemId; }) != cart.end())
			{
				const int16_t wx = static_cast<int16_t>(cell.x() + CELL_W / 2 - 18);
				const int16_t wy = static_cast<int16_t>(cell.y() + 5);
				ColorBox(8, 8, Color::Name::BLACK, 0.85f).draw(Point<int16_t>(wx + 36 - 8, wy));
				ColorBox(6, 6, Color::Name::GREEN, 1.0f).draw(Point<int16_t>(wx + 36 - 7, wy + 1));
			}
		}
	}

	void UIWindowCashShop::draw_cash_bar(float inter) const
	{
		// 2026-12-08 对齐参考包 cashshopwnd.cpp:790-794 / DrawPreview:3038-3042：
		// 底板 WndBg 已烘焙 NX / MP 两个标签与各自的凹槽（art/backgrnd.png 右下，
		// 像素实测 NX 凹槽 x≈560..641 / MP 凹槽 x≈657..741，参考包 kCashNxRight=637、
		// kCashMpRight=733 落在两框内），故这里只画两个右对齐数值，不再自绘标签文字。
		// 用户 2026-12-08 拍板：只显示 NX / MP 两种，第三币种（抵用券 cash[2]）不显示。
		// 旧实现把三币种拼成一段 LEFT 文字画在 footer(12,466)，既与烘焙凹槽错位也多出一种，
		// 已删除。
		// 2026-12-09 修复"点券MP内容位置不对"：数值居中到各自凹槽（真机原右对齐到框右缘、
		// 与标签框错位）。NX 凹槽 x≈560..641 中心 600，MP x≈657..741 中心 699，y=445。
		// 2026-12-10 修"点券金额没在灰色背景里"：参考 kCashValueY=445 是基线，但本端
		// 用 y_for_ink_top 画，墨迹顶落在基线之上导致数值浮在灰条上方。改 455 使墨迹
		// 中心落进底板 NX/MP 粉色凹槽（灰条）正中。
		const int16_t kCashValueY = 453; // 2026-12-10 用户要再往上2px
		const int16_t kCashNxRight = 637, kCashMpRight = 733;
		// 2026-12-09 二次校正：回参考包右对齐（居中600/699 使 7 位数被裁）。
		char v[40];

		_snprintf(v, sizeof(v), "%s", format_cash(cash[0]).c_str());
		v[sizeof(v) - 1] = 0;
		{
			Text nx_text(Text::Font::A11B, Text::Alignment::RIGHT, Color::Name::MINESHAFT, v);
			const int16_t ink_h = static_cast<int16_t>(nx_text.height() - nx_text.ink_offset());
			nx_text.draw(position + Point<int16_t>(
				kCashNxRight, nx_text.y_for_ink_top(static_cast<int16_t>(kCashValueY - ink_h / 2))));
		}

		_snprintf(v, sizeof(v), "%s", format_cash(cash[1]).c_str());
		v[sizeof(v) - 1] = 0;
		{
			Text mp_text(Text::Font::A11B, Text::Alignment::RIGHT, Color::Name::MINESHAFT, v);
			const int16_t ink_h = static_cast<int16_t>(mp_text.height() - mp_text.ink_offset());
			mp_text.draw(position + Point<int16_t>(
				kCashMpRight, mp_text.y_for_ink_top(static_cast<int16_t>(kCashValueY - ink_h / 2))));
		}
	}

	void UIWindowCashShop::draw_preview(float inter) const
	{
		// 2026-12-10 图2对齐：预览标题条右端画 1|2|3 三个背景切换小 tab（图2 明确有此控件）。
		// 命中区 BT_PREVIEW_BG0..2 已在构造期创建（:281-284），这里补可见样式。
		// 2026-12-10 修复"1|2|3 背景格子不对"：数字位置保留，格子改文档风格凹陷小格
		// （未选灰底+边框、选中白底凸起+边框），不再是半透明纯色块。
		for (uint8_t i = 0; i < 3; ++i)
		{
			const bool sel = (i == preview_bg_index);
			const int16_t bx = static_cast<int16_t>(PREVIEW_X + PREVIEW_W - 52 + i * 17);
			const int16_t by = static_cast<int16_t>(PREVIEW_Y - 12); // 2026-12-14 四个格子下移2px
			// 2026-12-10：选中预览背景 = 绿色块（与数字同格），未选灰底。
			ColorBox(15, 13, sel ? Color::Name::WHITE : Color::Name::LIGHTGREY, 1.0f) // 文档2963:选中白底
				.draw(position + Point<int16_t>(bx, by));
			ColorBox(15, 1, Color::Name::DARKGREY, 1.0f).draw(position + Point<int16_t>(bx, by));
			ColorBox(15, 1, Color::Name::DARKGREY, 1.0f).draw(position + Point<int16_t>(bx, by + 12));
			ColorBox(1, 13, Color::Name::DARKGREY, 1.0f).draw(position + Point<int16_t>(bx, by));
			ColorBox(1, 13, Color::Name::DARKGREY, 1.0f).draw(position + Point<int16_t>(bx + 14, by));
			Text lbl(Text::Font::A11B, Text::Alignment::CENTER,
			         sel ? Color::Name::MINESHAFT : Color::Name::MINESHAFT,
			         std::to_string(i + 1));
			lbl.draw(position + Point<int16_t>(bx + 7, by - 5)); // 2026-12-14 数字相对原位置(76)上移3px → 73
		}

		// 2026-11-30 修复"预览没背景"真凶（WINDOW-AUDIT.md:7）：
		// Texture::draw 的 horizontal Range 语义是"从左右两侧各裁掉多少"（GraphicsGL.cpp:925-928），
		// 旧代码 Range(0,182) 实际把 212 宽背景右侧裁掉 182、只剩 30px → 看起来没背景。
		// 改为 Range(0,0) 全画（背景与预览井宽度接近，溢出可由窗口裁剪），不再误裁。
		// 2026-12-09 修复"预览背景超出UI"：背景贴图 212 宽、预览井 182 宽，
		// 旧 Range(0,0) 全画使背景左右各溢出 15px 盖住底框（真机明显）。
		// 对照参考包 kPrevArtSrcX=(212-182)/2=15：Range 从左/右各裁 15 → 182 正好入井。
		// 2026-12-10 依参考包权威 kPrevArtSrcX=(212-182)/2=15（:708-715/2992）：
		// 212宽源图两侧各裁15→182宽 1:1 入井，梯子正好在井内。上轮 (22,22) 过度裁剪错。
		// 2026-12-10 修"预览背景超出口袋商城"：用户要"截取右侧"。左侧保持裁15，
		// 右侧多裁到28（梯子靠最右），使背景完全收进预览列不越窗框。
		// 2026-12-11 根因修复"预览背景一直超宽"：Texture::draw 以 origin 为锚点，
		// 212宽贴图 origin 非 (0,0) 时整体偏移出井。改为按 origin 补偿，左上角钉在井口，
		// 再用 Range(15,15) 两侧各裁15 → 182宽 1:1 入井（参考包 kPrevArtSrcX=15）。
		// 2026-12-11 真·根因修复"预览背景一直超宽"：
		// Texture::draw 的 Range(15,15) 不只是裁源图——GraphicsGL.cpp:933-934 把**目标矩形
		// 两侧各内缩15px**。所以 rect=[PREVIEW_X,PREVIEW_X+212] 内缩后变成
		// [PREVIEW_X+15,PREVIEW_X+197]，比预览井 [PREVIEW_X,PREVIEW_X+182] 右移15px → 超宽。
		// 修法：origin 补偿后再把 anchor 左移15，使内缩后的目标矩形正好落在井内
		// [PREVIEW_X, PREVIEW_X+182]，源取中间182列（文档 kPrevArtSrcX=15）。
		// 2026-12-14 最终方案：文档背景源 212×165、井 182×165（:708-715 不拉伸/两侧裁15）。
		// 本端 Texture::draw 的 Range(first,second) 会同时裁源并把目标矩形两侧内缩同样像素
		// （GraphicsGL.cpp:933-934），导致 origin 补偿后仍右移溢出。改用显式 xscale=182/212
		// 把整张 212 宽等比压进 182 井，Range(0,0) 无内缩——网格位置精确不溢出，梯子随背景
		// 同比压缩（视觉近似文档 source-crop，但保证不出井）。这是本端 API 下唯一精确落位法。
		// 2026-12-17 用户真机反馈「背景偏左上，水印/梯子整体往右下移」：
		// Preview0 源图构图本身偏左上（梯子偏右、MapleStory 水印铺左上），origin=(0,0)，
		// 旧代码精确铺满 182×165 井后仍显偏左上。按用户裁决整体右下平移 PREVIEW_BG_DX/DY。
		// 平移后左上露出井底、右下溢出约 DX×DY（井底为浅色、溢出被窗口/cart 区遮挡，影响小）；
		// 角色脚底 preview_feet_art 同步下移 DY，避免地面格与角色错位。常量见文件顶部。
		if (preview_bg[preview_bg_index].is_valid())
		{
			const Texture& bg = preview_bg[preview_bg_index];
			const Point<int16_t> o = bg.get_origin();
			const Point<int16_t> anchor = position
				+ Point<int16_t>(PREVIEW_X + PREVIEW_BG_DX, PREVIEW_Y + PREVIEW_BG_DY) + o;
			bg.draw(DrawArgument(anchor, static_cast<float>(PREVIEW_W) / 212.0f, 1.0f),
			        Range<int16_t>(0, 0), Range<int16_t>(0, 0));
		}

		// 现金特效：角色脚底坐标（复用 preview_feet_art）。
		avatar_look.draw(DrawArgument(position + Point<int16_t>(PREVIEW_X, PREVIEW_Y) + preview_feet_art()), inter);
		if (preview_effect_item_id > 0)
		{
			preview_effect.draw(
				DrawArgument(position + Point<int16_t>(PREVIEW_X, PREVIEW_Y) + preview_feet_art()), 0.0f);
		}
	}

	void UIWindowCashShop::draw_cart(float inter) const
	{
		std::ostringstream oss;
		// 文档 DrawPreview:3018 'CART'烘焙在底板，代码只画 N/20 计数（不再重复'购物车'字样）
		oss << cart.size() << "/" << CART_MAX;
		// 2026-12-10 依参考包 DrawPreview:3019：购物车计数右对齐在标题条右缘
		// (kPrevX+kPrevW-7)，不是左对齐。"CART"标签烘焙在底板，只画 fill 计数。
		Text cart_text(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::MINESHAFT, oss.str());
		cart_text.draw(position + Point<int16_t>(PREVIEW_X + PREVIEW_W - 7, PREVIEW_Y + PREVIEW_H + 14)); // 2026-12-17 购物车数字下移5px（+9→+14）

		for (size_t i = 0; i < cart.size(); ++i)
		{
			const int16_t col = static_cast<int16_t>(i % CART_COLS);
			const int16_t row = static_cast<int16_t>(i / CART_COLS);
			const Point<int16_t> cell(position.x() + CART_X0 + col * (CART_BOX + CART_GAP),
			                          position.y() + CART_Y0 + row * (CART_BOX + CART_GAP));
			// 2026-12-09 修复"购物车图标无背景格+无现金角标"：对照参考包 DrawPreview:3020-3027，
			// 每个已占槽画凹陷灰底 + 图标居中 32px + 右下现金角标。每个槽都画空底（CART_BOX×CART_BOX）。
			ColorBox(CART_BOX, CART_BOX, Color::Name::BLACK, 0.18f).draw(cell);
			const Texture& icon = ItemData::get(cart[i].itemId).get_icon(false);
			if (icon.is_valid())
			{
				const Point<int16_t> dim = icon.get_dimensions();
				const float scale = std::min(1.0f, 32.0f / static_cast<float>(std::max(dim.x(), dim.y()) > 0 ? std::max(dim.x(), dim.y()) : 1));
				const Point<int16_t> origin = icon.get_origin();
				const Point<int16_t> ip(cell.x() + static_cast<int16_t>((CART_BOX - dim.x() * scale) / 2 + origin.x() * scale),
				                        cell.y() + static_cast<int16_t>((CART_BOX - dim.y() * scale) / 2 + origin.y() * scale));
				icon.draw(DrawArgument(ip, scale, scale));
			}
			// 2026-12-10：现金道具角标无条件画在每个已占白格右下（购物车均为现金道具），
			// 不再依赖图标是否加载成功；角标严格贴白格右下角。
			if (cash_badge.is_valid())
			{
				// 购物车白格 CART_BOX×CART_BOX，右下内角标左上角=(cell+21,cell+21)，
				// 同样补 +origin 抵消 Texture::draw 的 origin 锚点偏移。
				const Point<int16_t> bo = cash_badge.get_origin();
				cash_badge.draw(Point<int16_t>(cell.x() + CART_BOX - 13, cell.y() + CART_BOX - 13) + bo);
			}
		}
	}

	void UIWindowCashShop::draw_focus_light(float inter) const
	{
		// 绿/红点：两态都画 Fill + Border（Border 在外，Fill 在内）。
		const Point<int16_t> p = position + Point<int16_t>(PREVIEW_X + 68, PREVIEW_Y - 14 + 4); // 2026-12-14 四个格子(绿灯+1|2|3)下移2px
		if (focus_border.is_valid())
			focus_border.draw(DrawArgument(p, fade_alpha()));
		else
			ColorBox(10, 10, Color::Name::BLACK, 1.0f).draw(DrawArgument(p - Point<int16_t>(1, 1)));
		if (focus_fill.is_valid())
			focus_fill.draw(DrawArgument(p, fade_alpha()));
		else if (preview_focused)
			ColorBox(8, 8, Color::Name::GREEN, 1.0f).draw(DrawArgument(p));
		else
			ColorBox(8, 8, Color::Name::RED, 1.0f).draw(DrawArgument(p));
	}

	// ============================================================
	// 输入
	// ============================================================
	Cursor::State UIWindowCashShop::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		const Point<int16_t> rel = cursorpos - position;

		// 2026-12-17 修"搜索框点不中/点进去不能输入"真因：UI::send_mouse(UI.cpp:217-227)
		// 在 focusedtextfield 存在时用屏幕绝对坐标二次调用 field.send_cursor，而 field
		// bounds 是窗口相对坐标 → 窗口不在(0,0)时判越界、焦点被踢、占位不消失、打不了字。
		// 给 field 设置 cursor_offset=position，让它的命中判定内部换算到相对坐标；
		// 本窗自身调用也传绝对 cursorpos，两条路径口径统一。
		search_field.set_cursor_offset(position);
		const Cursor::State search_state = search_field.send_cursor(cursorpos, clicked);
		if (search_state != Cursor::State::IDLE)
			return search_state;

		// 滚动条。
		grid_slider.send_cursor(rel, clicked);

		// 网格 hover tooltip + 单击试穿 / 双击 pin 购物车。
		const int16_t slot = slot_at(rel);
		hover_slot = slot;
		if (slot >= 0)
		{
			const int16_t idx = scroll_offset + slot;
			if (idx < static_cast<int16_t>(visible_rows.size()))
			{
				const auto& row = visible_rows[static_cast<size_t>(idx)];
				show_item_tooltip(row.itemId);
				if (clicked)
				{
					// 2026-12-09：单击即选中该商品（BUY 按钮用 selected_item_id，不再依赖 hover_slot）。
					selected_item_id = row.itemId;
					// 单击试穿（装备类）；双击由 UI::doubleclick 派发到 send_cursor 的另一路，
					// 这里以连续点击同一槽判定 pin（与参考包双击语义等价）。
					apply_try_on_item(row.itemId);
					if (last_click_slot == slot && SDL_GetTicks() - last_click_ticks < 350)
					{
						if (cart.size() < CART_MAX &&
						    std::find_if(cart.begin(), cart.end(), [&](const CartEntry& c) { return c.itemId == row.itemId; }) == cart.end())
						{
							cart.push_back({ row.itemId, row.price, row.name });
							status_message = Locale::text("windowcashshop.cart_added") + " " + row.name;
							LOG(LOG_DEBUG, LOG_TAG << " cart pin item=" << row.itemId);
						}
						last_click_slot = -1;
					}
					else
					{
						last_click_slot = slot;
						last_click_ticks = SDL_GetTicks();
					}
				}
			}
		}
		else
		{
			const int16_t cslot = cart_slot_at(rel);
			if (cslot >= 0 && clicked && cslot < static_cast<int16_t>(cart.size()))
			{
				// 点购物车条目：从购物车移除并撤销试穿。
				cart.erase(cart.begin() + cslot);
				reset_preview_to_baseline();
				for (const auto& e : cart)
					apply_try_on_item(e.itemId);
				status_message = Locale::text("windowcashshop.cart_removed");
			}
			else
			{
				clear_tooltip();
			}
		}

		// 按钮状态机（与 UIShop 同款四态）。
		for (auto& kv : buttons)
		{
			Button* btn = kv.second.get();
			if (!btn)
				continue;
			const Rectangle<int16_t> b = btn->bounds(position);
			const bool hover = b.contains(cursorpos);
			if (hover)
			{
				if (clicked)
				{
					btn->set_state(Button::State::PRESSED);
					btn->set_state(button_pressed(kv.first));
				}
				else if (btn->get_state() != Button::State::PRESSED)
				{
					btn->set_state(Button::State::MOUSEOVER);
				}
			}
			else if (btn->get_state() != Button::State::NORMAL)
			{
				btn->set_state(Button::State::NORMAL);
			}
		}

		return UIDragElement::send_cursor(clicked, cursorpos);
	}

	void UIWindowCashShop::send_scroll(double yoffset)
	{
		// UIStateGame::send_scroll 广播给所有 active 元素，只处理光标落在本窗的情况，
		// 否则滚动背包/聊天时商城也会跟着翻页。
		if (!is_in_range(UI::get().get_cursor_position()))
			return;
		// 2026-12-17 用户反馈「滑动像翻一格，不像翻页」：Slider::send_scroll 每次只 row±1
		// （Slider.cpp:377-389），而 onmoved 回调把 row 直接当 scroll_offset 格（cpp:245-252），
		// 于是一次滚轮只挪一格商品。改为一次滚轮翻一页 = GRID_COLS*GRID_ROWS? 不——
		// 用户说的是「一屏」，即一页 GRID_SLOTS(24) 件 = GRID_ROWS(4) 行。
		// 直接按页调整 scroll_offset，并把滑块 row 同步到同值，保持滑块位置正确。
		const int16_t page = GRID_SLOTS;
		const int16_t max_offset = static_cast<int16_t>(
			std::max<int>(0, static_cast<int>(visible_rows.size()) - GRID_SLOTS));
		int16_t next = scroll_offset;
		if (yoffset < 0)      next = static_cast<int16_t>(std::min<int>(scroll_offset + page, max_offset));
		else if (yoffset > 0) next = static_cast<int16_t>(std::max<int>(scroll_offset - page, 0));
		if (next != scroll_offset)
		{
			scroll_offset = next;
			grid_slider.setrows(scroll_offset, GRID_SLOTS, static_cast<int16_t>(visible_rows.size()));
		}
	}

	void UIWindowCashShop::send_key(int32_t keycode, bool pressed, bool escape)
	{
		// 2026-12-14：搜索框聚焦时把按键交给 Textfield（UIBagWindow.cpp:1093 同款），
		// UI::focusedtextfield 已把文本键直接送 field；这里补 ACTION 路径（回车提交/
		// 退格/方向），保证"点搜索阴影→输入→回车本地搜"无论哪条焦点路由都成立。
		if (search_field.get_state() == Textfield::State::FOCUSED)
			search_field.send_key(KeyType::Id::ACTION, keycode, pressed);

		// 预览沙盒按键：须在 ESC 之前（照搬 UICashShop::send_key）。
		switch (static_cast<KeyAction::Id>(keycode))
		{
		case KeyAction::Id::LEFT:  preview_actor.send_action(KeyAction::Id::LEFT, pressed); return;
		case KeyAction::Id::RIGHT: preview_actor.send_action(KeyAction::Id::RIGHT, pressed); return;
		case KeyAction::Id::UP:    preview_hold_up = pressed; preview_actor.send_action(KeyAction::Id::UP, pressed); return;
		case KeyAction::Id::DOWN:  preview_hold_down = pressed; preview_actor.send_action(KeyAction::Id::DOWN, pressed); return;
		case KeyAction::Id::JUMP:  preview_actor.send_action(KeyAction::Id::JUMP, pressed); return;
		default: break;
		}

		if (pressed && escape)
			close_window();
	}

	void UIWindowCashShop::remove_cursor()
	{
		clear_tooltip();
		preview_hold_up = false;
		preview_hold_down = false;
		UIDragElement::remove_cursor();
	}

	UIElement::Type UIWindowCashShop::get_type() const
	{
		return TYPE;
	}

	void UIWindowCashShop::close_window()
	{
		clear_tooltip();
		CashShopWindowSync::clear();
		deactivate();
		LOG(LOG_INFO, LOG_TAG << " window closed");
	}

	// ============================================================
	// 按钮
	// ============================================================
	Button::State UIWindowCashShop::button_pressed(uint16_t id)
	{
		switch (id)
		{
		case BT_CLOSE:
			close_window();
			return Button::State::NORMAL;

		case BT_BUY:
			{
				// 2026-12-09 修"BUY 按钮点击没效果"：旧依赖 hover_slot（点按钮时鼠标不在格上=-1）。
				// 改用单击记录的 selected_item_id，后备 hover_slot 命中格。
				int32_t itemId = selected_item_id;
				if (itemId <= 0 && hover_slot >= 0)
				{
					const int16_t idx = scroll_offset + hover_slot;
					if (idx < static_cast<int16_t>(visible_rows.size()))
						itemId = visible_rows[static_cast<size_t>(idx)].itemId;
				}
				if (itemId > 0)
				{
					CashShopWindowBuyPacket(itemId).dispatch();
					status_message = Locale::text("windowcashshop.buying") + " " + std::to_string(itemId);
					LOG(LOG_INFO, LOG_TAG << " BUY sent item=" << itemId);
				}
				else
					status_message = Locale::text("windowcashshop.select_first");
			}
			return Button::State::NORMAL;

		case BT_CART:
			if (cart.empty())
			{
				status_message = Locale::text("windowcashshop.cart_empty");
			}
			else
			{
				std::vector<int32_t> ids;
				ids.reserve(cart.size());
				for (const auto& e : cart)
					ids.push_back(e.itemId);
				CashShopWindowBuyCartPacket(ids).dispatch();
				status_message = Locale::text("windowcashshop.cart_buying");
				LOG(LOG_INFO, LOG_TAG << " BUY_CART sent n=" << ids.size());
			}
			return Button::State::NORMAL;

		case BT_PREVIEW_BG0: case BT_PREVIEW_BG1: case BT_PREVIEW_BG2:
			preview_bg_index = static_cast<uint8_t>(id - BT_PREVIEW_BG0);
			status_message = Locale::text("windowcashshop.preview_bg") + " " + std::to_string(preview_bg_index + 1);
			return Button::State::MOUSEOVER;

		case BT_FOCUS:
			preview_focused = !preview_focused;
			return Button::State::MOUSEOVER;

		default:
			if (id >= BT_INDEX0 && id < BT_INDEX_MAX)
			{
				// 2026-12-09 修复"分类点了没用"：id 是 TAB 序号(0..6)，但 indices 是
				// 26 行 (tab,cat)，旧代码 indices[i] 严重错位（点皮肤却切到帽子的某个 cat）。
				// 按出现顺序重建唯一 tab 列表（与 draw_index_tabs/apply_index 同序），取对应 tab。
				const size_t tabIdx = id - BT_INDEX0;
				int8_t tabs[32] = { 0 }, tabCats[32] = { 0 };
				int16_t n = 0;
				for (const auto& e : indices)
				{
					bool found = false;
					for (int16_t k = 0; k < n; ++k) if (tabs[k] == e.tab) { found = true; break; }
					if (!found && n < 32) { tabs[n] = e.tab; tabCats[n] = e.cat; ++n; }
				}
				if (tabIdx < static_cast<size_t>(n))
				{
					active_tab = tabs[tabIdx];
					active_cat = tabCats[tabIdx];
					rebuild_cat_buttons();
					rebuild_visible_rows();
					ensure_category_requested();
					status_message = Locale::text("windowcashshop.loading"); status_loading_ticks = SDL_GetTicks();
				}
				return Button::State::MOUSEOVER;
			}
			if (id >= BT_CAT0 && id < BT_CAT_MAX)
			{
				const size_t i = id - BT_CAT0;
				// 收集当前 active_tab 的 cat 列表（与 rebuild_cat_buttons 同序）。
				std::vector<int8_t> cats;
				for (const auto& e : indices)
					if (e.tab == active_tab) cats.push_back(e.cat);
				if (i < cats.size())
				{
					active_cat = cats[i];
					rebuild_visible_rows();
					ensure_category_requested();
					status_message = Locale::text("windowcashshop.loading"); status_loading_ticks = SDL_GetTicks();
				}
				return Button::State::MOUSEOVER;
			}
			break;
		}
		return Button::State::NORMAL;
	}

	// ============================================================
	// 命中 / tooltip
	// ============================================================
	int16_t UIWindowCashShop::slot_at(Point<int16_t> rel) const
	{
		const int16_t x = rel.x() - CELL_X0;
		const int16_t y = rel.y() - CELL_Y0;
		if (x < 0 || y < 0 || x >= GRID_COLS * CELL_W || y >= GRID_ROWS * CELL_H)
			return -1;
		return static_cast<int16_t>((y / CELL_H) * GRID_COLS + (x / CELL_W));
	}

	int16_t UIWindowCashShop::cart_slot_at(Point<int16_t> rel) const
	{
		const int16_t x = rel.x() - CART_X0;
		const int16_t y = rel.y() - CART_Y0;
		if (x < 0 || y < 0)
			return -1;
		const int16_t col = x / (CART_BOX + CART_GAP);
		const int16_t row = y / (CART_BOX + CART_GAP);
		if (col >= CART_COLS || row >= CART_ROWS)
			return -1;
		return static_cast<int16_t>(row * CART_COLS + col);
	}

	void UIWindowCashShop::clear_tooltip() const
	{
		UI::get().clear_tooltip(Tooltip::Parent::SHOP);
	}

	void UIWindowCashShop::show_item_tooltip(int32_t itemId) const
	{
		UI::get().show_item(Tooltip::Parent::SHOP, itemId);
	}

	// ============================================================
	// Update：消费购物车成功旗 + 驱动预览沙盒
	// ============================================================
	void UIWindowCashShop::update()
	{
		search_field.update();
		for (auto& kv : buttons)
			if (kv.second)
				kv.second->update();

		if (cart_bought)
		{
			cart_bought = false;
			cart.clear();                 // 服务端校验全有或全无，成功后 retired
			reset_preview_to_baseline();
		}

		// 预览控件（照搬 UICashShop::apply_preview_controls）。
		apply_preview_controls();
	}

	// ============================================================
	// 预览沙盒（照搬 UICashShop.cpp:1208-1371）
	// ============================================================
	void UIWindowCashShop::init_preview_sandbox()
	{
		try
		{
			const CharLook& playerlook = Stage::get().get_player().get_look();
			if (playerlook.get_face() && playerlook.get_body() && playerlook.get_hair())
			{
				preview_actor.get_look() = playerlook;
				avatar_look = playerlook;
				avatar_look.set_direction(false);
				avatar_look.set_stance(Stance::Id::STAND1);
				avatar_look.set_expression(Expression::Id::DEFAULT);
				avatar_baseline = avatar_look;
			}
		}
		catch (...)
		{
			// 无角色上下文（调试预览）：由 CharLook 空守卫兜底不崩。
		}

		preview_physics.install_floor(0, PREVIEW_W - 1, FLOOR_Y);
		preview_ladder = Ladder(LADDER_X, LADDER_Y1, LADDER_Y2, true);
		preview_actor.use_sandbox_fht(&preview_physics.get_fht());
		preview_actor.get_stats().set_stat(MapleStat::Id::HP, 100);
		preview_actor.get_stats().set_stat(MapleStat::Id::MAXHP, 100);
		preview_actor.get_stats().init_totalstats();
		preview_actor.set_state(Char::State::STAND);
		preview_actor.set_direction(true);
		// 2026-12-10 修"梯子应可爬"：角色 spawn 在 PREVIEW_W/2=91，梯子 LADDER_X=146，
		// 相距55px 超出 Ladder::inrange → 按 UP 永不爬。移到梯子脚下 x=LADDER_X-2，
		// 与原生商城一致：角色站在梯子上，按 UP/DOWN 即可攀爬看装备背面。
		preview_actor.respawn(Point<int16_t>(LADDER_X - 2, static_cast<int16_t>(FLOOR_Y - 8)), false);
		preview_actor.set_direction(true);
		preview_hold_up = false;
		preview_hold_down = false;
	}

	void UIWindowCashShop::apply_preview_controls()
	{
		if (!preview_actor.is_climbing())
		{
			const Point<int16_t> pos = preview_actor.get_position();
			if (preview_hold_up && preview_ladder.inrange(pos, true))
				preview_actor.set_ladder(preview_ladder);
			else if (preview_hold_down && preview_ladder.inrange(pos, false))
				preview_actor.set_ladder(preview_ladder);
		}
		preview_actor.update(preview_physics);

		Stance::Id st = Stance::Id::STAND1;
		switch (preview_actor.get_char_state())
		{
		case Char::State::WALK:  st = Stance::Id::WALK1; break;
		case Char::State::FALL:  st = Stance::Id::JUMP; break;
		case Char::State::LADDER: st = Stance::Id::LADDER; break;
		case Char::State::ROPE:   st = Stance::Id::ROPE; break;
		case Char::State::PRONE:  st = Stance::Id::PRONE; break;
		default: break;
		}
		avatar_look.set_stance(st);
		avatar_look.set_direction(preview_actor.getflip());
		avatar_look.update(Constants::TIMESTEP);
	}

	Point<int16_t> UIWindowCashShop::preview_feet_art() const
	{
		// 2026-12-17 攀爬对齐：照原生 UICashShop::preview_feet_art(:2094-2099) 同构——
		// 返回「井左上角 + 物理坐标」。物理沙盒与角色都在井内 182 坐标系，LADDER_X=128 已是
		// 212 源图梯子中心×缩放后的井内位置，故角色脚底直接 = 物理坐标，不再做
		// (212-PREVIEW_W)/2=+15 的源图补偿（那是 212 坐标系遗留，正是偏右 31px 的根因），
		// 也不叠加背景平移 DX/DY（已归零）。
		const Point<int16_t> feet = preview_actor.get_position();
		// 调用处 (draw_preview:881/885) 已加 position+(PREVIEW_X,PREVIEW_Y)，故这里只返回井内相对坐标。
		return Point<int16_t>(
			static_cast<int16_t>(feet.x() + PREVIEW_BG_DX),
			static_cast<int16_t>(feet.y() + PREVIEW_BG_DY));
	}

	void UIWindowCashShop::reset_preview_to_baseline()
	{
		avatar_look = avatar_baseline;
		avatar_look.set_direction(false);
		avatar_look.set_stance(Stance::Id::STAND1);
		avatar_look.set_expression(Expression::Id::DEFAULT);
		try_on_items.clear();
		clear_preview_effect();
	}

	void UIWindowCashShop::clear_conflicting_try_ons(int32_t itemId)
	{
		const int32_t type = itemId / 10000;
		// 2026-12-12：装备类(type100-170)冲突也按同 type 清，脸/发(2/3)同理，
		// 避免旧试穿装叠加导致"穿戴效果看不出变化"。
		for (auto it = try_on_items.begin(); it != try_on_items.end();)
		{
			if (*it / 10000 == type)
			{
				// 从 avatar_look 移除该槽旧装（还原到 baseline 对应槽），再清集合
				it = try_on_items.erase(it);
			}
			else
				++it;
		}
		// 同槽冲突还原：重建 avatar_look 为 baseline 后重放剩余试穿项
		avatar_look = avatar_baseline;
		for (const int32_t id : try_on_items)
		{
			const int32_t t = id / 10000;
			if (t == 2) avatar_look.set_face(id);
			else if (t == 3) avatar_look.set_hair(id);
			else if (has_cash_item_effect(id)) { /* 特效单独处理 */ }
			else avatar_look.add_equip(id);
		}
	}

	void UIWindowCashShop::apply_try_on_item(int32_t itemId)
	{
		// 2026-12-12 修复"没法预览穿戴效果"：旧判断 type>=1&&type<=5 完全错误——
		// 帽子=100xxxx(type100)、上衣=104xxxx(type104) 等现金装备全被跳过，从不 add_equip。
		// 按原生 UICashShop::can_try_on/apply_try_on_item(:1981/:2323) 正确分派。
		if (itemId <= 0)
			return;
		const int32_t type = itemId / 10000;
		const int32_t prefix = itemId / 1000000;

		bool can_try = false;
		if (type == 2 || type == 3)          // 脸饰/发型券
			can_try = true;
		else if (has_cash_item_effect(itemId)) // 现金特效
			can_try = true;
		else if (prefix == 1 && !(type >= 180 && type <= 183)) // 角色装备1xxxxxx(排除宠物装180-183)
		{
			// 性别校验（原生 GetCommodityGender@0x4bb716）：非通用(2)且≠玩家性别→不可试穿
			const int8_t itemg = ItemData::get(itemId).get_gender();
			if (itemg != 2)
			{
				const bool female = Stage::get().get_player().get_stats().get_female();
				const int8_t want = female ? 1 : 0;
				if (itemg != want) can_try = false;
			}
			else can_try = true;
		}

		if (!can_try)
		{
			status_message = u8"该物品无法试穿";
			return;
		}

		clear_conflicting_try_ons(itemId);
		try_on_items.insert(itemId);
		avatar_look.set_direction(false);
		if (type == 2)
			avatar_look.set_face(itemId);
		else if (type == 3)
			avatar_look.set_hair(itemId);
		else if (has_cash_item_effect(itemId))
			set_preview_effect(itemId);
		else
			avatar_look.add_equip(itemId);
		avatar_look.set_stance(Stance::Id::STAND1);
		avatar_look.set_expression(Expression::Id::DEFAULT);
		status_message = u8"已试穿";
	}

	nl::node UIWindowCashShop::cash_item_effect_root(int32_t itemId) const
	{
		if (itemId <= 0)
			return {};
		const std::string prefix = "0" + std::to_string(itemId / 10000);
		const std::string strid = "0" + std::to_string(itemId);
		return nl::nx::Item["Cash"][prefix + ".img"][strid]["effect"];
	}

	nl::node UIWindowCashShop::cash_item_effect_stance(int32_t itemId) const
	{
		nl::node effect = cash_item_effect_root(itemId);
		if (!effect)
			return {};
		const char* literals[] = { "stand1", "stand", "default" };
		for (const char* lit : literals)
			if (nl::node hit = effect[lit])
				return hit;
		return effect["0"];
	}

	bool UIWindowCashShop::has_cash_item_effect(int32_t itemId) const
	{
		return static_cast<bool>(cash_item_effect_stance(itemId));
	}

	void UIWindowCashShop::clear_preview_effect()
	{
		preview_effect_item_id = 0;
		preview_effect = Animation();
		preview_effect_below = false;
	}

	void UIWindowCashShop::set_preview_effect(int32_t itemId)
	{
		nl::node src = cash_item_effect_stance(itemId);
		if (!src)
		{
			clear_preview_effect();
			return;
		}
		int32_t z = 0;
		if (src["z"].data_type() == nl::node::type::integer)
			z = src["z"];
		preview_effect_item_id = itemId;
		preview_effect_below = z < 0;
		preview_effect = Animation(src);
	}

	// ============================================================
	// 收包队列消费（主线程）
	// ============================================================
	std::mutex CashShopWindowSync::mtx;
	std::queue<CashShopWindowEvent> CashShopWindowSync::queue;

	void CashShopWindowSync::enqueue(CashShopWindowEvent event)
	{
		std::lock_guard<std::mutex> lk(mtx);
		queue.push(std::move(event));
	}

	void CashShopWindowSync::clear()
	{
		std::lock_guard<std::mutex> lk(mtx);
		while (!queue.empty())
			queue.pop();
	}

	void CashShopWindowSync::pump()
	{
		// 在锁内一次性 swap 出来，锁外处理，避免持锁调用 UI::emplace。
		std::queue<CashShopWindowEvent> local;
		{
			std::lock_guard<std::mutex> lk(mtx);
			local.swap(queue);
		}

		while (!local.empty())
		{
			CashShopWindowEvent ev = std::move(local.front());
			local.pop();

			auto ui = UI::get().get_element<UIWindowCashShop>();
			if (ev.kind == 0)   // OPEN：窗口由收包事件在主线程创建
			{
				if (!ui)
				{
					UI::get().emplace<UIWindowCashShop>();
					ui = UI::get().get_element<UIWindowCashShop>();
				}
				if (ui)
					ui->apply_open(ev.cash);
				continue;
			}
			if (!ui)
			{
				LOG(LOG_DEBUG, LOG_TAG << " pump: drop resp=" << static_cast<int>(ev.kind)
					<< " (window not open)");
				continue;
			}
			switch (ev.kind)
			{
			case 1:  ui->apply_catalog(ev.clear, ev.tab, ev.cat, ev.rows); break;
			case 2:  ui->apply_buy(ev.code, ev.itemId); break;
			case 3:  ui->apply_cash(ev.cash); break;
			case 4:  ui->apply_buy_cart(ev.code, ev.itemId, ev.delivered, ev.spent); break;
			case 5:  ui->apply_index(ev.index); break;
			case 6:  ui->apply_taxonomy(ev.taxonomy); break;
			default: break;
			}
		}
	}
}
