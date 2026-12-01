////////////////////////////////////////////////////////////////////////////////
//  UIBagWindow 实现 — 见 .h
////////////////////////////////////////////////////////////////////////////////
#include "UIBagWindow.h"
#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h" // Bag.img BtClose 四态按钮
#include "UIItemInventory.h"          // 问题1（2026-12-01 真机截图修正）：构造时贴「现有道具」= UIItemInventory 右侧；
                                      // 旧版误贴 UIEquipInventory（角色装备窗），与截图左侧实际窗口不符
#include "UINotice.h"                 // 2026-12-01 EXPAND 二次确认：UIYesNo（复用本端确认框，不自造）
#include "../UI.h"                    // 问题1/P0：UI::get().get_element<>() / remove(TYPE) / emplace<UIYesNo>

#include "../../Graphics/Geometry.h"   // ColorBox 兜底背景
#include "../../Data/ItemData.h"
#include "../../Net/Packets/BagPackets.h"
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

		const char* TAB_KEYS[UIBagWindow::KINDS] = {
			"storagebag.tab.equip", "storagebag.tab.use", "storagebag.tab.setup",
			"storagebag.tab.etc", "storagebag.tab.cash"
		};

		// 2026-12-01 文字兜底按钮几何（右上角标题条，close 左边）：
		// 窗口 207 宽；BtClose 占 (191,3)-(203,15)。四个动作按 24×13 等距排在
		// x=91..186、y=4..17：AUTO(91) SORT(115) MERGE(139) EXPAND(163)，相邻间隔 24。
		// 全部落在 dragarea(207×20) 内——UIDragElement.cpp:56-62 点击先记 cursoroffset
		// 再派发按钮；无位移时 remove_cursor 不保存新坐标，原拖拽/关闭行为零变化。
		constexpr int16_t ACTION_Y = 4;
		constexpr int16_t ACTION_W = 22;
		constexpr int16_t ACTION_H = 13;
		constexpr int16_t ACTION_X[4] = { 91, 115, 139, 163 };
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
			nl::node Item = nl::nx::UI["Item"];
			nl::node bg = Item["backgrnd"];
			if (!bg) bg = nl::nx::UI["UIWindow.img"]["Item"]["backgrnd"];
			if (bg) backgrnd = Texture(bg);
			LOG(LOG_WARN, "[UIBagWindow] Bag.img/Bag missing; fallback to Item/backgrnd");
		}

		// Tab plate：仍复用主背包 New/Tab0(灰)/Tab1(粉) 0..4 作为 34x18 底板 + i18n 文字叠加。
		// 不用 Bag.img 的 tabOre/tabScroll/tabChair/tabCash(+Off)：实测 17x5/33x5/25x5/23x5
		// 仅 5px 高的小图标（非底板），且只有 4 个、语义矿石/卷轴/椅子/现金 ≠ 本窗 5 分类。
		// 用户拍板「tab 保留中文文字」，故维持 Item plate + Locale::text，不用烘焙文字图。
		nl::node New = nl::nx::UI["Item"]["New"];
		for (int i = 0; i < KINDS; ++i)
		{
			const std::string k = std::to_string(i);
			if (New["Tab0"][k]) tab_plate_normal[i] = Texture(New["Tab0"][k]);
			if (New["Tab1"][k]) tab_plate_pressed[i] = Texture(New["Tab1"][k]);
		}

		// 5 tab 按钮（plate 全格可点）。
		// 2026-12-01 问题2：y=24→22，与 draw() 中 plate 上移后的可见位置一致
		// （红线上方背景矩形 y=22..40 中心 31，plate 高 18 → y=22）。
		for (int i = 0; i < KINDS; ++i)
		{
			buttons[static_cast<uint16_t>(BT_TAB0 + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(5 + i * 34, 22), Point<int16_t>(34, 18));
		}
		// 2026-12-01 四操作按钮（AUTO/SORT/MERGE/EXPAND）：文字兜底 AreaButton。
		// 素材决策：lead 用 orange-wz get_detail 复核 Bag.img/Bag 只有 BtClose/BtOreBag/
		// backgrnd/tab*，无 BtAuto/BtExpand/BtSort（早前 FIND 是判断变量写错的假阳性），
		// 故不能用 MapleButton 四态真贴图，改 AreaButton + draw() 里的可见文字标签。
		for (int i = 0; i < 4; ++i)
		{
			buttons[static_cast<uint16_t>(BT_AUTO + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(ACTION_X[i], ACTION_Y), Point<int16_t>(ACTION_W, ACTION_H));
		}
		LOG(LOG_INFO, "[UIBagWindow] action buttons created (AUTO/SORT/MERGE/EXPAND) text-fallback @top-right");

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
		//   · vertical=Range(GRID_Y=50, GRID_Y+ROWS*PITCH_Y=220) 正好覆盖 5 行白格（末行 186+31=217）；
		//   · x=188 落在 5 列白格右缘（8+4*36+31=183）与窗口右缘（207）之间，不与格子重叠；
		//   · unitrows=1、rowmax=1 初始不可滚；sync_slider() 按当前分类条目数动态 setrows
		//     （每档对应一页 25 格，rowmax=pages-1），与 UIItemInventory.cpp:446-455 同款用法。
		//   · 回调只改 page + rebuild_icons，不碰 pending_close，不存在 UIYesNo 那种
		//     延迟异步回调捕获已析构 this 的 UAF 风险（同窗 P0 关闭链见 .h:128-143）。
		slider = Slider(4, Range<int16_t>(GRID_Y, GRID_Y + ROWS * PITCH_Y), 188, 1, 1,
			[&](bool upwards)
			{
				const int16_t oldpage = page;
				page += upwards ? -1 : 1;
				page = std::max<int16_t>(0, page);
				rebuild_icons();
				LOG(LOG_INFO, "[UIBagWindow] slider moved " << oldpage << "->" << page
				    << " (upwards=" << (upwards ? 1 : 0) << ")");
			});

		// 2026-12-01：构造时四操作按钮全可用（auto_used=false / at_capacity=false）。
		// 重开 UI 会重建本对象 → auto_used 自然复位为 false，AUTO 灰态自动恢复。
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
		bool anchored = false;
		if (auto inv = UI::get().get_element<UIItemInventory>())
		{
			anchor_right_of_box(inv->get_position(), inv->get_dimension());
			anchored = true;
			LOG(LOG_INFO, "[UIBagWindow] anchored right of UIItemInventory pos=("
			    << position.x() << "," << position.y() << ")");
		}
		if (!anchored)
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
		at_capacity_flags[snap.kind] = snap.atCapacity;  // 2026-12-01：按 kind 落地，切 tab 不串味
		has_data[snap.kind] = true;
		if (snap.kind == kind)
		{
			slot_limit = snap.slotLimit;
			at_capacity = snap.atCapacity;
			rebuild_icons();
			sync_action_buttons();   // 上限状态变化 → EXPAND 可能需置灰/恢复
		}
		LOG(LOG_INFO, "[UIBagWindow] snapshot kind=" << static_cast<int>(snap.kind)
		    << " slotLimit=" << snap.slotLimit << " atCapacity=" << (snap.atCapacity ? 1 : 0)
		    << " items=" << snap.items.size());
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
			// 2026-12-01 互拖（拖出方向）：旧实现传 nullptr type → NullType，
			// get_inventory_slot()=0/get_item_id()=0，拖到角色背包无法识别来源。
			// 改带 BagItemIcon（bagKind/bagSlot/itemId/quantity），UIItemInventory::send_icon
			// 据此识别并发 WITHDRAW；槽位用 it->slot（真实背包槽，不是可见格下标 i）。
			icons[i] = std::make_unique<Icon>(
				std::make_unique<BagItemIcon>(static_cast<int8_t>(kind), it->slot,
				                              it->itemId, it->quantity),
				tex, it->quantity);
			icons[i]->set_cash(it->cash);
		}
		sync_slider();  // 问题3：条目数/搜索过滤变化后同步 Slider 可滚范围
	}

	// 问题3（2026-12-01）：按当前页总量动态设 Slider 行程。
	// 每档=一页 VISIBLE=25 格：unitrows=1、rowmax=pages-1（Slider::setrows 内部 rowmax=rm-ur）。
	// 与 rebuild_icons 的过滤口径一致（都过 name_matches），避免搜索后滑块范围与内容不匹配。
	void UIBagWindow::sync_slider()
	{
		size_t total = 0;
		for (const auto& it : items[kind])
			if (name_matches(it.itemId, search_field.get_text()))
				++total;
		const int16_t pages = std::max<int16_t>(1, static_cast<int16_t>(
			(total + VISIBLE - 1) / VISIBLE));  // 空窗也保留 1 页
		// Slider::setrows(nr, ur, rm) 内部 rowmax=rm-ur、row=nr（Slider.cpp:114-118）。
		// 传 nr=page 保证切页后滑块位置与当前页一致；ur=1、rm=pages → 内部 rowmax=pages-1。
		slider.setrows(page, 1, pages);
		LOG(LOG_INFO, "[UIBagWindow] slider synced: total=" << total
		    << " pages=" << pages << " row=" << page << " rowmax=" << (pages - 1));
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
				plate.draw(position + Point<int16_t>(5 + i * 34, 22));  // 问题2：红线上方矩形垂直居中（见下方 label 注释）
			Text label(Text::Font::A11M, Text::Alignment::CENTER,
			           i == kind ? Color::Name::WHITE : Color::Name::BLACK,
			           Locale::text(TAB_KEYS[i]));
			// 问题2（2026-12-01 真机截图修正）：分类标签应在「红线上方的背景矩形」垂直居中，
			// 而不是压在 grid 上。证据：Bag.img/Bag/backgrnd（207x248）像素扫描
			// （Pillow 逐行查红像素）——红线 RGB≈(204,0,0) 位于 y=41..43；
			// 其上方浅色背景矩形 y=22..40（y=40 为灰边框 187,187,187），垂直中心 = (22+40)/2 = 31。
			// plate 高 18 → 居中 y = 31 - 9 = 22（原 y=24 偏下 2px）；
			// A11M 字高约 12 → 居中 y = 31 - 6 = 25（原 y=26 偏下 1px）。
			// 同步把 tab 按钮命中区上移（构造 cpp:107 的 Point(5+i*34, 24) → 22），
			// 保证点击区与可见底板一致。
			label.draw(position + Point<int16_t>(5 + i * 34 + 17, 25));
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
		// 2026-12-01：M 改读快照镜像 slot_limit（= slot_limits[kind]，服务端已改为
		// 独立每类 5 格、每次扩 +5；不再是主背包 slotmax），与 README:48 口径一致。
		Text cnt(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
			Locale::text("storagebag.count") + " "
			+ std::to_string(items[kind].size()) + "/" + std::to_string(slot_limit));
		cnt.draw(position + Point<int16_t>(72, 220));
		const int16_t pages = std::max<int16_t>(1, static_cast<int16_t>(
			(items[kind].size() + VISIBLE - 1) / VISIBLE));
		Text pg(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::WHITE,
			std::to_string(page + 1) + "/" + std::to_string(pages));
		pg.draw(position + Point<int16_t>(WIN_W - 30, 220));

		search_field.draw(position);

		// 问题3：真 Slider（Basic.img/VScr4）绘制在白格区右缘 x=188、y=50..220。
		// UIElement::draw_buttons 只画 buttons map 里的按钮，Slider 不在其中，须显式 draw。
		slider.draw(position);

		// 2026-12-01 四操作按钮文字标签（AreaButton 自身无贴图，必须自绘）：
		// AUTO 用过一次后置灰、EXPAND 达上限后置灰；SORT/MERGE 始终可用。
		// 标签按 lead 2026-12-01 文字兜底口径：AUTO/整理/合并/扩充。
		// 硬编码而非 locale key：用户/lead 未定义英文版文案，且 live locale 同步由
		// 部署流程负责——引用未登记 key 会在未同步环境下显示 key 字符串（回归面）。
		draw_text_button(position + Point<int16_t>(ACTION_X[0], ACTION_Y),
		                 Point<int16_t>(ACTION_W, ACTION_H), "AUTO", auto_used);
		draw_text_button(position + Point<int16_t>(ACTION_X[1], ACTION_Y),
		                 Point<int16_t>(ACTION_W, ACTION_H), "整理", false);
		draw_text_button(position + Point<int16_t>(ACTION_X[2], ACTION_Y),
		                 Point<int16_t>(ACTION_W, ACTION_H), "合并", false);
		draw_text_button(position + Point<int16_t>(ACTION_X[3], ACTION_Y),
		                 Point<int16_t>(ACTION_W, ACTION_H), "扩充", at_capacity);

		// 关闭按钮等按钮贴图统一由 UIElement 绘制（原实现创建按钮却从未 draw，
		// BT_CLOSE 等形同虚设；2026-12-01 接通：Bag.img/BtClose 四态现在可见可点）。
		UIElement::draw_buttons(inter);
	}

	// 2026-12-01：把 auto_used/at_capacity 反映到按钮 state。
	// DISABLED 时 UIElement.cpp:418 的 is_active() 返回 false（Button.cpp:57），
	// 点击不被派发，视觉上由 draw_text_button 用灰字 + 半透明底框表达。
	void UIBagWindow::sync_action_buttons()
	{
		auto set = [&](uint16_t id, bool disabled) {
			if (auto btn = buttons.find(id); btn != buttons.end() && btn->second)
				btn->second->set_state(disabled ? Button::State::DISABLED : Button::State::NORMAL);
		};
		set(BT_AUTO, auto_used);
		set(BT_SORT, false);
		set(BT_MERGE, false);
		set(BT_EXPAND, at_capacity);
	}

	// 2026-12-01：文字兜底按钮自绘。enabled 用白字 + 半透明深色底框；
	// disabled 用 LIGHTGREY 灰字 + 更低透明度底框（视觉明显变灰，且 set_state(DISABLED)
	// 已在 sync_action_buttons 里挡掉点击）。draw 为 const，局部 Text 不修改成员。
	void UIBagWindow::draw_text_button(Point<int16_t> at, Point<int16_t> dim,
	                                    const std::string& label, bool disabled) const
	{
		ColorBox(dim.x(), dim.y(), Color::Name::BLACK, disabled ? 0.18f : 0.38f).draw(at);
		Text txt(Text::Font::A11M, Text::Alignment::CENTER,
		         disabled ? Color::Name::LIGHTGREY : Color::Name::WHITE, label);
		// 垂直居中走 Text::y_for_ink_top（Text.h:152-170 唯一真源）：
		// 先算墨迹顶应在按钮内的位置，再换算成 draw 的 y，避免手抄 linespace 偏低 2-3px。
		const int16_t ink_top = static_cast<int16_t>(at.y() + (dim.y() - txt.height()) / 2);
		txt.draw(DrawArgument(Point<int16_t>(
			static_cast<int16_t>(at.x() + dim.x() / 2), txt.y_for_ink_top(ink_top)), 0.55f));
	}

	void UIBagWindow::update()
	{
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
		if (!is_in_range(cursorpos))
			return false;
		const size_t s = slot_at(cursorpos);
		if (s >= VISIBLE)
			return false;
		const int16_t invSlot = icon.get_inventory_slot();
		const int32_t itemId = icon.get_item_id();
		// NONE = 扩展背包自身图标（拖出方向），不当作"拖入"处理。
		if (invSlot <= 0 || itemId <= 0 || icon.get_inventory_tab() == InventoryType::Id::NONE)
			return false;

		const int16_t qty = icon.get_count();
		// 数量：可堆叠且 >1 时弹本端现成 UIEnterNumber（与 UIItemInventory.cpp:2267 同款），
		// 指定数量只控制"本次拖入多少"；服务端 DEPOSIT 目前按整栈取出（see handler case2），
		// 数量输入先作为交互入口保留，完整拆栈由服务端后续支持（见交付说明"未做到项"）。
		// P0 UAF 防御（同 .h:141-155 关闭闪退链）：UIEnterNumber 回调是延迟的，
		// 用户可能先关窗再点确认——禁止捕获 this，按值捕获 kind。
		const int8_t deposit_kind = static_cast<int8_t>(kind);
		auto do_deposit = [deposit_kind, invSlot](int32_t amount) {
			BagWindowPacket::deposit(deposit_kind, invSlot, static_cast<int16_t>(amount)).dispatch();
			LOG(LOG_INFO, "[UIBagWindow] drag-in DEPOSIT kind=" << static_cast<int>(deposit_kind)
			    << " invSlot=" << invSlot << " amount=" << amount);
		};
		if (qty > 1)
			UI::get().emplace<UIEnterNumber>(Locale::text("inventory.drop_quantity"), do_deposit, qty, qty);
		else
			do_deposit(qty);
		return true;
	}

	Cursor::State UIBagWindow::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// ============================================================================
		// 2026-12-01 回归修复：角色背包功能全废 —— 焦点独占根因
		// 根因链（逐行核实）：
		//   UIBagWindow.h:52  FOCUSED=true
		//   → UIStateGame.cpp:892-903  focusedelement->is_active() 时
		//     `return focusedelement->send_cursor(...)` 直接吞掉全部光标；
		//   → 光标永远送不到 UIItemInventory，角色背包点击/tab/拖拽/tooltip 全废，
		//     两背包互拖也随之中断。
		// 为何不直接改 FOCUSED=false（会更严重回归）：
		//   UI.cpp:468-569 只有 escape/tab/enter/arrows/close_x 才把窗口塞进 types 派发，
		//   普通字符键不会路由到非焦点窗；UIBagWindow.cpp:462 搜索框靠 send_key 收字。
		//   FOCUSED=false 后搜索框立即打不了字 —— 用焦点换交互是拆东墙补西墙。
		// 修复（最小侵入、不动通用焦点链、其它 FOCUSED 窗零影响）：
		//   保留 FOCUSED=true；光标不在本窗矩形内时，本窗代理把光标转发给
		//   UIItemInventory::send_cursor（它 public，UIItemInventory.h:45），
		//   让角色背包照常收 pressed/drag/tooltip。ESC 仍走本窗 send_key 的
		//   pending_close 路径（FOCUSED=true 时 UIStateGame.cpp:423 键盘直达焦点窗），
		//   关闭语义零变化。
		// ============================================================================
		if (!is_in_range(cursorpos))
		{
			if (auto inv = UI::get().get_element<UIItemInventory>())
			{
				if (inv->is_active())
					return inv->send_cursor(clicked, cursorpos);
			}
			// 角色背包未开：把光标交回普通层级派发，由 UIStateGame 之外的
			// 下一帧处理；这里返回 IDLE，不再让焦点空吞（避免"点了没反应"）。
			return Cursor::State::IDLE;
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
	}

	Button::State UIBagWindow::button_pressed(uint16_t buttonid)
	{
		// 2026-12-01 四操作按钮（README:44-50 用户拍板语义）：
		// BT_AUTO → action 5 auto_collect(kind)，执行后置 auto_used=true 并置灰（重开 UI 恢复）；
		// BT_SORT → action 6 sort(kind)；BT_MERGE → action 3 merge(kind)（原死按钮接通）；
		// BT_EXPAND → UIYesNo 确认「1000 点券扩 5 格」，YES 才发 action 7 expand(kind)。
		if (buttonid == BT_AUTO)
		{
			if (auto_used || at_capacity)
				return Button::State::DISABLED;  // 防御：置灰态理论上派发不到，双保险
			BagWindowPacket::auto_collect(static_cast<int8_t>(kind)).dispatch();
			auto_used = true;
			sync_action_buttons();
			LOG(LOG_INFO, "[UIBagWindow] BT_AUTO pressed; action=5 kind=" << static_cast<int>(kind)
			    << "; auto_used=true (disabled until reopen)");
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
			if (at_capacity)
				return Button::State::DISABLED;  // 达上限不发确认窗、不发包
			// 复用本端现有确认框 UIYesNo（UICashShop.cpp:1025 / UIShop.cpp:892 同款用法），
			// 不自造弹窗。文案走 locale，缺键自动回退原文（README:49 固定文案）。
			// 文案固定中文（README:49 用户拍板原文），不引入未登记的 locale key，
			// 避免未同步 live locale 时显示 key 字符串（同 draw 按钮标签取舍）。
			const std::string confirm = "是否扩展背包？1000点券5格槽位";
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
			LOG(LOG_INFO, "[UIBagWindow] BT_EXPAND pressed; UIYesNo shown");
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
			std::vector<const BagSlotItem*> filtered;
			for (const auto& it : items[kind])
				if (name_matches(it.itemId, search_field.get_text()))
					filtered.push_back(&it);
			const int16_t pages = static_cast<int16_t>(
				(filtered.size() + VISIBLE - 1) / VISIBLE);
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
