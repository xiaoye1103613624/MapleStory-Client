////////////////////////////////////////////////////////////////////////////////
//  UIBagWindow 实现 — 见 .h
////////////////////////////////////////////////////////////////////////////////
#include "UIBagWindow.h"
#include "../../Util/UiAssetResolve.h"  // 2026-12-02 修复：扩展背包 tab 资源根统一走 resolver（对齐 UIItemInventory.cpp:74）
#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h" // Bag.img BtClose 四态按钮
#include "../Components/TwoSpriteButton.h" // 2026-12-01 问题4：tab 换成角色背包同款双态按钮
#include "UIItemInventory.h"          // 问题1（2026-12-01 真机截图修正）：构造时贴「现有道具」= UIItemInventory 右侧；
                                      // 旧版误贴 UIEquipInventory（角色装备窗），与截图左侧实际窗口不符
#include "UINotice.h"                 // 2026-12-01 EXPAND 二次确认：UIYesNo（复用本端确认框，不自造）
#include "../UI.h"                    // 问题1/P0：UI::get().get_element<>() / remove(TYPE) / emplace<UIYesNo>

#include "../../Graphics/Geometry.h"   // ColorBox 兜底背景
#include "../../Data/ItemData.h"
#include "../../Data/EquipData.h"          // 2026-12-02 双击穿戴：is_cash() 判定现金装备
#include "../../Net/Packets/BagPackets.h"
#include "../../Net/Packets/InventoryPackets.h" // 2026-12-02 双击穿戴：EquipItemPacket
#include "../../Util/Locale.h"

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

		// 2026-12-05 稀疏网格（SPARSE-STORAGE-PLAN §4.2 / D4=A）：
		// 按真实 slot 在 items[kind] 中找 item；空槽 / 过滤掉返回 nullptr。
		// 供 tooltip / doubleclick / rightclick 统一使用，O(n) n<=96。
		const BagSlotItem* find_by_slot(const std::vector<BagSlotItem>& vec, int16_t slot)
		{
			for (const auto& it : vec)
				if (it.slot == slot)
					return &it;
			return nullptr;
		}

		const char* TAB_KEYS[UIBagWindow::KINDS] = {
			"storagebag.tab.equip", "storagebag.tab.use", "storagebag.tab.setup",
			"storagebag.tab.etc", "storagebag.tab.cash"
		};

		// 2026-12-03 按钮几何对齐原生（用户第9轮：图标抛出宿主UI/间距与角色背包右上角一致）：
		// 原生范本 UIItemInventory.cpp:332-335 / :2237-2245 —— BtFull@(W-47,4)、
		// BtGather/BtSort@(W-31,4)，相邻按钮左上角间距 = 16px，图标 12×12，y=4。
		// 本窗 W=207、BtClose@(191,3)-(203,15)。四动作按同一 16px 间距、12×12 尺寸
		// 从右往左贴齐右缘：AUTO(127) SORT(143) MERGE(159) EXPAND(175)，中心距 16，
		// 最右 EXPAND 175+12=187 < close 左缘 191（留 4px，与原生 gather→close 同款），
		// 全部落在 dragarea(207×20) 内，不越界、不重叠。
		// 旧版 {91,115,139,163}+22×13 间距 24 且偏左、显得散在窗口外 → 本轮纠正。
		// 2026-12-04 五按钮像素级同高：orange-wz 实测 BtFull/BtSort/BtGather
		// origin=(6,6)、BtCoin origin=(0,0)，旧 ACTION_Y=4 + (W-w)/2 居中假设
		// 让三按钮画在 y=-2..10、BtCoin/close 在 y=3..15 —— 中心差 5px。
		// 统一 pos=center=(ACTION_X[i],3)+origin，stretch=12×12：
		// 四按钮绘制矩形 (127/143/159/175,3)-(x+12,15)，与 close(191,3)-(203,15)
		// 顶边全 y=3、高全 12。ACTION_Y 同步 4→3，action_at 热区自动跟随。
		constexpr int16_t ACTION_Y = 3;
		constexpr int16_t ACTION_W = 12;
		constexpr int16_t ACTION_H = 12;
		constexpr int16_t ACTION_X[4] = { 127, 143, 159, 175 };
		// 扩容硬顶：与服务端 BagWindowHandler.java:298-301 的
		// GameConfig("inventory_slot_limit",缺省 96) 同口径。达顶不可再扩（EXPAND 置灰+提示）。
		// 这是客户端已知的服务端配置依赖：若服务端把该配置改成非 96，此处需同步。
		// 2026-12-04：服务端 game_config inventory_slot_limit 实测为 192（dbx 核），
		// 与服务端 case7 hardCap 同源；旧的 96 会在 slotLimit∈[91,96) 时客户端提早判灰/拒绝。
		constexpr int16_t EXPAND_HARD_CAP = 192;

		// 2026-12-01 问题4：tab 底板位置与原生 UIItemInventory::tab_plate_pos(:164-167)
		// 完全同款（5+i*34, 24）。旧本窗用 y=22（手抄背景矩形中心），与角色背包分叉 2px。
		Point<int16_t> tab_plate_pos(int i)
		{
			return Point<int16_t>(static_cast<int16_t>(5 + i * 34), 24);
		}

		// 2026-12-04 拖拽自动切分类：itemId → 本窗 5 tab kind（0..4）。
		// 口径同服务端「按用途分类」判定：复用本端权威 API InventoryType::by_item_id
		// (Character/Inventory/InventoryType.cpp:26-42, header :41 声明)，按 itemId 首位
		// 1=装备/2=消耗/3=设置/4=其他/5=现金 分类，与本窗 TAB_KEYS(=equip/use/setup/etc/cash,
		// cpp:54-57) 和 BagPackets.h:6 的 kind(0装备/1消耗/2设置/3其他/4特殊) 同维度。
		// 严禁臆造号段规则：by_item_id 是本端与主背包/服务端 invType 共用的唯一分类真相源。
		// 边界：by_item_id 对 CASH(5)/DEC(6)/NONE(0) 返回值超出 tab 0..4，
		// 现金道具归「特殊」tab(4)，其余无法分类的保持调用方传入的当前 kind（兜底不误切）。
		int8_t kind_for_item_id(int32_t itemId, int8_t fallback_kind)
		{
			const InventoryType::Id t = InventoryType::by_item_id(itemId);
			switch (t)
			{
			case InventoryType::Id::EQUIP: return 0;  // 装备
			case InventoryType::Id::USE:   return 1;  // 消耗（卷轴 2xxxxx 属此类）
			case InventoryType::Id::SETUP: return 2;  // 设置
			case InventoryType::Id::ETC:   return 3;  // 其他
			case InventoryType::Id::CASH:  return 4;  // 特殊（现金/现金坐骑）
			default:                        return fallback_kind; // NONE/DEC：不误切
			}
		}
	}

	UIBagWindow::UIBagWindow()
	{
		// 2026-12-01 资源回归：用户指出「收纳背包用的是 UI.wz 里的 UI，不是主背包 Item」。
		// 依据：live E:/MXD/BeiDou-Client-xy/Data/UI/Bag.img（由 收纳背包/UI.wz 导入，GMS key）
		// 经 tools/_wz.py 实测节点树：Bag/backgrnd 207x248(origin 0,0)、Bag/BtClose 四态 12x12。
		// 顶层多一层 Bag（不同于 UIWindow.img/Item/backgrnd），此处为真实层级。
		nl::node bag = nl::nx::UI["Bag.img"]["Bag"];
		if (bag)
		{
			nl::node bg = bag["backgrnd"];
			if (bg)
				backgrnd = Texture(bg);
			LOG(LOG_INFO, "[UIBagWindow] Bag.img/Bag loaded: backgrnd="
			    << backgrnd.is_valid() << " dim=" << backgrnd.width() << "x" << backgrnd.height());
		}
		else
		{
			// 回退：Bag.img 缺失（未导入/resource-probe 未收录）时用主背包 backgrnd 兜底，
			// draw() 再退 ColorBox。绝不让窗口变成纯色块而无法辨认。
			// 2026-12-02 修复：UI["Item"] 无 .img 后缀恒空，改走 resolver（原生 UIItemInventory.cpp:187 同款）
			nl::node Item = UiAssetResolve::window("Item");
			nl::node bg = Item["backgrnd"];
			if (!bg) bg = nl::nx::UI["UIWindow.img"]["Item"]["backgrnd"];
			if (bg) backgrnd = Texture(bg);
			LOG(LOG_WARN, "[UIBagWindow] Bag.img/Bag missing; fallback to Item/backgrnd");
		}

		// 2026-12-01 问题4：tab 视觉/交互整体换成角色背包 UIItemInventory 分支。
		// 原生范本 UIItemInventory.cpp:264-295：底板 = New["Tab0"(灰)/"Tab1"(粉)] 的
		// TwoSpriteButton（整块 34px 可点、hover/press 给粉色反馈）；文字 =
		// Item["Tab"]["disabled"/"enabled"] 烘焙贴图叠在 plate+(3,1)（:589-598）；
		// 选中态由 set_state(PRESSED/NORMAL) 切换（:861-864）。本窗此前用
		// AreaButton+自绘 Locale::text+手抄 ink_offset，视觉/命中与角色背包分叉，
		// 正是用户"标签切换整体 UI 换成角色背包分支"要消掉的差异。整体照搬同款。
		// 2026-12-02 真根因修复：原 nl::nx::UI["Item"] 缺 .img 后缀，IMG 后端恒空
		// → New["Tab0"/"Tab1"][k]、Tab["disabled"/"enabled"][k] 全取不到，tab 底板/文字不可见。
		// 对齐原生 UIItemInventory.cpp:187 用 resolver：UIWindow2.img["Item"] 优先，UIWindow.img 兜底。
		nl::node Item = UiAssetResolve::window("Item");
		nl::node New = Item["New"];
		nl::node Tab = Item["Tab"];
		nl::node tab_disabled = Tab["disabled"];
		nl::node tab_enabled = Tab["enabled"];
		for (int i = 0; i < KINDS; ++i)
		{
			const std::string k = std::to_string(i);
			// 底板双态贴图 + 烘焙文字贴图（缺节点则留空，draw 时跳过，不崩）。
			if (New["Tab0"][k] && New["Tab1"][k])
			{
				buttons[static_cast<uint16_t>(BT_TAB0 + i)] = std::make_unique<TwoSpriteButton>(
					New["Tab0"][k], New["Tab1"][k], tab_plate_pos(i));
			}
			else
			{
				buttons[static_cast<uint16_t>(BT_TAB0 + i)] = std::make_unique<AreaButton>(
					tab_plate_pos(i), Point<int16_t>(34, 18));
			}
			if (tab_disabled[k]) tab_text_normal[i] = Texture(tab_disabled[k]);
			if (tab_enabled[k]) tab_text_pressed[i] = Texture(tab_enabled[k]);
		}
		// 初始选中态与角色背包一致：BT_TAB0 = PRESSED，其余 NORMAL。
		if (auto* b = buttons.find(BT_TAB0) != buttons.end() ? buttons[BT_TAB0].get() : nullptr)
			b->set_state(Button::State::PRESSED);
		// 2026-12-01 四操作按钮（AUTO/SORT/MERGE/EXPAND）：文字兜底 AreaButton。
		// 素材决策：lead 用 orange-wz get_detail 复核 Bag.img/Bag 只有 BtClose/BtOreBag/
		// backgrnd/tab*，无 BtAuto/BtExpand/BtSort（早前 FIND 是判断变量写错的假阳性），
		// 故不能用 MapleButton 四态真贴图，改 AreaButton + draw() 里的可见文字标签。
		for (int i = 0; i < 4; ++i)
		{
			buttons[static_cast<uint16_t>(BT_AUTO + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(ACTION_X[i], ACTION_Y), Point<int16_t>(ACTION_W, ACTION_H));
		}
		// 2026-12-02 问题④：改用 live UIWindow.img/Item 原生 12x12 小按钮图标。
		// orange-wz probe 实测（128B DEFAULT_KEY + TSPHKw==，ARGB8888 PNG 导出）：
		//   Item/BtSort/normal/0   12x12 红底横线（SORT 整理）
		//   Item/BtGather/normal/0 12x12 红底上箭头（MERGE 合并）
		//   Item/BtCoin/normal/0   14x14 金币（EXPAND 点券扩充）
		//   Item/BtFull/normal/0   12x12 红底右箭头（AUTO 收进）
		// 与 tab 同走 UiAssetResolve::window("Item")（UIWindow2→UIWindow），
		// 缺节点回退 UIWindow.img，仍缺则 action_icons[i] 无效 → draw 回退文字按钮。
		static const char* ACTION_ICON_KEYS[4] = {
			"BtFull", "BtSort", "BtGather", "BtCoin"
		};
		nl::node action_root = UiAssetResolve::window("Item");
		for (int i = 0; i < 4; ++i)
		{
			nl::node icon_node = action_root[ACTION_ICON_KEYS[i]]["normal"]["0"];
			if (!icon_node)
				icon_node = nl::nx::UI["UIWindow.img"]["Item"][ACTION_ICON_KEYS[i]]["normal"]["0"];
			if (icon_node)
				action_icons[i] = Texture(icon_node);
		}
		// 2026-12-03 问题5：未解锁槽位改用角色背包原生占位贴图（用户"用角色背包默认的占用图标"）。
		// 证据：orange-wz MCP get_node_detail UIWindow.img/Item/disabled = 32×32 ARGB8888
		// CANVAS（probe: _xy_test_temp/bagui_5fix_probe_out.txt）；原生角色背包
		// UIItemInventory.cpp:259 `disabled = Item["disabled"]`、:542-543
		// `if (abs > numslots) disabled.draw(position + slotpos);` 即用此贴图表达"未解锁格"。
		// 自绘灰叉号（旧 cpp:425-435）仅在贴图缺失时兜底保留。
		nl::node disabled_node = action_root["disabled"];
		if (!disabled_node)
			disabled_node = nl::nx::UI["UIWindow.img"]["Item"]["disabled"];
		if (disabled_node)
			slot_disabled_icon = Texture(disabled_node);
		LOG(LOG_INFO, "[UIBagWindow] action buttons created (AUTO/SORT/MERGE/EXPAND) native-icon @top-right"
		    << "; slot_disabled_icon=" << slot_disabled_icon.is_valid());

		// 关闭按钮：优先 Bag.img/Bag/BtClose 四态 12x12（origin 0,0）；缺态 MapleButton 自动回退 normal。
		// 兜底通用 close_btn，最后才退 AreaButton（旧实现只有 AreaButton，贴图/交互都缺）。
		nl::node close = bag ? bag["BtClose"] : nl::node();
		if (!close) close = nl::nx::UI["Basic.img"]["BtClose"];
		if (close)
			buttons[BT_CLOSE] = std::make_unique<MapleButton>(close, Point<int16_t>(WIN_W - 16, 3));
		else
			buttons[BT_CLOSE] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 16, 3), Point<int16_t>(12, 12));
		LOG(LOG_INFO, "[UIBagWindow] close button src=" << (close ? (bag ? "Bag.img/Bag/BtClose" : "Basic.img/BtClose") : "AreaButton"));

		// 问题3（2026-12-01 真机截图修正）：白格区右侧此前只有 BT_PAGE_UP/DOWN 两个
		// 翻页 AreaButton（旧 cpp:129-130），没有真正的滚动条。现改为真 Slider 组件：
		//   · type=4 → Slider.cpp:44 拼 "VScr4"，本端 Basic.img/VScr4 经 orange-wz 实测存在
		//     （enabled/prev0,prev1,next0,next1,thumb0...，thumb 15x13），无需回退 VScr5；
		//   · vertical=Range(GRID_Y=50, 205) —— 问题4（真机截图）根因修复：原上界 220
		//     （GRID_Y+ROWS*PITCH_Y=220）让 slider 滑轨/箭头底部压到 y≈224 的白色搜索输入框，
		//     视觉越界到格子区之外。末行白格底 = GRID_Y + 4*PITCH_Y + CELL = 50+136+31 = 217，
		//     滑轨收到 205（末行格内、留 12px 给底部页码行 y=220），不再压白色输入框；
		//   · x=188 落在 5 列白格右缘（8+4*36+31=183）与窗口右缘（207）之间，不与格子重叠；
		//   · unitrows=1、rowmax=1 初始不可滚；sync_slider() 按当前分类条目数动态 setrows
		//     （每档对应一页 25 格，rowmax=pages-1），与 UIItemInventory.cpp:446-455 同款用法。
		//   · 回调只改 page + rebuild_icons，不碰 pending_close，不存在 UIYesNo 那种
		//     延迟异步回调捕获已析构 this 的 UAF 风险（同窗 P0 关闭链见 .h:128-143）。
		// 问题4：vertical 上界从 GRID_Y+ROWS*PITCH_Y(=220) 收到 205，避免底部压住搜索输入框。
		slider = Slider(4, Range<int16_t>(GRID_Y, 205), 188, 1, 1,
			[&](bool upwards)
			{
				const int16_t oldpage = page;
				page += upwards ? -1 : 1;
				page = std::max<int16_t>(0, page);
				rebuild_icons();
				LOG(LOG_INFO, "[UIBagWindow] slider moved " << oldpage << "->" << page
				    << " (upwards=" << (upwards ? 1 : 0) << ")");
			});

		// 2026-12-01：构造时 AUTO 默认 OFF（auto_on=false）、其余可用。
		// 重开 UI 重建本对象 → auto_on 复位 false。
		sync_action_buttons();

		// 底部搜索框（207×248，y≈222..242）。
		search_field = Textfield(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
		                         Rectangle<int16_t>(8, 224, 190, 242), 32, 10);
		search_field.set_text_callback([&]() { page = 0; rebuild_icons(); });

		count_label = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE);
		page_label = Text(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::WHITE);

		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 20);

		// 问题1（2026-12-01 真机截图修正）：收纳背包应吸附在「现有道具」= UIItemInventory 右侧，
		// 不是 UIEquipInventory（角色装备窗）。证据：用户截图左侧窗口标题为「现有道具」，
		// 对应 IO/UITypes/UIItemInventory.cpp:180 UIItemInventory 构造（TYPE=ITEMINVENTORY，
		// UIItemInventory.h:32）；旧代码 cpp:156-158 误取 UIEquipInventory，导致吸附到装备窗。
		// 用 anchor_right_of_box（UIElement.h:356 / cpp:136-155）：传宿主窗 box_pos+box_size，
		// 顶边齐、右侧放不下自动翻左侧、末尾 clamp 回视口。
		// 调用时机：必须在 dimension 赋值之后（anchor 内部用本窗 dimension 算越界），
		// 且宿主窗 get_position/get_dimension（UIElement.h:415/416）已就绪。
		// 宿主窗未打开（get_element 返回空 Optional）时退回原 center_if_position_unset 居中。
		// 注意：anchor/center 只写 position；随后 clamp_drag_position() 统一夹回视口，
		// 且 center 的"尊重用户拖动"判定（UIDragElement.h:107-114）保证用户拖过的窗不被强制重定位。
		// 2026-12-01 位置记忆补齐（Owner 闭环）：UIDragElement 基类构造(:84)已
		// position = Setting<PosBAGWINDOW>::load()，拖动松手基类 remove_cursor/
		// send_cursor(:33-43/:64-72)已 save(position)。但旧实现下方无条件
		// anchor_right_of_box(UIItemInventory) 覆盖已保存坐标 → 玩家拖过的位置
		// 每次重开都丢。修法：先判断 load() 是否偏离默认值（=用户拖过），
		// 拖过则保留 position，只在首次打开才 anchor/center。
		const Point<int16_t> savedpos = Setting<PosBAGWINDOW>::get().load();
		const Point<int16_t> defpos = PosBAGWINDOW().load();
		const bool user_moved = (savedpos.x() != defpos.x() || savedpos.y() != defpos.y());
		// 2026-12-04 吸附跟随：用户拖过的窗位置权威，禁自动重锚；
		// 未拖过则开跟随，update() 检测宿主 dimension 变化重锚。
		anchor_follow_enabled = !user_moved;
		if (user_moved)
		{
			position = savedpos;
			LOG(LOG_INFO, "[UIBagWindow] restored saved position=("
			    << position.x() << "," << position.y() << ")");
		}
		else
		{
			bool anchored = false;
			if (auto inv = UI::get().get_element<UIItemInventory>())
			{
				anchor_right_of_box(inv->get_position(), inv->get_dimension());
				anchored = true;
				// 记录宿主尺寸基线：update() 据此检测 enable_full 展开/收缩。
				last_host_dim = inv->get_dimension();
				last_host_pos = inv->get_position(); // 2026-12-05 宿主位置基线
				LOG(LOG_INFO, "[UIBagWindow] anchored right of UIItemInventory pos=("
				    << position.x() << "," << position.y() << ") dim=("
				    << last_host_dim.x() << "," << last_host_dim.y() << ")");
			}
			if (!anchored)
				center_if_position_unset(dimension);
		}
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

	// 2026-12-05 single-way linkage: only set pending_close; remove deferred to update().
	void UIBagWindow::request_close()
	{
		if (pending_close)
			return;
		LOG(LOG_INFO, "[UIBagWindow] request_close from host; deferring to update()");
		pending_close = true;
	}

	void UIBagWindow::apply_snapshot(const BagWindowSnapshot& snap)
	{
		if (snap.kind < 0 || snap.kind >= KINDS)
			return;
		items[snap.kind] = snap.items;
		slot_limits[snap.kind] = snap.slotLimit;
		at_capacity_flags[snap.kind] = snap.atCapacity;  // 2026-12-01：按 kind 落地，切 tab 不串味
		has_data[snap.kind] = true;
		if (snap.kind == kind)
		{
			slot_limit = snap.slotLimit;
			at_capacity = snap.atCapacity;
			rebuild_icons();
			// AUTO 开关回弹：action5 发包后 auto_on=true（按钮 PRESSED 防重复点），
			// 该 kind 快照落地即"本次收集已完成"→ 回弹 OFF 让按钮可再次按。
			// 首开/切 tab 时 auto_on 本就是 false，回弹无副作用。
			if (auto_on)
			{
				auto_on = false;
				LOG(LOG_INFO, "[UIBagWindow] AUTO re-armed (snapshot landed, kind=" << static_cast<int>(kind) << ")");
			}
			sync_action_buttons();   // 上限状态变化 → EXPAND 可能需置灰/恢复
		}
		LOG(LOG_INFO, "[UIBagWindow] snapshot kind=" << static_cast<int>(snap.kind)
		    << " slotLimit=" << snap.slotLimit << " atCapacity=" << (snap.atCapacity ? 1 : 0)
		    << " items=" << snap.items.size());
	}

	// 2026-12-05 三层守卫：扩展背包「抓取丢掉」必须对齐原生角色背包
	// UIItemInventory::ItemIcon::drop_on_stage (UIItemInventory.cpp:2396-2450)：
	//   ① cashitem → UIOk 拒绝，不发包；
	//   ② untradable → UIYesNo 二次确认，YES 才继续；
	//   ③ count>1 → UIEnterNumber 数量框，确认后按 qty 发包；count<=1 直接 qty=1。
	// 原生靠 ItemIcon 构造时传入的 cashitem/untradable/count 三个成员；扩展快照
	// BagSlotItem 只有 cash 无 untradable（BagWindowSync.h:22-28），故 cash/untradable
	// 改从 ItemData::get(itemId) 按 itemId 查询（Data/ItemData.h:34,40），不改 wire、零回归。
	void UIBagWindow::BagItemIcon::drop_on_stage() const
	{
		// P0 UAF 防御（同 cpp:789-793 存入数量框 / :1109-1113 EXPAND 确认框）：
		// UIYesNo/UIEnterNumber/UIOk 回调均为延迟触发，用户可能先关窗再点确认，
		// 捕获 this 会读到已析构对象。这里一律按值捕获标量 + 值语义 lambda，回调不碰 this。
		const int8_t drop_kind = kind;
		const int16_t drop_slot = slot;
		const int32_t drop_item_id = itemId;
		const int16_t count = quantity;

		const ItemData& itemdata = ItemData::get(drop_item_id);
		const bool is_cash = itemdata.is_cashitem();
		const bool is_untradable = itemdata.is_untradable();

		const std::string dropmessage = Locale::text("inventory.drop_quantity");
		const std::string untradablemessage = Locale::text("inventory.drop_untradable");
		const std::string cashmessage = Locale::text("inventory.drop_cash");

		auto do_drop = [drop_kind, drop_slot, drop_item_id](int16_t qty) {
			BagWindowPacket::drop_stage(drop_kind, drop_slot, qty).dispatch();
			LOG(LOG_INFO, "[UIBagWindow] drag-to-stage DROP_STAGE kind=" << static_cast<int>(drop_kind)
			    << " slot=" << drop_slot << " itemId=" << drop_item_id << " qty=" << qty);
		};
		auto ask_quantity = [do_drop, dropmessage](int16_t maxcount) {
			UI::get().emplace<UIEnterNumber>(
			    dropmessage,
			    [do_drop](int32_t qty) { do_drop(static_cast<int16_t>(qty)); },
			    maxcount, maxcount);
		};

		// ① 现金道具：拒绝，不发包（对齐原生 :2403-2406）
		if (is_cash)
		{
			UI::get().emplace<UIOk>(cashmessage, [](bool) {});
			return;
		}

		// ② 不可交易：二次确认，YES 才继续（对齐原生 :2409-2431）
		auto after_untradable_confirm = [ask_quantity, do_drop, count](bool ok) {
			if (!ok)
				return;
			if (count <= 1)
				do_drop(1);
			else
				ask_quantity(count);
		};
		if (is_untradable)
		{
			UI::get().emplace<UIYesNo>(untradablemessage, after_untradable_confirm);
			return;
		}

		// ③ 普通道具：count>1 数量框，count<=1 直接 qty=1（对齐原生 :2435-2447）
		if (count <= 1)
			do_drop(1);
		else
			ask_quantity(count);
	}

	void UIBagWindow::rebuild_icons()
	{
		for (auto& ic : icons)
			ic.reset();

		// 2026-12-05 稀疏网格（SPARSE-STORAGE-PLAN §4.2 / C1）：
		// 网格可见格 s(0..24) ⇔ 真实 slot = page*VISIBLE + s。分页按 slot_limit
		// 计算（空槽也占页，才能"拖到任意空槽"），不再按 filtered.size()。
		const int16_t pages = std::max<int16_t>(1, static_cast<int16_t>(
			(slot_limit + VISIBLE - 1) / VISIBLE));
		if (page >= pages)
			page = pages - 1;
		if (page < 0)
			page = 0;

		// D4=A：搜索过滤后仍按真实 slot 放回网格——命中项显示在原 slot，中间留空，
		// 不做紧凑排列（双映射会让视觉落点与真实落点脱节，不推荐）。
		for (const auto& it : items[kind])
		{
			if (!name_matches(it.itemId, search_field.get_text()))
				continue;
			const int cell = static_cast<int>(it.slot) - page * VISIBLE;
			if (cell < 0 || cell >= VISIBLE)
				continue;  // 不在本页
			// 2026-12-05 扩展背包卡片图标统一口径：改走 get_display_icon（prefix228/229/238→iconRaw），
			// 与全仓 20+ 处及原生背包 UIItemInventory.cpp:657 一致，替换原 get_icon(it.cash)。
			// 注：现金道具图标按项目统一口径变化（get_display_icon 仅按 prefix判定，非卡现金道具 iconRaw→icon），符合项目口径。
			const Texture& tex = ItemData::get_display_icon(it.itemId);
			// 2026-12-01/12-02 数量显示口径：kind==0 装备或 quantity<=0 → -1 隐藏数量，
			// 其它分类传真实数量。BagItemIcon 保留 it.quantity 原值，拆栈/发包零回归。
			const int16_t display_count = (kind == 0 || it.quantity <= 0) ? -1 : it.quantity;
			icons[cell] = std::make_unique<Icon>(
				std::make_unique<BagItemIcon>(static_cast<int8_t>(kind), it.slot,
				                              it.itemId, it.quantity),
				tex, display_count);
			icons[cell]->set_cash(it.cash);
		}
		sync_slider();  // 问题3：条目数/搜索过滤变化后同步 Slider 可滚范围
	}

	// 问题3（2026-12-01）：按当前页总量动态设 Slider 行程。
	// 每档=一页 VISIBLE=25 格：unitrows=1、rowmax=pages-1（Slider::setrows 内部 rowmax=rm-ur）。
	// 与 rebuild_icons 的过滤口径一致（都过 name_matches），避免搜索后滑块范围与内容不匹配。
	void UIBagWindow::sync_slider()
	{
		// 2026-12-05 稀疏网格：页数按 slot_limit（总容量）而非道具数——空槽也占页，
		// 才能翻到后面的空槽拖放。与 rebuild_icons 的分页口径严格一致。
		const int16_t pages = std::max<int16_t>(1, static_cast<int16_t>(
			(slot_limit + VISIBLE - 1) / VISIBLE));  // 空窗也保留 1 页
		// Slider::setrows(nr, ur, rm) 内部 rowmax=rm-ur、row=nr（Slider.cpp:114-118）。
		// 传 nr=page 保证切页后滑块位置与当前页一致；ur=1、rm=pages → 内部 rowmax=pages-1。
		slider.setrows(page, 1, pages);
		LOG(LOG_INFO, "[UIBagWindow] slider synced: slotLimit=" << slot_limit
		    << " pages=" << pages << " row=" << page << " rowmax=" << (pages - 1));
	}

	void UIBagWindow::draw(float inter) const
	{
		if (backgrnd.is_valid())
			backgrnd.draw(position);
		else
			ColorBox(WIN_W, WIN_H, Color::Name::GAUGEGREEN, 0.35f).draw(position);

		// 2026-12-02 问题① 真根因修复（tab 只有背景没有标签名）：
		// 烘焙文字贴图本身正确（orange-wz 导出 Item/Tab/disabled/0 实测 26x14
		// ARGB8888 PNG，肉眼为"装备"二字；UIWindow.img 与 UIWindow2.img 均存在）。
		// 真因是绘制顺序：旧代码在本函数前段先画文字贴图，末尾 UIElement::draw_buttons
		// 再画不透明 Tab0 底板（34x18 灰色实心，MCP 导出确认），把文字整个盖住。
		// 原生范本 UIItemInventory.cpp:569 先 draw_buttons，:590-599 后叠文字。
		// 此处删除前置绘制，统一移到 draw_buttons 之后绘制（见下方）。

		// 网格 + 图标 + 数量（Icon::set_count 已画 ItemNo）
		for (int16_t i = 0; i < VISIBLE; ++i)
		{
			const int16_t col = i % COLS;
			const int16_t row = i / COLS;
			const Point<int16_t> cp(position.x() + GRID_X + col * PITCH_X,
			                        position.y() + GRID_Y + row * PITCH_Y);
			// 2026-12-03 问题5 再修（用户第9轮：未激活占用图标要用角色背包默认的，不要自绘叉号）：
			// 原生角色背包 UIItemInventory.cpp:543 未解锁格画 disabled = Item["disabled"]
			// （orange-wz MCP 实证 32×32 ARGB8888 贴图，probe 见 bagui_5fix_probe_out.txt）。
			// 本窗改用同一张原生贴图；仅当贴图缺失（资源未导入）才回退旧自绘灰叉，零崩溃。
			// 2026-12-05 稀疏网格（C2）：本页可见格 i 对应真实 slot=page*VISIBLE+i，
			// 超过 slot_limit 才是未解锁（旧 i<slot_limit 会让第 2 页全判锁定）。
			const bool unlocked = (page * VISIBLE + i < slot_limit);
			if (unlocked)
				ColorBox(CELL, CELL, Color::Name::WHITE, 0.18f).draw(cp);
			else if (slot_disabled_icon.is_valid())
				slot_disabled_icon.draw(cp);
			else
			{
				// 兜底（原生 disabled 节点缺失时）：暗底 + 灰色 X。
				ColorBox(CELL, CELL, Color::Name::BLACK, 0.30f).draw(cp);
				const int16_t inset = 8;
				for (int16_t t = 0; t < CELL - 2 * inset; t += 2)
				{
					ColorBox(2, 2, Color::Name::LIGHTGREY, 0.55f).draw(
						cp + Point<int16_t>(static_cast<int16_t>(inset + t),
											static_cast<int16_t>(inset + t)));
					ColorBox(2, 2, Color::Name::LIGHTGREY, 0.55f).draw(
						cp + Point<int16_t>(static_cast<int16_t>(CELL - inset - t - 2),
											static_cast<int16_t>(inset + t)));
				}
			}
			if (icons[i])
			{
				// 2026-12-01 问题3「抓取图标跑到鼠标左上方」结构性真因修复：
				// 原生 UIItemInventory.cpp:535-536 是 set_cell(slotpos)+draw_at(position)，
				// Icon 的 cell 是"绘制/命中/拖拽偏移"三者的唯一真源（Icon.h:119-124）。
				// 本窗旧实现只 icons[i]->draw(cp)，从不 set_cell → Icon::cell 恒 (0,0)
				// （Icon.h:159 默认构造）→ start_drag_at(position,cursor) 在 Icon.cpp:182
				// 算出 cursoroffset = cursor - position - (0,0)，dragdraw(Icon.cpp:116)
				// 画在 cursor-cursoroffset = position，即窗口左上角，正是"图标在鼠标左上方"。
				// 修法：绘制前把本格左上角写进 Icon，再用 draw_at(position)（与原生同款）。
				// cp 已是"本格左上角绝对坐标"，这里要写的是"相对窗口的格左上角" = cp - position。
				icons[i]->set_cell(Point<int16_t>(GRID_X + col * PITCH_X,
				                                 GRID_Y + row * PITCH_Y));
				icons[i]->draw_at(position);
			}
		}

		// N/M 上限 + 页码：draw 为 const，用局部 Text 绘制（不修改成员）。
		// 2026-12-01：M 改读快照镜像 slot_limit（= slot_limits[kind]，服务端已改为
		// 独立每类 5 格、每次扩 +5；不再是主背包 slotmax），与 README:48 口径一致。
		Text cnt(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
			Locale::text("storagebag.count") + " "
			+ std::to_string(items[kind].size()) + "/" + std::to_string(slot_limit));
		cnt.draw(position + Point<int16_t>(72, 220));
		// 2026-12-05 稀疏网格：页码按 slot_limit 计（空槽也占页），与 rebuild/slider 同口径。
		const int16_t pages = std::max<int16_t>(1, static_cast<int16_t>(
			(slot_limit + VISIBLE - 1) / VISIBLE));
		Text pg(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::WHITE,
			std::to_string(page + 1) + "/" + std::to_string(pages));
		pg.draw(position + Point<int16_t>(WIN_W - 30, 220));

		search_field.draw(position);

		// 问题3：真 Slider（Basic.img/VScr4）绘制在白格区右缘 x=188、y=50..205（问题4 收窄后）。
		// UIElement::draw_buttons 只画 buttons map 里的按钮，Slider 不在其中，须显式 draw。
		slider.draw(position);

		// 2026-12-02 问题④：四操作按钮优先用原生 12x12 图标（红底白线、与标题条
		// 配色一致、尺寸固定不溢出）；图标居中放在 22x13 命中框内，禁用态降透明度。
		// 缺图标节点则回退 draw_text_button（改进：不透明底框 + A11M 不溢出）。
		const char* ACTION_LABELS[4] = { "A", "S", "M", "+" };
		for (int i = 0; i < 4; ++i)
		{
			const Point<int16_t> at(position.x() + ACTION_X[i], position.y() + ACTION_Y);
			// 2026-12-04 金币按钮灰根因修复：draw 层旧判据 (i==3 ? at_capacity)
			// 与 sync 层(:597 slot_limit>=HARD_CAP)分裂——装满即灰，即使远未到硬顶。
			// 统一为：AUTO(i==0)按装满置灰，EXPAND(i==3)只在真硬顶置灰，与 sync 同源。
			const bool disabled = (i == 0) ? at_capacity
			                     : (i == 3) ? (slot_limit >= EXPAND_HARD_CAP) : false;
			if (action_icons[i].is_valid())
			{
				// 2026-12-04 五按钮像素级同高（orange-wz 实测 128B GMS key）：
				// BtFull/BtSort/BtGather 12×12 origin(6,6)；BtCoin 14×14 origin(0,0)。
				// 统一 center=pos=at+origin、stretch=12×12，顶边 y=3/高 12 与 close 齐。
				// 2026-12-04 bag-ui-sticky-audit 方案A：pos=center=(ACTION_X+origin, 3+origin)、
				// stretch=12×12。get_rectangle(:122-148) 实绘 = pos-center-origin=(ACTION_X,3)，
				// 四按钮全部 (127/143/159/175,3)-(x+12,15)，与 close(191,3)-(203,15) 顶边同高。
				// 旧 (ACTION_W-width)/2 居中假设对中心锚(6,6)减两次 → 三按钮 y=-2..10 高低不平。
				const Point<int16_t> icon_origin = action_icons[i].get_origin();
				const Point<int16_t> atpos(at.x() + icon_origin.x(), at.y() + icon_origin.y());
				const float opacity = disabled ? 0.45f : 1.0f;
				action_icons[i].draw(DrawArgument(atpos, atpos,
				                                  Point<int16_t>(ACTION_W, ACTION_H),
				                                  1.0f, 1.0f,
				                                  Color(1.0f, 1.0f, 1.0f, opacity), 0.0f));
			}
			else
			{
				draw_text_button(at, Point<int16_t>(ACTION_W, ACTION_H),
				                 ACTION_LABELS[i], disabled);
			}
		}

		// 关闭按钮等按钮贴图统一由 UIElement 绘制（原实现创建按钮却从未 draw，
		// BT_CLOSE 等形同虚设；2026-12-01 接通：Bag.img/BtClose 四态现在可见可点）。
		UIElement::draw_buttons(inter);

		// 2026-12-02 问题①：tab 文字必须在不透明底板之后叠画（原生
		// UIItemInventory.cpp:569 draw_buttons → :590-599 文字同款）。
		// 位置严格照搬原生 tab_plate_pos(i)+(3,1)，选中用 enabled、未选用 disabled。
		for (int i = 0; i < KINDS; ++i)
		{
			const Texture& text = (i == kind && tab_text_pressed[i].is_valid())
				? tab_text_pressed[i] : tab_text_normal[i];
			if (text.is_valid())
				text.draw(position + tab_plate_pos(i) + Point<int16_t>(3, 1));
		}
	}

	// 2026-12-01：把 auto_on/at_capacity 反映到按钮 state。
	// AUTO 是可切换开关：ON → PRESSED（按下态，视觉"已开"），OFF → NORMAL。
	// 只有 at_capacity（袋满）才 DISABLED（UIElement.cpp:418 is_active()=false，
	// 点击不派发）。收满后 AUTO 无意义，置灰由 at_capacity 统一表达。
	void UIBagWindow::sync_action_buttons()
	{
		auto set = [&](uint16_t id, bool disabled) {
			if (auto btn = buttons.find(id); btn != buttons.end() && btn->second)
				btn->second->set_state(disabled ? Button::State::DISABLED : Button::State::NORMAL);
		};
		if (at_capacity)
			set(BT_AUTO, true);
		else if (auto btn = buttons.find(BT_AUTO); btn != buttons.end() && btn->second)
			btn->second->set_state(auto_on ? Button::State::PRESSED : Button::State::NORMAL);
		set(BT_SORT, false);
		set(BT_MERGE, false);
		// 2026-12-03 问题3 真根因修复：旧版 `set(BT_EXPAND, at_capacity)` 把
		// "袋子装满(atCapacity=StorageBag.isAtLimit()=items.size()>=slotLimit，服务端
		// BagWindowHandler.java:338 下发)"误当成"扩槽已达硬顶"，装满即置灰 EXPAND →
		// 用户想扩容时按钮点不动 = "金币扩容有提示但没效果"。真正的硬顶是
		// slotLimit >= EXPAND_HARD_CAP(96，服务端 case7:298-301 同一配置)，与装没装满无关。
		// 修：EXPAND 只在真正到达硬顶时禁用；装满仍可继续扩（扣点券加 5 格）。
		set(BT_EXPAND, slot_limit >= EXPAND_HARD_CAP);
	}

	// 文字兜底按钮自绘（仅当原生 BtSort/BtGather/BtCoin/BtFull 图标节点缺失时走这里）。
	// 2026-12-02 修复"看不清/字体溢出背景"：底框改高不透明度深色（0.72/0.45，
	// 不再 0.38 太透被标题条吃掉），字号用 A11M、标签压到 1 字符（A/S/M/+），
	// 保证 22x13 命中框内不溢出；垂直居中走 Text::y_for_ink_top（Text.h:152-170）。
	// draw 为 const，局部 Text 不修改成员。
	void UIBagWindow::draw_text_button(Point<int16_t> at, Point<int16_t> dim,
	                                    const std::string& label, bool disabled) const
	{
		ColorBox(dim.x(), dim.y(), Color::Name::BLACK, disabled ? 0.45f : 0.72f).draw(at);
		Text txt(Text::Font::A11M, Text::Alignment::CENTER,
		         disabled ? Color::Name::LIGHTGREY : Color::Name::WHITE, label);
		const int16_t ink_top = static_cast<int16_t>(at.y() + (dim.y() - txt.height()) / 2);
		txt.draw(DrawArgument(Point<int16_t>(
			static_cast<int16_t>(at.x() + dim.x() / 2), txt.y_for_ink_top(ink_top))));
	}

	void UIBagWindow::update()
	{
		// 2026-12-04 吸附跟随宿主展开收缩（bag-ui-sticky-audit 方案）：
		// 宿主 UIItemInventory 因 enable_full 切换 dimension（展开宠物/额外栏位）时，
		// 构造期算出的 position 不再贴齐宿主右缘。检测 dimension 变化即重锚，
		// 保留用户拖动保护（anchor_follow_enabled = !user_moved）。
		if (anchor_follow_enabled)
		{
			if (auto inv = UI::get().get_element<UIItemInventory>())
			{
				const Point<int16_t> hostpos = inv->get_position(); // 2026-12-05 位置也检测
				const Point<int16_t> hostdim = inv->get_dimension();
				if (hostpos != last_host_pos || hostdim != last_host_dim) // 2026-12-05 拖动/展开任一变化即重锚
				{
					anchor_right_of_box(hostpos, hostdim);
					last_host_pos = hostpos; // 2026-12-05
					last_host_dim = hostdim;
					clamp_drag_position();
					LOG(LOG_INFO, "[UIBagWindow] re-anchored on host dim change dim=("
					    << hostdim.x() << "," << hostdim.y() << ") pos=("
					    << position.x() << "," << position.y() << ")");
				}
			}
		}

		// 2026-12-02 two-step equip: after double-click WITHDRAW, wait until the
		// item appears in the player EQUIP inventory, then send EquipItemPacket.
		// Server has no direct bag->equip action; this client-side bridge closes it.
		if (pending_equip_itemid > 0)
		{
			if (++pending_equip_ticks > 600)   // ~10s at 60fps: give up silently
			{
				LOG(LOG_WARN, "[UIBagWindow] 2-step equip timed out item=" << pending_equip_itemid);
				pending_equip_itemid = 0;
			}
			if (pending_equip_itemid > 0)
			if (auto inv = UI::get().get_element<UIItemInventory>())
			{
				const int16_t src = inv->find_item_slot(pending_equip_itemid, InventoryType::Id::EQUIP);
				if (src > 0)
				{
					EquipItemPacket(src, pending_equip_slot, pending_equip_cash).dispatch();
					LOG(LOG_INFO, "[UIBagWindow] 2-step equip DONE item=" << pending_equip_itemid
					    << " src=" << src << " eqslot=" << static_cast<int>(pending_equip_slot));
					pending_equip_itemid = 0;
					pending_equip_slot = EquipSlot::Id::NONE;
					pending_equip_cash = false;
				}
			}
		}
		BagWindowSnapshot snap;
		while (BagWindowSync::pump(snap))
			apply_snapshot(snap);

		// P0 关闭闪退修复（0xc0000409 / ucrtbase fastfail）：
		// 关闭请求由 button_pressed/send_key 挂旗，真正的 UI::remove(TYPE) 推迟到这里。
		// 此时已脱离 UIElement::send_cursor 的 for(buttons) 迭代栈，
		// UI::remove → UIStateGame.cpp:1277 element.reset() 析构本窗时，
		// 不再有"回卷到 cpp:413 ++iter / cpp:436 set_state 写已释放 Button"的 UAF 路径。
		// 语义等价：玩家点关闭/按 ESC 后下一帧生效，观感无差异。
		if (pending_close)
		{
			pending_close = false;
			// 2026-12-01 UAF 根治（「关闭后打不开」头号根因）：drag_icon 持
			// icons[s].get() 裸指针跨窗存活（UIStateGame::draggedicon 是
			// Optional<Icon> 只存指针，Template/Optional.h:25-59）。本窗
			// UI::remove → element.reset() 析构 icons 数组后，全局 draggedicon
			// 指向已释放内存 = 悬空 UAF；玩家拖拽中按 ESC/点 X 关窗，
			// 下一帧 send_cursor 的 draggedicon 分支(:855-872)解引用野指针 →
			// 状态机卡死，表现为「关闭后打不开」。
			// 修法（最小侵入）：关闭前先清全局 draggedicon，再 remove(TYPE)。
			// 只在 drag_source_active（本窗确实发起过拖拽）时清，避免误清
			// 其它来源（技能/宏/角色背包）正在 dragging 的图标。
			if (drag_source_active && drag_source_icon)
			{
				// 来源精确：只有全局 draggedicon 仍指向本窗 icons[s] 才清；
				// 玩家中途改拖技能/其它背包图标时本窗不误清。
				UI::get().remove_icon_if(drag_source_icon);
				drag_source_active = false;
				drag_source_icon = nullptr;
				LOG(LOG_INFO, "[UIBagWindow] cleared draggedicon before close (UAF guard, source-matched)");
			}
			LOG(LOG_INFO, "[UIBagWindow] deferred close executed in update() (off send_cursor stack)");
			UI::get().remove(TYPE);
			return;
		}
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

	// 2026-12-01 互拖（拖入方向）：角色背包道具拖到本窗格子 → DEPOSIT(action2)。
	// 由 UIStateGame::drop_icon（:281-282 get_front→send_icon）调用。
	// 数据来源：角色背包 ItemIcon 的 get_inventory_slot()=正槽号、get_item_id()=道具ID、
	// get_inventory_tab()=真实 InventoryType（≠NONE，借此排除扩展背包自身图标）。
	bool UIBagWindow::send_icon(const Icon& icon, Point<int16_t> cursorpos)
	{
		// 2026-12-01 问题1/2 结构性真因修复（对齐原生 UIKeyConfig.cpp:971 范式）：
		// 落点必须用「拖动图标的视觉中心」而不是原始光标点。dragdraw 画在
		// cursor-cursoroffset（Icon.cpp:116）；从格子底部抓起时 cursoroffset.y≈30，
		// 用户把图标视觉放进目标格时原始 cursor 已在下一格/窗外，旧实现用原始
		// cursorpos 判 is_in_range + slot_at → DEPOSIT/MOVE 落空或落到错格，正是
		// "放不进角色背包/丢不掉"的手感。get_drag_drop_point(Icon.h:144-147)
		// 返回 cursor-cursoroffset+(16,16) = 预览图标中心，与所见即所得一致。
		const Point<int16_t> drop = icon.get_drag() ? icon.get_drag_drop_point(cursorpos) : cursorpos;
		if (!is_in_range(drop))
			return false;
		const size_t s = slot_at(drop);
		if (s >= VISIBLE)
			return false;
		const int16_t invSlot = icon.get_inventory_slot();
		const int32_t itemId = icon.get_item_id();

		// 2026-12-01 问题1「调整位置」：扩展背包自身图标拖到本窗另一格 = 同窗重排。
		// 识别契约：get_inventory_tab()==NONE 且 itemId>0（与 UIItemInventory::send_icon:1316
		// 的拖出识别同款，不会误收角色背包图标——后者返回真实 InventoryType）。
		// 2026-12-05 稀疏网格（C3）：目标真实 slot = page*VISIBLE+s（硬映射，
		// 可见格与真实 slot 一一对应，空槽也可落）；删掉旧 filtered[idx]->slot 映射。
		// 发 MOVE(action4, from, to)，服务端两槽交换/空槽直落后回整包快照。
		if (icon.get_inventory_tab() == InventoryType::Id::NONE && itemId > 0)
		{
			const int16_t from_slot = icon.get_inventory_slot();
			const int16_t to_slot = static_cast<int16_t>(page * VISIBLE + s);
			if (from_slot == to_slot)
				return true;  // 原格放下：无操作
			if (to_slot >= slot_limit)
				return false; // 超出已解锁上限（D1：占用/非法槽服务端也会拒）
			BagWindowPacket::move(static_cast<int8_t>(kind), from_slot, to_slot).dispatch();
			LOG(LOG_INFO, "[UIBagWindow] drag-reorder MOVE kind=" << static_cast<int>(kind)
			    << " from=" << from_slot << " to=" << to_slot);
			return true;
		}

		// 角色背包图标拖入：get_inventory_tab()!=NONE、invSlot>0、itemId>0。
		if (invSlot <= 0 || itemId <= 0)
			return false;

		// 2026-12-05 稀疏网格（C4）：目标真实槽 = page*VISIBLE+s 硬映射（空槽直落），
		// 删掉旧 filtered 映射（它把空槽按可见序号凑数，且占用格取 filtered slot）。
		// 服务端 storeAt D1=A：空槽直接 put(slot)，占用槽拒绝；wire 第 5 参已支持，零改。
		const int16_t target_bag_slot = static_cast<int16_t>(page * VISIBLE + s);
		if (target_bag_slot >= slot_limit)
			return false; // 超出已解锁上限，不发包

		const int16_t qty = icon.get_count();
		// 数量：可堆叠且 >1 时弹本端现成 UIEnterNumber（与 UIItemInventory.cpp:2267 同款），
		// 指定数量只控制"本次拖入多少"；服务端 DEPOSIT 目前按整栈取出（see handler case2），
		// 数量输入先作为交互入口保留，完整拆栈由服务端后续支持（见交付说明"未做到项"）。
		// 2026-12-04 拖拽自动切分类：DEPOSIT 的 kind 不再取「当前打开的 tab」，
		// 而是按 itemId 用途算出目标分类（同口径见匿名 namespace kind_for_item_id）。
		// 拖卷轴(2xxxxx→USE)自动进「消耗」、拖装备(1xxxxx→EQUIP)自动进「装备」，
		// 不受用户当前停在哪个 tab 影响（修复 BAG-9FIX-DEPLOY:22 标记的需求缺口）。
		const int8_t target_kind = kind_for_item_id(itemId, static_cast<int8_t>(kind));
		const int8_t deposit_kind = target_kind;
		// P0 UAF 防御（同 .h:141-155 关闭闪退链）：UIEnterNumber 回调是延迟的，
		// 用户可能先关窗再点确认——禁止捕获 this，按值捕获 kind。
		// target_bag_slot 按值捕获（同 kind/invSlot 的 UAF 防御不变量），
		// 延迟回调不碰 this 成员。
		auto do_deposit = [deposit_kind, invSlot, target_bag_slot](int32_t amount) {
			BagWindowPacket::deposit(deposit_kind, invSlot,
			                         static_cast<int16_t>(amount), target_bag_slot).dispatch();
			LOG(LOG_INFO, "[UIBagWindow] drag-in DEPOSIT kind=" << static_cast<int>(deposit_kind)
			    << " invSlot=" << invSlot << " amount=" << amount
			    << " targetBagSlot=" << target_bag_slot);
		};
		if (qty > 1)
			UI::get().emplace<UIEnterNumber>(Locale::text("storagebag.deposit_quantity"), do_deposit, qty, qty);
		else
			do_deposit(qty);

		// 发包后把本窗切到目标分类 tab，让用户看到道具进了对应分类。
		// 逐项复用 button_pressed 的 tab 切换范式（cpp:1064-1090），零特例：
		// 按钮选中态 + kind + page 归零 + 快照镜像回灌 + sync + rebuild + request_open。
		// 同分类（target_kind==kind）不切，普通拖拽零回归；切 tab 同步执行不进
		// UIEnterNumber 延迟回调（回调禁捕获 this，切 tab 碰成员必须在栈上做完）。
		if (target_kind != kind)
		{
			LOG(LOG_INFO, "[UIBagWindow] drag-in auto-switch tab: " << static_cast<int>(kind)
			    << " -> " << static_cast<int>(target_kind) << " itemId=" << itemId);
			if (auto* b = buttons.find(BT_TAB0 + kind) != buttons.end() ? buttons[BT_TAB0 + kind].get() : nullptr)
				b->set_state(Button::State::NORMAL);
			if (auto* b = buttons.find(BT_TAB0 + target_kind) != buttons.end() ? buttons[BT_TAB0 + target_kind].get() : nullptr)
				b->set_state(Button::State::PRESSED);
			kind = target_kind;
			page = 0;
			slot_limit = slot_limits[kind];
			at_capacity = at_capacity_flags[kind];
			sync_action_buttons();
			rebuild_icons();
			request_open();
		}
		return true;
	}

	// 2026-12-01 tooltip 补齐（对照 UIItemInventory::show_item:1852-1863）：
	// hover 本窗格子 → 按 itemId 走 UI::show_item；装备号段由 show_item 内部
	// 自动分流到 EquipTooltip（UIStateGame.cpp:1084-1090）。parent 用
	// ITEMINVENTORY（Tooltip.h:41-53 无 BAGWINDOW 枚举）；离开格子/窗口时 clear。
	void UIBagWindow::show_slot_tooltip(size_t s)
	{
		if (s >= VISIBLE || !icons[s])
			return;
		// 2026-12-05 稀疏网格（C5）：可见格 → 真实 slot → items[kind] 按 slot 找 item。
		const int16_t real = static_cast<int16_t>(page * VISIBLE + s);
		const BagSlotItem* it = find_by_slot(items[kind], real);
		if (!it || !name_matches(it->itemId, search_field.get_text()))
			return;
		UI::get().show_item(Tooltip::Parent::ITEMINVENTORY, it->itemId);
	}

	void UIBagWindow::clear_tooltip()
	{
		UI::get().clear_tooltip(Tooltip::Parent::ITEMINVENTORY);
		// 2026-12-03 问题1：按钮说明走 TEXT parent，与格子 tooltip（ITEMINVENTORY）分槽，
		// 离开本窗/命中变化时一并清，防常驻跟随。
		UI::get().clear_tooltip(Tooltip::Parent::TEXT);
	}

	// 2026-12-03 问题1：四操作按钮 hover 命中。坐标以本窗左上角为原点（ACTION_* 是相对坐标）。
	int UIBagWindow::action_at(Point<int16_t> cursorpos) const
	{
		const Point<int16_t> p = cursorpos - position;
		for (int i = 0; i < 4; ++i)
		{
			if (p.x() >= ACTION_X[i] && p.x() < ACTION_X[i] + ACTION_W
			    && p.y() >= ACTION_Y && p.y() < ACTION_Y + ACTION_H)
				return i;
		}
		return -1;
	}

	Cursor::State UIBagWindow::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 2026-12-01 结构性根治（前 5 轮补分支/调坐标全失败，换本质方案）：
		// 旧实现 FOCUSED=true + 本函数手写「窗外代理转发给 UIItemInventory」补丁
		// （旧 cpp:549-577），本质是给错误的焦点独占模型打补丁：只转给角色背包，
		// 装备窗/地图/右键/tooltip 依旧被焦点吞掉。
		// 本轮 h:52 改 FOCUSED=false → UIStateGame::send_cursor 不再走
		// `focusedelement->send_cursor` 独占分支(:892-902)，改走普通层级派发：
		// get_front(cursor) 命中谁就送谁，本窗仅收到落在自身矩形内的光标，
		// 窗外光标本函数根本不会被调用 —— 代理转发整段删除，零特例。
		// 搜索框打字改走 UI::focus_textfield 常规通道，不再依赖焦点窗 send_key 直达。
		// 点击搜索框走 Textfield::send_cursor 的 FOCUSED 切换（Textfield.cpp:420-438），
		// 其 set_state(FOCUSED) 内部已调 UI::focus_textfield(this)
		// （Textfield.cpp:156-159 → UI.cpp:662-685），普通字符键由 UI.cpp:308-344
		// 直接送 focusedtextfield；点击别处由越界分支复位 NORMAL(:160-164)。
		{
			const Cursor::State fs = search_field.send_cursor(cursorpos, clicked);
			if (fs != Cursor::State::IDLE)
				return fs;
		}

		// 问题3：Slider 命中/拖拽优先（与 UIItemInventory.cpp:1337/1349-1359 同款）。
		// Slider::send_cursor 吃相对本窗坐标（内部再减 start），故先减 position。
		// 命中时须 clear_tooltip 并直接返回，避免后续 slot_at 误把滑块当格子点击。
		if (slider.isenabled())
		{
			const Point<int16_t> cursor_relative = cursorpos - position;
			const Cursor::State sstate = slider.send_cursor(cursor_relative, clicked);
			if (sstate != Cursor::State::IDLE)
				return sstate;
		}

		// 2026-12-01 问题1「抓取」根因修复：
		// 旧实现 clicked 时立即 withdraw 发包并 return IDLE —— 单击即取出，根本没有
		// "抓起图标"这一步，所以拖不动、更谈不上拖到角色背包/地图。原生范式
		// UIItemInventory.cpp:1405-1412 是：pressed → icon->start_drag_at() +
		// UI::get().drag_icon(icon) + return GRABBING；双击取出交给 doubleclick(:876)。
		// 本窗照此分工：单击抓起（可拖到角色背包 WITHDRAW / 本窗另一格 MOVE / 地图丢弃），
		// 双击取出走新增的 doubleclick() override。
		// 图标生命周期：drag_icon 持裸指针 icons[s].get()，拖拽期间不 rebuild_icons()，
		// unique_ptr 保持存活（与原生 UIItemInventory 复用 Icon 实例 :626-632 同款）。
		// 2026-12-01 tooltip 补齐（原生 UIItemInventory::send_cursor:1418-1423
		// 同款：非 clicked 且有 icon → show_item，否则 clear）。UIStateGame
		// 每帧派发入口已先清 tooltip(:852-853/:926-927)，这里同帧重挂，无闪烁。
		if (!clicked)
		{
			// 2026-12-03 问题1：右上角四按钮 hover → 文字 tooltip（AUTO/SORT/MERGE/EXPAND）。
			// 范式照搬 UIContentsShortcut.cpp:237-252（每帧重挂 show_text 防闪一帧）：
			// UIStateGame 派发前统一 clear，这里命中按钮就重挂；EXPAND 达上限额外提示。
			const int ai = action_at(cursorpos);
			if (ai >= 0)
			{
				static const char* TIP_KEYS[4] = {
					"storagebag.tip.auto", "storagebag.tip.sort",
					"storagebag.tip.merge", "storagebag.tip.expand"
				};
				std::string tip = Locale::text(TIP_KEYS[ai]);
				if (ai == 3 && slot_limit >= EXPAND_HARD_CAP)
					tip += " " + Locale::text("storagebag.expand.capped");
				UI::get().show_text(Tooltip::Parent::TEXT, tip);
			}
			else
			{
				const size_t s = slot_at(cursorpos);
				if (s < VISIBLE && icons[s])
					show_slot_tooltip(s);
				else
					clear_tooltip();
			}
		}

		if (clicked)
		{
			const size_t s = slot_at(cursorpos);
			if (s < VISIBLE && icons[s])
			{
				clear_tooltip();   // 抓起图标时收起 tooltip（同原生 :1414）
				// 2026-12-01 问题3 配套：用带 cell 的显式重载，偏移严格由「光标-本格
				// 左上角绝对坐标」推导，不依赖 draw() 是否已把 cell 写进 Icon（第一帧
				// 点击发生在 draw 之前也能正确跟手，与原生 UIItemInventory.cpp:1410
				// 依赖 draw 写 cell 的口径等价但更稳）。cp 与 draw() 同式。
				const int16_t col = static_cast<int16_t>(s % COLS);
				const int16_t row = static_cast<int16_t>(s / COLS);
				const Point<int16_t> cellxy(GRID_X + col * PITCH_X, GRID_Y + row * PITCH_Y);
				icons[s]->start_drag_at(position, cellxy, cursorpos);
				UI::get().drag_icon(icons[s].get());
				drag_source_active = true;   // 记录：全局 draggedicon 指向本窗 icons[s] 裸指针
				drag_source_icon = icons[s].get();
				LOG(LOG_INFO, "[UIBagWindow] drag-out grab slot=" << s
				    << " cell=(" << cellxy.x() << "," << cellxy.y() << ")"
				    << " (page=" << page << " kind=" << static_cast<int>(kind) << ")");
				return Cursor::State::GRABBING;
			}
		}
		return UIDragElement<PosBAGWINDOW>::send_cursor(clicked, cursorpos);
	}

	// 2026-12-01 问题1「双击穿戴/使用/取出」：与原生 UIItemInventory::doubleclick(:876)
	// 分工一致——send_cursor 单击抓起，doubleclick 双击执行道具用途。本窗"用途"= 取出
	// 到角色背包（WITHDRAW action1，服务端把扩展背包道具退回角色背包，之后可正常穿戴/使用）。
	// 由 UIStateGame::doubleclick:325-330 命中 front 后转发。
	// 2026-12-02: double-click an EQUIP-category item => direct two-step wear.
	// Server has no direct bag->equip action, so: WITHDRAW (bag -> player inventory)
	// then update() polls for the item to land and sends EquipItemPacket.
	// Non-equip items keep the original WITHDRAW-to-inventory behaviour.
	void UIBagWindow::doubleclick(Point<int16_t> cursorpos)
	{
		if (!is_in_range(cursorpos))
			return;
		const size_t s = slot_at(cursorpos);
		if (s >= VISIBLE || !icons[s])
			return;
		// 2026-12-05 稀疏网格（C5）：可见格 → 真实 slot → 按 slot 找 item，空槽无动作。
		const int16_t real = static_cast<int16_t>(page * VISIBLE + s);
		const BagSlotItem* found = find_by_slot(items[kind], real);
		if (!found || !name_matches(found->itemId, search_field.get_text()))
			return;
		const BagSlotItem& it = *found;
		// kind==0 is the EQUIP category (see rebuild_icons: display_count=-1).
		// Resolve the real EquipSlot via UIItemInventory; if equippable, stage it.
		EquipSlot::Id eqslot = EquipSlot::Id::NONE;
		bool is_cash = false;
		if (kind == 0)
		{
			if (auto inv = UI::get().get_element<UIItemInventory>())
				eqslot = inv->equip_slot_for_item(it.itemId);
			is_cash = EquipData::get(it.itemId).is_cash();
		}
		BagWindowPacket::withdraw(static_cast<int8_t>(kind), it.slot).dispatch();
		if (eqslot != EquipSlot::Id::NONE)
		{
			pending_equip_itemid = it.itemId;
			pending_equip_slot = eqslot;
			pending_equip_cash = is_cash;
			pending_equip_ticks = 0;
			LOG(LOG_INFO, "[UIBagWindow] doubleclick 2-step equip staged item=" << it.itemId
			    << " slot=" << it.slot << " eqslot=" << static_cast<int>(eqslot)
			    << " cash=" << (is_cash ? 1 : 0));
		}
		else
			LOG(LOG_INFO, "[UIBagWindow] doubleclick WITHDRAW kind=" << static_cast<int>(kind)
			    << " slot=" << it.slot << " itemId=" << it.itemId);
	}

	void UIBagWindow::rightclick(Point<int16_t> cursorpos)
	{
		if (!is_in_range(cursorpos))
			return;
		const size_t s = slot_at(cursorpos);
		if (s >= VISIBLE || !icons[s])
			return;
		// 2026-12-05 稀疏网格（C5）：可见格 → 真实 slot → 按 slot 找 item，空槽无动作。
		const int16_t real = static_cast<int16_t>(page * VISIBLE + s);
		const BagSlotItem* it = find_by_slot(items[kind], real);
		if (!it || !name_matches(it->itemId, search_field.get_text()))
			return;
		BagWindowPacket::withdraw(static_cast<int8_t>(kind), it->slot).dispatch();
		LOG(LOG_INFO, "[UIBagWindow] rightclick WITHDRAW kind=" << static_cast<int>(kind)
		    << " slot=" << it->slot << " itemId=" << it->itemId);
		clear_tooltip();
	}

	void UIBagWindow::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape)
		{
			// P0：ESC 关窗与 BT_CLOSE 同路径，只挂旗，禁止在此同步 UI::remove 自身。
			// 直接 remove 会与 UIElement::send_cursor 的 buttons 迭代形成同一条 UAF 链
			// （按键入口虽不经 send_cursor 栈，但统一延迟关闭口径，避免任何重入析构点）。
			LOG(LOG_INFO, "[UIBagWindow] ESC pressed; deferring close to update()");
			pending_close = true;
			return;
		}
		search_field.send_key(KeyType::Id::ACTION, keycode, pressed);
	}

	// 问题3：鼠标滚轮驱动 Slider（UIItemInventory::send_scroll 同款入口）。
	// 仅在本窗范围内响应；Slider::send_scroll 内部已按 row/rowmax 夹取边界。
	void UIBagWindow::send_scroll(double yoffset)
	{
		if (!is_in_range(UI::get().get_cursor_position()))
			return;
		slider.send_scroll(yoffset);
	}

	// 问题3：光标离开窗口时释放 Slider 拖拽态，防止滑块"黏住"继续跟随。
	void UIBagWindow::remove_cursor()
	{
		UIDragElement<PosBAGWINDOW>::remove_cursor();
		slider.remove_cursor();
		clear_tooltip();   // 光标离开本窗时收起 tooltip（防常驻跟随）
	}

	Button::State UIBagWindow::button_pressed(uint16_t buttonid)
	{
		// 2026-12-01 四操作按钮（README:44-50 用户拍板语义）：
		// BT_AUTO → action 5 auto_collect(kind)（服务端一次性收集）。本端做可切换
		// 开关 UI：OFF→ON 时发包并把按钮按 PRESSED（已开态，阻止重复点击），
		// 收到本 kind 快照后 apply_snapshot 把 auto_on 回弹 false → NORMAL（可再按）。
		// 服务端无 auto 状态字段（s9 StorageBag 无该标志），wire 仍只发 action+kind，
		// 零协议扩展；客户端"开→执行→自动复位"与服务端语义一致。
		// BT_SORT → action 6 sort(kind)；BT_MERGE → action 3 merge(kind)；
		// BT_EXPAND → UIYesNo 确认「1000 点券扩 5 格」，YES 才发 action 7 expand(kind)。
		if (buttonid == BT_AUTO)
		{
			if (at_capacity)
				return Button::State::DISABLED;  // 袋满：AUTO 无意义，防御双保险
			BagWindowPacket::auto_collect(static_cast<int8_t>(kind)).dispatch();
			auto_on = true;
			sync_action_buttons();
			LOG(LOG_INFO, "[UIBagWindow] BT_AUTO pressed; action=5 kind=" << static_cast<int>(kind)
			    << "; auto_on=true (re-arm on next snapshot)");
			return Button::State::PRESSED;
		}
		if (buttonid == BT_SORT)
		{
			BagWindowPacket::sort(static_cast<int8_t>(kind)).dispatch();
			LOG(LOG_INFO, "[UIBagWindow] BT_SORT pressed; action=6 kind=" << static_cast<int>(kind));
			return Button::State::PRESSED;
		}
		if (buttonid == BT_MERGE)
		{
			BagWindowPacket::merge(static_cast<int8_t>(kind)).dispatch();
			LOG(LOG_INFO, "[UIBagWindow] BT_MERGE pressed; action=3 kind=" << static_cast<int>(kind));
			return Button::State::PRESSED;
		}
		if (buttonid == BT_EXPAND)
		{
			// 2026-12-03 问题4：真正达硬顶才拒绝（旧版误用 at_capacity=装满，见 sync_action_buttons 注）。
			// 达顶提示与角色背包扩容上限同款（UIYesNo 单键确认），不发包。
			if (slot_limit >= EXPAND_HARD_CAP)
			{
				const std::string capped = Locale::text("storagebag.expand.capped");
				UI::get().emplace<UIYesNo>(capped, [](bool) {});
				LOG(LOG_INFO, "[UIBagWindow] BT_EXPAND at hard cap; no packet limit=" << slot_limit);
				return Button::State::DISABLED;
			}
			// 复用本端现有确认框 UIYesNo（UICashShop.cpp:1025 / UIShop.cpp:892 同款用法），不自造弹窗。
			// 2026-12-03 问题4：文案明确"扩容哪个分类 + 当前上限"，走 locale（中英齐全），
			// 缺失键回退原文。TAB_KEYS[kind] 与 Locale::text 拼出当前激活 tab 名（装备/消耗/…）。
			const std::string tabname = Locale::text(TAB_KEYS[kind]);
			const std::string confirm = tabname + " " + Locale::text("storagebag.expand.confirm")
				+ " " + std::to_string(slot_limit) + " -> " + std::to_string(slot_limit + 5);
			// 关键（同源 P0：cpp:97-110 关闭闪退 UAF 链）：UIYesNo 回调是延迟触发的，
			// 用户可能先关掉本窗再点 YES；捕获 this 会读到已析构对象。按值捕获 kind，
			// 回调只依赖它发包，不碰任何成员（UIYesNo 自身回调见 UINotice.cpp:218-232）。
			const int8_t confirm_kind = static_cast<int8_t>(kind);
			UI::get().emplace<UIYesNo>(confirm, [confirm_kind](bool yes) {
				if (!yes)
				{
					LOG(LOG_INFO, "[UIBagWindow] EXPAND cancelled; no packet");
					return;
				}
				BagWindowPacket::expand(confirm_kind).dispatch();
				LOG(LOG_INFO, "[UIBagWindow] EXPAND confirmed; action=7 kind=" << static_cast<int>(confirm_kind)
				    << " (1000 NX -> +5 slots; server persists)");
			});
			LOG(LOG_INFO, "[UIBagWindow] BT_EXPAND pressed; UIYesNo shown tab=" << tabname
			    << " limit=" << slot_limit);
			return Button::State::PRESSED;
		}

		// P0：关闭只置 pending_close，由 update() 在脱离 send_cursor 的 buttons 迭代栈后执行。
		// 禁止在此直接 UI::get().remove(TYPE)：会从 UIElement.cpp:413/436 的迭代中
		// 经 UI.cpp:740 → UIStateGame.cpp:1277 element.reset() 析构自身，触发 UAF + fastfail。
		if (buttonid == BT_CLOSE)
		{
			LOG(LOG_INFO, "[UIBagWindow] BtClose pressed; deferring close to update()");
			pending_close = true;
			return Button::State::PRESSED;
		}

		// 问题4：BT_TAB0..BT_TAB4 —— 切换分类并重新拉数据。
		// kind 无写入点（h:91 声明后从未赋值），点 tab 一直停留在装备页；
		// 这里补上 kind=id-BT_TAB0（枚举连续，见 h:71-72），
		// page 归零后 rebuild_icons() 重建图标、request_open() 按新 kind 发包拉快照。
		// 注意：这些分支绝不置 pending_close，不得触发关闭。
		if (buttonid >= BT_TAB0 && buttonid <= BT_TAB4)
		{
			const int8_t newkind = static_cast<int8_t>(buttonid - BT_TAB0);
			if (newkind != kind)
			{
				// 2026-12-01 问题4：tab 选中态与角色背包同款（UIItemInventory.cpp:861-864），
				// 旧 tab 切换只改 kind 不刷按钮 state，TwoSpriteButton 会一直是灰态。
				if (auto* b = buttons.find(BT_TAB0 + kind) != buttons.end() ? buttons[BT_TAB0 + kind].get() : nullptr)
					b->set_state(Button::State::NORMAL);
				if (auto* b = buttons.find(BT_TAB0 + newkind) != buttons.end() ? buttons[BT_TAB0 + newkind].get() : nullptr)
					b->set_state(Button::State::PRESSED);
				kind = newkind;
				page = 0;
				// 2026-12-01：切 tab 时回灌该 kind 的快照镜像（上限/是否达上限），
				// 保证 N/M 显示与 EXPAND 置灰立即按当前分类刷新。
				slot_limit = slot_limits[kind];
				at_capacity = at_capacity_flags[kind];
				sync_action_buttons();
				rebuild_icons();
				request_open();
				LOG(LOG_INFO, "[UIBagWindow] tab switched to kind=" << static_cast<int>(kind)
				    << "; page reset 0; slotLimit=" << slot_limit
				    << "; atCapacity=" << (at_capacity ? 1 : 0)
				    << "; open packet dispatched");
			}
			return Button::State::PRESSED;
		}

		// 问题3（2026-12-01）：BT_PAGE_UP/DOWN 翻页按钮已由真 Slider 替代，
		// 这两个按钮不再创建（构造 cpp:132-133 已删），此分支保留仅为枚举兼容防御，
		// 正常流程永不触发。Slider 的翻页走构造 lambda → page += ±1 → rebuild_icons。
		if (buttonid == BT_PAGE_UP || buttonid == BT_PAGE_DOWN)
		{
			// 2026-12-05 稀疏网格：页数按 slot_limit，与 rebuild_icons/sync_slider 同口径。
			const int16_t pages = std::max<int16_t>(1, static_cast<int16_t>(
				(slot_limit + VISIBLE - 1) / VISIBLE));
			if (pages > 0)
			{
				const int16_t oldpage = page;
				page += (buttonid == BT_PAGE_DOWN) ? 1 : -1;
				page = std::max<int16_t>(0, std::min<int16_t>(page, pages - 1));
				if (page != oldpage)
				{
					rebuild_icons();
					LOG(LOG_INFO, "[UIBagWindow] page changed " << oldpage << "->" << page
					    << " (pages=" << pages << ")");
				}
			}
			return Button::State::PRESSED;
		}

		return Button::State::DISABLED;
	}

	UIElement::Type UIBagWindow::get_type() const
	{
		return TYPE;
	}
}
