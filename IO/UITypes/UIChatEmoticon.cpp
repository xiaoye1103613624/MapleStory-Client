//////////////////////////////////////////////////////////////////////////////////
// UIChatEmoticon — 动态聊天表情选择窗 + 头顶动画管理器
// 资源：Effect/ChatEmoticon.img/Dynamic{0..3}/{id}/effect/{frame}（live 已入）
// 发包：ChatEmoticonPacket(id) → s9 0x3715；收包 0x3716 → show_overhead()
//////////////////////////////////////////////////////////////////////////////////
#include "UIChatEmoticon.h"

#include "../UI.h"
#include "../Components/AreaButton.h"
#include "../../Net/Packets/ChatEmoticonPackets.h"
#include "../../Gameplay/Stage.h"
#include "../../Graphics/Animation.h"
#include "../../MapleStory.h"

#include <algorithm>   // B 方案 P1：翻页边界钳制 std::max/std::min

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// 与服务端 ChatEmoticonHandler.isSupported 完全一致的 21 段白名单。
		struct IdRange { int32_t first, last; };
		const IdRange RANGES[] = {
			{100001,100010},{101001,101010},{102001,102024},{103001,103007},
			{104001,104005},{105001,105004},{106001,106006},{107001,107006},{108000,108027},
			{200001,200005},{201001,201004},{202001,202004},{203001,203006},
			{204001,204006},{205001,205006},{206001,206006},{207001,207006},{208000,208003},
			{300001,300120},{301000,301002},
		};

		// 每个 Dynamic 分类覆盖的号段前缀（tab -> 首位数字组）。
		bool id_in_tab(int32_t id, int16_t tab)
		{
			const int32_t group = id / 1000;
			switch (tab)
			{
			case 0: return group >= 100 && group <= 108;
			case 1: return group >= 200 && group <= 208;
			case 2: return group == 300;
			case 3: return group == 301;
			default: return false;
			}
		}

		// 头顶动画条目：charId + 动画 + 剩余时长（毫秒）。
		struct OverheadEntry
		{
			int32_t char_id;
			int32_t emoticon_id;
			Animation anim;
			int32_t remaining;
			Point<int16_t> offset;
		};
		std::vector<OverheadEntry> overhead_entries;
	}

	UIChatEmoticon::UIChatEmoticon()
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, HEADER_H);
		// B3：原 SavedPosClamped 沿用上次关闭坐标，首次/换分辨率后可能落在屏幕角落
		// 且与聊天栏无关联；先改 Center 保证窗口一定可见（贴输入框属后续增强，
		// 需引 HudGroup/ChatBar 位置常量，超出本次最小改动面）。
		layout_policy = LayoutPolicy::Center;

		buttons[BtClose] = std::make_unique<AreaButton>(
			Point<int16_t>(WIN_W - 22, 4), Point<int16_t>(18, 18));
		// B 方案 P2：tab 命中区对齐原生聊天表情窗（DLL 源码 kTabLeft=4/kTabTop=24/
		// kTabWidth=34/kTabHeight=19，Tab canvas 实测 34x19）。
		for (int16_t i = 0; i < TAB_COUNT; ++i)
			buttons[static_cast<uint16_t>(BtTabBase + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(4 + i * 34, 24), Point<int16_t>(34, 19));

		// B 方案 P1：翻页命中区，落在窗口底部页码两侧，与页码文本同排。
		buttons[BtPagePrev] = std::make_unique<AreaButton>(
			Point<int16_t>(WIN_W / 2 - 44, WIN_H - 22), Point<int16_t>(20, 18));
		buttons[BtPageNext] = std::make_unique<AreaButton>(
			Point<int16_t>(WIN_W / 2 + 24, WIN_H - 22), Point<int16_t>(20, 18));

		// B3：页码文本常驻实例（原文件无此成员，见 .h），构造时给默认串。
		page_label = Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, "");

		// 原生滚动条四段贴图（Basic.img/VScr/enabled，实测 12x12 各段齐全）。
#ifdef USE_NX
		nl::node vscr = nl::nx::UI["Basic.img"]["VScr"]["enabled"];
		scroll_base = Texture(vscr["base"]);
		scroll_prev = Texture(vscr["prev0"]);
		scroll_next = Texture(vscr["next0"]);
		scroll_thumb = Texture(vscr["thumb0"]);
#endif

		build_ids();
		load_page_icons();
		center_if_position_unset(dimension);
	}

	void UIChatEmoticon::build_ids()
	{
		ids_by_tab.assign(TAB_COUNT, {});
		for (const auto& r : RANGES)
		{
			for (int32_t id = r.first; id <= r.last; ++id)
			{
				for (int16_t t = 0; t < TAB_COUNT; ++t)
				{
					if (id_in_tab(id, t))
					{
						ids_by_tab[static_cast<size_t>(t)].push_back(id);
						break;
					}
				}
			}
		}
	}

	void UIChatEmoticon::load_page_icons()
	{
		page_entries.clear();
		const auto& all = ids_by_tab[static_cast<size_t>(tab)];
		const int32_t first = page * PER_PAGE;

#ifdef USE_NX
		nl::node root = nl::nx::Effect["ChatEmoticon.img"];
		const std::string dir = "Dynamic" + std::to_string(tab);

		for (int32_t i = 0; i < PER_PAGE && first + i < static_cast<int32_t>(all.size()); ++i)
		{
			const int32_t id = all[static_cast<size_t>(first + i)];
			EmoticonEntry e;
			e.id = id;
			// Texture 需 canvas 节点（frame "0"），effect 是 imgdir 容器。
			nl::node frame0 = root[dir][std::to_string(id)]["effect"]["0"];
			if (frame0)
			{
				e.icon = Texture(frame0);
				e.usable = true;
			}
			page_entries.push_back(std::move(e));
		}
#else
		for (int32_t i = 0; i < PER_PAGE && first + i < static_cast<int32_t>(all.size()); ++i)
		{
			EmoticonEntry e;
			e.id = all[static_cast<size_t>(first + i)];
			page_entries.push_back(std::move(e));
		}
#endif
	}

	int32_t UIChatEmoticon::page_count() const
	{
		const size_t n = ids_by_tab[static_cast<size_t>(tab)].size();
		return static_cast<int32_t>((n + PER_PAGE - 1) / PER_PAGE);
	}

	int16_t UIChatEmoticon::cell_at(Point<int16_t> cursorpos) const
	{
		// 对齐原生网格：原点 (GRID_LEFT=9, GRID_TOP=51)，单元格 85x60，4列×4行。
		const Point<int16_t> local = cursorpos - position;
		const int16_t gx = local.x() - GRID_LEFT;
		const int16_t gy = local.y() - GRID_TOP;
		if (gx < 0 || gy < 0)
			return -1;
		const int16_t col = static_cast<int16_t>(gx / CELL_W);
		const int16_t row = static_cast<int16_t>(gy / CELL_H);
		if (col >= COLS || row >= ROWS)
			return -1;
		const int16_t idx = static_cast<int16_t>(row * COLS + col);
		return idx < static_cast<int16_t>(page_entries.size()) ? idx : -1;
	}

	void UIChatEmoticon::draw(float inter) const
	{
		// B3：旧实现只画 draw_buttons，而按钮全是不可见 AreaButton，
		// load_page_icons() 载入的 e.icon 从未绘制 → 选择窗几乎全透明。
		// 这里补齐「底板 + tab 标签 + 图标网格 + 页码」四层，与 cell_at 的网格口径完全一致。
		const float fade = fade_alpha();
		const Point<int16_t> org = position;

		// B 方案 P2：底板与 tab 改用原生 ChatExpression 资源（已入 live UIWindow.img）。
		// 原生 backgrnd 实测 384x314，与 WIN_W/WIN_H 对齐；原生坐标见移植包 DLL
		// chatemoticon.cpp:43-46（kTabLeft=4/kTabTop=24/kTabWidth=34/kTabHeight=19）。
#ifdef USE_NX
		nl::node uiroot = nl::nx::UI["UIWindow.img"]["ChatExpression"];
#endif
		// 底板：原生 backgrnd；节点缺失时回退深色半透明面板（空态可见，不崩）。
		bool bg_drawn = false;
#ifdef USE_NX
		nl::node bgnode = uiroot["backgrnd"];
		if (bgnode)
		{
			Texture(bgnode).draw(DrawArgument(org) + fade);
			bg_drawn = true;
		}
#endif
		if (!bg_drawn)
			ColorBox(WIN_W, WIN_H, Color::Name::BLACK, 0.82f).draw(DrawArgument(org) + fade);

		// Tab：原生 enabled/disabled 贴图，与按钮 hitbox（4+i*34, 24, 34x19）对齐；
		// 节点缺失时回退 Text 标签（原 B3 行为）。
		for (int16_t i = 0; i < TAB_COUNT; ++i)
		{
			bool tab_drawn = false;
#ifdef USE_NX
			nl::node tnode = uiroot["Tab"][i == tab ? "enabled" : "disabled"][std::to_string(i)];
			if (tnode)
			{
				Texture(tnode).draw(DrawArgument(org + Point<int16_t>(4 + i * 34, 24)) + fade);
				tab_drawn = true;
			}
#endif
			if (!tab_drawn)
			{
				static const char* const TAB_LABELS[TAB_COUNT] = { "Dynamic0", "Dynamic1", "Dynamic2", "Dynamic3" };
				Text label(Text::Font::A11M, Text::Alignment::CENTER,
					i == tab ? Color::Name::YELLOW : Color::Name::WHITE, TAB_LABELS[i]);
				label.draw(DrawArgument(org + Point<int16_t>(4 + i * 34 + 17, 24 + 10), fade));
			}
		}

		// 图标网格：对齐原生 (GRID_LEFT=9, GRID_TOP=51)、85x60 格、4列×4行，与 cell_at 同口径。
		// 表情帧实测 85x60(ARGB4444) 恰等于格子尺寸 —— 按原尺寸居中绘制，不做缩放，
		// 与 DLL BlitCentered(chatemoticon.cpp:206-216) 一致。这样 4行×60=240 从 y=51
		// 铺到 y=291，正好填满 backgrnd 灰色区（之前 40x40×5行挤在上半部、下方空白）。
		for (size_t i = 0; i < page_entries.size(); ++i)
		{
			const EmoticonEntry& e = page_entries[i];
			const Point<int16_t> cell = org + Point<int16_t>(
				GRID_LEFT + static_cast<int16_t>(i % COLS) * CELL_W,
				GRID_TOP + static_cast<int16_t>(i / COLS) * CELL_H);
			if (e.icon.is_valid())
			{
				// Texture 绘制左上角 = anchor - origin；要图左上角落在 cell，anchor=cell+origin。
				// 帧 85x60 与格子同尺寸，天然居中；若个别帧尺寸不同也以左下原点对齐居中。
				const Point<int16_t> texdim = e.icon.get_dimensions();
				const Point<int16_t> inset(
					static_cast<int16_t>((CELL_W - texdim.x()) / 2),
					static_cast<int16_t>((CELL_H - texdim.y()) / 2));
				const Point<int16_t> origin = e.icon.get_origin();
				const Point<int16_t> anchor = cell + inset + origin;
				e.icon.draw(DrawArgument(anchor) + fade);
			}
			else
				ColorBox(CELL_W - 4, CELL_H - 4, Color::Name::DARKGREY, 0.6f)
					.draw(DrawArgument(cell + Point<int16_t>(2, 2)) + fade);
		}

		// 原生竖向滚动条：上箭头 prev0 / 轨道 base / 下箭头 next0 / 滑块 thumb。
		// 仅当可翻页(page_count>1)时显示滑块，轨道/箭头常驻（与 DLL DrawScrollBar 一致）。
		{
			const Point<int16_t> sp = org + Point<int16_t>(SCROLL_X, SCROLL_TOP);
			if (scroll_base.is_valid())
			{
				// 轨道用 base 纵向平铺（每段 12px），从 top+12 到 top+len-12。
				for (int16_t ty = SCROLL_TOP + SCROLL_BTN;
					ty < SCROLL_TOP + SCROLL_LEN - SCROLL_BTN; ty += SCROLL_BTN)
					scroll_base.draw(DrawArgument(org + Point<int16_t>(SCROLL_X, ty)) + fade);
			}
			if (scroll_prev.is_valid())
				scroll_prev.draw(DrawArgument(sp) + fade);
			if (scroll_next.is_valid())
				scroll_next.draw(DrawArgument(org + Point<int16_t>(SCROLL_X, SCROLL_TOP + SCROLL_LEN - SCROLL_BTN)) + fade);
			if (scroll_thumb.is_valid() && page_count() > 1)
			{
				const int16_t track_top = SCROLL_TOP + SCROLL_BTN;
				const int16_t track_h = SCROLL_LEN - SCROLL_BTN * 2 - SCROLL_BTN; // 拇指可移动范围
				const int16_t ty = track_top + static_cast<int16_t>(
					static_cast<float>(page) / (page_count() - 1) * track_h);
				scroll_thumb.draw(DrawArgument(org + Point<int16_t>(SCROLL_X, ty)) + fade);
			}
		}

		// 页码文本（page_count() 至少 1，显示 1-based 便于玩家对应翻页）。
		page_label.change_text(std::to_string(page + 1) + " / " + std::to_string(page_count()));
		page_label.draw(DrawArgument(
			org + Point<int16_t>(WIN_W / 2, WIN_H - 14), fade));

		// B 方案 P1：翻页箭头，与命中区（WIN_W/2-44 / +24, WIN_H-22, 20x18）对齐。
		// 到边界用灰色不可翻页态，避免玩家对着死按钮狂点。
		const bool can_prev = page > 0;
		const bool can_next = page < page_count() - 1;
		Text prev_arrow(Text::Font::A11M, Text::Alignment::CENTER,
			can_prev ? Color::Name::WHITE : Color::Name::DARKGREY, "<");
		Text next_arrow(Text::Font::A11M, Text::Alignment::CENTER,
			can_next ? Color::Name::WHITE : Color::Name::DARKGREY, ">");
		prev_arrow.draw(DrawArgument(org + Point<int16_t>(WIN_W / 2 - 34, WIN_H - 13), fade));
		next_arrow.draw(DrawArgument(org + Point<int16_t>(WIN_W / 2 + 34, WIN_H - 13), fade));

		UIElement::draw_buttons(inter);
	}

	void UIChatEmoticon::update()
	{
		UIElement::update();
	}

	Button::State UIChatEmoticon::button_pressed(uint16_t buttonid)
	{
		if (buttonid == BtClose)
		{
			deactivate();
			return Button::State::PRESSED;
		}
		if (buttonid >= BtTabBase && buttonid < BtTabBase + TAB_COUNT)
		{
			tab = static_cast<int16_t>(buttonid - BtTabBase);
			page = 0;
			load_page_icons();
			return Button::State::PRESSED;
		}
		// B 方案 P1：翻页，边界钳制在 [0, page_count()-1]，到头不再翻且不重载。
		if (buttonid == BtPagePrev || buttonid == BtPageNext)
		{
			const int32_t last = page_count() - 1;
			const int16_t next = static_cast<int16_t>(
				buttonid == BtPagePrev ? std::max(0, page - 1) : std::min<int32_t>(last, page + 1));
			if (next != page)
			{
				page = next;
				load_page_icons();
			}
			return Button::State::PRESSED;
		}
		return Button::State::NORMAL;
	}

	Cursor::State UIChatEmoticon::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 原生滚动条交互：上/下箭头翻页 + 按住轨道任意位置按比例跳转。
		// 2026-12-13 修复：旧实现用 scroll_dragging 状态机，但 clicked 由上一帧
		// cursor_state 决定（UIStateGame.cpp:959），拖动松开后状态不同步 → 拖不动。
		// 改为无状态：clicked（按住）时直接按 local.y 比例跳页，按住移动持续翻，
		// 松开自然停止；配合 send_scroll 滚轮翻页，交互可靠且直观。
		const Point<int16_t> local = cursorpos - position;
		const bool in_scroll_col = local.x() >= SCROLL_X - 2 && local.x() < SCROLL_X + SCROLL_BTN + 2;
		const int32_t last_page = page_count() - 1;
		if (in_scroll_col && last_page > 0)
		{
			const int16_t top_y = SCROLL_TOP + SCROLL_BTN;
			const int16_t bot_y = SCROLL_TOP + SCROLL_LEN - SCROLL_BTN;
			if (local.y() >= SCROLL_TOP && local.y() < top_y)
			{
				if (clicked && page > 0) { --page; load_page_icons(); }
				return Cursor::State::CANCLICK;
			}
			if (local.y() >= bot_y && local.y() < SCROLL_TOP + SCROLL_LEN)
			{
				if (clicked && page < last_page) { ++page; load_page_icons(); }
				return Cursor::State::CANCLICK;
			}
			if (local.y() >= top_y && local.y() < bot_y && clicked)
			{
				// 按住轨道/滑块：按 y 比例跳到对应页（点哪翻哪、拖动连续翻）。
				const int16_t track_h = bot_y - top_y - SCROLL_BTN;
				const int16_t np = static_cast<int16_t>(
					(local.y() - top_y) * last_page / (track_h > 0 ? track_h : 1));
				const int16_t clamped = static_cast<int16_t>(std::max(0, std::min<int32_t>(last_page, np)));
				if (clamped != page) { page = clamped; load_page_icons(); }
				return Cursor::State::CLICKING;
			}
			return Cursor::State::CANCLICK;
		}

		if (clicked)
		{
			const int16_t idx = cell_at(cursorpos);
			if (idx >= 0 && page_entries[static_cast<size_t>(idx)].usable)
			{
				ChatEmoticonPacket(page_entries[static_cast<size_t>(idx)].id).dispatch();
				return Cursor::State::CLICKING;
			}
		}
		return UIDragElement::send_cursor(clicked, cursorpos);
	}

	void UIChatEmoticon::send_scroll(double yoffset)
	{
		// 2026-12-13 方向修复：滚轮符号写反了。项目权威约定见
		// Slider::send_scroll(Slider.cpp:377-390) 与 UISkillBook.cpp:1022-1024：
		// yoffset<0（下滚）→ 看后面的页 → page+1；yoffset>0（上滚）→ page-1。
		// 旧代码写成 (yoffset>0?1:-1) 恰好相反 → 用户报「鼠标滑动和滚轮方向相反」。
		// 另加光标在窗内的守卫（同 UISkillBook:1006-1010）——UIStateGame:1070 把滚轮
		// 广播给所有 active 元素，不判断光标归属会误翻其它同屏窗。
		if (!is_in_range(UI::get().get_cursor_position()))
			return;
		const int32_t last_page = page_count() - 1;
		if (last_page <= 0)
			return;
		const int16_t shift = (yoffset < 0) ? 1 : ((yoffset > 0) ? -1 : 0);
		if (shift == 0)
			return;
		const int16_t next = static_cast<int16_t>(std::max(0, std::min<int32_t>(
			last_page, page + shift)));
		if (next != page)
		{
			page = next;
			load_page_icons();
		}
	}

	UIElement::Type UIChatEmoticon::get_type() const
	{
		return TYPE;
	}

	void UIChatEmoticon::show_overhead(int32_t char_id, int32_t emoticon_id)
	{
#ifdef USE_NX
		nl::node root = nl::nx::Effect["ChatEmoticon.img"];
		// 按 ID 前缀定位 Dynamic 目录（与 build_ids 同源）。
		std::string dir;
		const int32_t group = emoticon_id / 1000;
		if (group >= 100 && group <= 108) dir = "Dynamic0";
		else if (group >= 200 && group <= 208) dir = "Dynamic1";
		else if (group == 300) dir = "Dynamic2";
		else if (group == 301) dir = "Dynamic3";
		if (dir.empty())
			return;

		nl::node eff = root[dir][std::to_string(emoticon_id)]["effect"];
		if (!eff)
			return;

		OverheadEntry entry;
		entry.char_id = char_id;
		entry.emoticon_id = emoticon_id;
		entry.anim = Animation(eff);
		entry.remaining = 3000;   // 参考包约 3 秒
		// 2026-12-12 位置修复：表情帧 85x60 无显式 origin（MCP 实证 detail 无 origin），
		// Texture 默认左上角锚点，旧 offset=(0,-80) 让整图从角色锚点向右延伸 85px →
		// 真机看着像出现在角色右侧。DLL ShowOverheadEffect(chatemoticon.cpp:710-712)
		// 贴纸 x=5(≈居中)/y=-113 是角色正上方锚点。这里按动画宽高做水平居中补偿，
		// 让表情图居中落在角色正上方（x=-w/2，y 上移到头顶）。
		// 2026-12-13 位置再修：用户真机反馈 -100 仍偏低、底部贴着角色头顶，
		// 期望像对话气泡那样浮在头顶上方且底部与角色留距离。上移到 -130
		// （角色锚点在脚底，头顶约 -100，气泡底 = -130+60=-70 高于头顶 30px）。
		entry.offset = Point<int16_t>(
			static_cast<int16_t>(-entry.anim.get_dimensions().x() / 2),
			-130);
		overhead_entries.push_back(std::move(entry));
#else
		(void)char_id;
		(void)emoticon_id;
#endif
	}

	void UIChatEmoticon::update_overhead()
	{
		auto it = overhead_entries.begin();
		while (it != overhead_entries.end())
		{
			it->anim.update();
			it->remaining -= 16;   // ~60fps 粗略计时
			if (it->remaining <= 0)
				it = overhead_entries.erase(it);
			else
				++it;
		}
	}

	void UIChatEmoticon::draw_overhead(Point<int16_t> viewpos, float alpha)
	{
#ifdef USE_NX
		for (auto& entry : overhead_entries)
		{
			// get_position() 为相对 view 坐标（MapChars.cpp:42 用 +viewpos 得屏幕坐标）。
			if (auto chr = Stage::get().get_character(entry.char_id))
			{
				const Point<int16_t> pos = chr->get_position() + viewpos + entry.offset;
				entry.anim.draw(DrawArgument(pos), alpha);
			}
		}
#else
		(void)viewpos;
		(void)alpha;
#endif
	}
}
