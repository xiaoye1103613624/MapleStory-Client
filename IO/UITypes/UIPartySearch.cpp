//////////////////////////////////////////////////////////////////////////////////
//	PartySearch UI：BtStart→222 / BtStop·Pause→223；列表板无 S→C（匹配走组队邀请）
//////////////////////////////////////////////////////////////////////////////////
#include "UIPartySearch.h"
#include "UISoftKey.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../../Graphics/DrawArgument.h"
#include "../../Gameplay/Stage.h"
#include "../../Character/PartyModel.h" // 2026-12-03 队长前置
#include "UINotice.h" // 2026-12-03 非队长提示
#include "../../Net/Packets/PartySearchPackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"
#include <cstdlib>

#include "../../Util/Locale.h"
#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UIPartySearch::UIPartySearch() :
		has_assets(false),
		searching(false),
		held(false),
		min_level(1),
		max_level(30),
		jobs_mask(0x7FFFFFFF),
		lv_min_field(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::BLACK, Rectangle<int16_t>(62, 62, 102, 80), 3),
		lv_max_field(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::BLACK, Rectangle<int16_t>(150, 62, 190, 80), 3),
		members_field(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::BLACK, Rectangle<int16_t>(248, 62, 278, 80), 2),
		status_label(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK, Locale::text("partysearch.idle"))
	{
		position = Point<int16_t>(260, 60);
		dimension = Point<int16_t>(305, 407);
		dragarea = Point<int16_t>(305, 20);

#ifdef USE_NX
		nl::node root = UiAssetResolve::window("PartySearch");

		if (!root)
		{
			LOG(LOG_WARN, "UIPartySearch: UIWindow.img/PartySearch missing — inactive");
			active = false;
			return;
		}

		has_assets = true;

		if (root["backgrnd"])
		{
			backgrnd = Texture(root["backgrnd"]);
			Point<int16_t> o = backgrnd.get_origin();

			if (o.x() != 0 || o.y() != 0)
				backgrnd.shift(o);

			dimension = backgrnd.get_dimensions();
			dragarea = Point<int16_t>(dimension.x(), 20);
		}

		// 2026-12-01：复选框双态贴图（live PartySearch/check0|check1，回退 Basic.img/CheckBox）。
		if (root["check0"]) check_off = Texture(root["check0"]);
		if (root["check1"]) check_on = Texture(root["check1"]);
		if (!check_off || !check_on)
		{
			nl::node cb = nl::nx::UI["Basic.img"]["CheckBox"];
			if (!check_off && cb["0"]) check_off = Texture(cb["0"]);
			if (!check_on && cb["1"]) check_on = Texture(cb["1"]);
		}
		// 职业复选默认全选（26 槽，bit0..25 对齐服务端 jobTable）。
		job_checked.fill(true);
		recompute_jobs_mask();
		// 职业标签（3 列 × 9 行）；名称本端自绘，不依赖 locale。
		static const char* job_names[26] = {
			"冒险骑士团","新手","魂骑士","战士","圣骑士","骑士","弓箭手","战神","弩手",
			"侠盗","飞侠","刺客","法师","冰雷法师","火毒法师","主教","大魔导士","狂龙战士",
			"拳圣","机械师","恶魔猎手","夜行者","双弩精灵","爆莉萌天使","元素师","隐月"
		};
		for (int i = 0; i < 26; ++i)
			job_labels[i] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, job_names[i]);

		nl::node close = UiAssetResolve::close_btn();

		if (close)
		{
			buttons[Buttons::BtClose] = std::make_unique<MapleButton>(
				close,
				Point<int16_t>(static_cast<int16_t>(dimension.x() - 21), 5)
			);
		}

		// 底排 5 钮：留左右安全边距，避免贴框裁切（真机 305 宽窗左缘曾切掉「开始」）。
		// 2026-12-03 按原生 OnCreate@0x87796a：Start(5)/Pause(73)/Stop(141) y=[top]-34，
		// 原生顺序 Start→Pause→Stop（此前 Stop/Pause 互换且整体偏移+13px）。
		const int16_t by = static_cast<int16_t>(dimension.y() - 34);
		const int16_t btn_xs[5] = { 5, 73, 141, 186, 242 };
		auto place = [&](Buttons id, nl::node n, int16_t x)
		{
			if (n)
				buttons[id] = std::make_unique<MapleButton>(n, Point<int16_t>(x, by));
		};

		place(Buttons::BtStart, root["BtStart"], btn_xs[0]);
		place(Buttons::BtPause, root["BtPause"], btn_xs[1]);
		place(Buttons::BtStop, root["BtStop"], btn_xs[2]);
		place(Buttons::BtReg, root["BtReg"], btn_xs[3]);
		place(Buttons::BtCancel, root["BtCancel"], btn_xs[4]);

		// 默认等级窗：以自身等级为中心，跨度 ≤30
		int32_t lv = static_cast<int32_t>(Stage::get().get_player().get_level());

		if (lv < 1)
			lv = 1;

		min_level = (lv > 15) ? (lv - 15) : 1;
		max_level = min_level + 30;

		if (max_level < lv)
			max_level = lv;

		if (lv > max_level)
			max_level = lv;

		if (max_level - min_level > 30)
			min_level = max_level - 30;

		lv_min_field.set_digits_only(true);
		lv_max_field.set_digits_only(true);
		members_field.set_digits_only(true);
		lv_min_field.change_text(std::to_string(min_level));
		lv_max_field.change_text(std::to_string(max_level));
		members_field.change_text("6");

		center_if_position_unset(dimension);
#endif
	}

	// 2026-12-01：按 26 个职业复选框重算 jobs_mask（bit i ↔ 服务端 jobTable 第 i 槽）。
	void UIPartySearch::recompute_jobs_mask()
	{
		jobs_mask = 0;
		bool any = false;
		for (int i = 0; i < 26; ++i)
		{
			if (job_checked[i]) { jobs_mask |= (1 << i); any = true; }
		}
		if (!any) { job_checked[0] = true; jobs_mask = 1; } // 服务端 log(0) 异常兜底
	}

	// 2026-12-01：把三个输入框文本解析回数值（非法/空回退当前值，不发包）。
	void UIPartySearch::sync_fields()
	{
		auto parse = [](const std::string& t, int32_t fallback) -> int32_t {
			if (t.empty()) return fallback;
			char* end = nullptr;
			long v = std::strtol(t.c_str(), &end, 10);
			return (end && *end == '\0' && v > 0 && v <= 1000) ? static_cast<int32_t>(v) : fallback;
		};
		min_level = parse(lv_min_field.get_text(), min_level);
		max_level = parse(lv_max_field.get_text(), max_level);
		const int32_t mem = parse(members_field.get_text(), 6);
		(void)mem; // 服务端忽略 members，保留 UI 展示
		if (min_level > max_level) { int32_t tmp = min_level; min_level = max_level; max_level = tmp; }
		if (max_level - min_level > 30) max_level = min_level + 30;
	}

	void UIPartySearch::set_searching(bool on)
	{
		searching = on;
		status_label.change_text(on
			? Locale::format("partysearch.searching", std::to_string(min_level) + "-" + std::to_string(max_level))
			: Locale::text("partysearch.idle"));
	}

	void UIPartySearch::start_search()
	{
		// 2026-12-03 按原生083还原：TabPartySearch::StartSearch@0x8791c7 无队伍或非队长
		// → SP_323"你不是队伍的队长"→CUtilDlg::Notice 弹窗（客户端前置，非服务端下发）。
		{
			const Party& pt = PartyModel::get().data();
			const int32_t self = Stage::get().get_player().get_oid();
			if (!pt.in_party() || pt.leader != self)
			{
				UI::get().emplace<UIOk>(Locale::text("partysearch.not_leader"), [](bool) {});
				LOG(LOG_DEBUG, "UIPartySearch: not leader, start blocked");
				return;
			}
		}
		sync_fields();
		recompute_jobs_mask();
		LOG(LOG_DEBUG, "UIPartySearch: START min=" << min_level << " max=" << max_level << " jobs=" << jobs_mask);
		// members 字段服务端忽略；jobs 按复选框位掩码
		PartySearchStartPacket(min_level, max_level, 6, jobs_mask).dispatch();
		held = false; // 重新开始搜索 → 退出原生 state=2 暂挂态
		set_searching(true);
	}

	void UIPartySearch::hold_search()
	{
		// 三端原生对齐（Angel TabPartySearch::HoldSearch@0x879364）：
		// 只发注销包（与 Stop 同包），但置 state=2 并保留报名设置与窗口——
		// "暂挂"不是"停止"。s9 侧没有独立 opcode，靠本地态区分。
		if (!searching)
			return;
		LOG(LOG_DEBUG, "UIPartySearch: HOLD (keep settings)");
		PartySearchStopPacket().dispatch();
		held = true;
		set_searching(false);
	}

	void UIPartySearch::stop_search()
	{
		// 三端原生对齐（Angel TabPartySearch::StopSearch@0x8793a1）：
		// 清设置+关窗+state=0，同样发注销包。当前端无独立重置面板，
		// 关窗由调用方 toggle_active 处理；这里清暂挂态与搜索态。
		if (!searching && !held)
		{
			LOG(LOG_DEBUG, "UIPartySearch: STOP (not searching)");
			return;
		}

		LOG(LOG_DEBUG, "UIPartySearch: STOP (clear all)");
		PartySearchStopPacket().dispatch();
		held = false;
		set_searching(false);
	}

	void UIPartySearch::toggle_active()
	{
		if (active)
		{
			stop_search();
			UIElement::deactivate();
		}
		else
		{
			UIElement::makeactive();
		}
	}

	void UIPartySearch::draw(float inter) const
	{
		if (!has_assets)
			return;

		if (backgrnd)
			backgrnd.draw(position);

		// 2026-12-01：等级/人数输入框（Textfield bounds 已是局部坐标）。
		lv_min_field.draw(position);
		lv_max_field.draw(position);
		members_field.draw(position);

		// 2026-12-01：26 职业复选框（3 列 × 9 行，从 y=110 起，行距 26，列宽 100）。
		for (int i = 0; i < 26; ++i)
		{
			const int16_t cx = static_cast<int16_t>(22 + (i % 3) * 100);
			const int16_t cy = static_cast<int16_t>(110 + (i / 3) * 26);
			const Texture& tex = job_checked[i] ? check_on : check_off;
			if (tex) tex.draw(DrawArgument(position + Point<int16_t>(cx, cy)));
			job_labels[i].draw(DrawArgument(position + Point<int16_t>(cx + 16, cy)));
		}

		// 与底排同口径：避开左边框/标题烤字区，防状态文案左侧被裁。
		status_label.draw(position + Point<int16_t>(24, 48));
		UIElement::draw_buttons(inter);
	}

	void UIPartySearch::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape)
		{
			if (active)
				toggle_active();
			return;
		}
		if (!pressed) return;
		// 2026-12-01：任一输入框聚焦时，键盘交给它（数字由全局 Textfield 通道写入），
		// 不把 S/X/P/R/J 当快捷键，避免输入 "6" 时误触发搜索。
		if (lv_min_field.get_state() == Textfield::State::FOCUSED
			|| lv_max_field.get_state() == Textfield::State::FOCUSED
			|| members_field.get_state() == Textfield::State::FOCUSED)
			return;
		if (keycode == 'S' || keycode == 's') {
			start_search();
		} else if (keycode == 'X' || keycode == 'x' || keycode == 'P' || keycode == 'p') {
			stop_search();
		} else if (keycode == 'R' || keycode == 'r') {
			// R/J 软键：Angel v83 IDA 未找到 CUIPartySearch 对应具名 handler
			// （仅 StartSearch@0xa12073），不臆造语义。保留空分支等真机取证。
		} else if (keycode == 'J' || keycode == 'j') {
			// 同上：不臆造发包。原生若有加入语义需候选选中态，当前端无该状态。
		}
	}

	void UIPartySearch::update()
	{
		UIElement::update();
		if (!active) return;
		lv_min_field.update(position, Point<int16_t>(40, 18));
		lv_max_field.update(position, Point<int16_t>(40, 18));
		members_field.update(position, Point<int16_t>(30, 18));
	}

	Cursor::State UIPartySearch::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		if (!active) return UIElement::send_cursor(clicked, cursorpos);
		const Point<int16_t> rel(cursorpos.x() - position.x(), cursorpos.y() - position.y());

		// 输入框命中：点击设焦点（Textfield::set_state 内部会 UI::focus_textfield）。
		auto field_hit = [&](Textfield& f, int16_t x, int16_t y, int16_t w, int16_t h) -> bool {
			return rel.x() >= x && rel.x() < x + w && rel.y() >= y && rel.y() < y + h;
		};
		if (field_hit(lv_min_field, 62, 62, 40, 18))
		{ if (clicked) { lv_min_field.set_state(Textfield::State::FOCUSED); lv_max_field.set_state(Textfield::State::NORMAL); members_field.set_state(Textfield::State::NORMAL); } return Cursor::State::CANCLICK; }
		if (field_hit(lv_max_field, 150, 62, 40, 18))
		{ if (clicked) { lv_max_field.set_state(Textfield::State::FOCUSED); lv_min_field.set_state(Textfield::State::NORMAL); members_field.set_state(Textfield::State::NORMAL); } return Cursor::State::CANCLICK; }
		if (field_hit(members_field, 248, 62, 30, 18))
		{ if (clicked) { members_field.set_state(Textfield::State::FOCUSED); lv_min_field.set_state(Textfield::State::NORMAL); lv_max_field.set_state(Textfield::State::NORMAL); } return Cursor::State::CANCLICK; }

		// 26 职业复选框命中（与 draw 同坐标）。
		for (int i = 0; i < 26; ++i)
		{
			const int16_t cx = static_cast<int16_t>(22 + (i % 3) * 100);
			const int16_t cy = static_cast<int16_t>(110 + (i / 3) * 26);
			if (rel.x() >= cx && rel.x() < cx + 16 && rel.y() >= cy && rel.y() < cy + 16)
			{
				if (clicked) { job_checked[i] = !job_checked[i]; recompute_jobs_mask(); }
				return Cursor::State::CANCLICK;
			}
		}
		return UIElement::send_cursor(clicked, cursorpos);
	}

	UIElement::Type UIPartySearch::get_type() const
	{
		return TYPE;
	}

	Button::State UIPartySearch::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
			case Buttons::BtClose:
			case Buttons::BtCancel:
				if (active)
					toggle_active();
				break;
			case Buttons::BtStart:
				start_search();
				break;
			case Buttons::BtStop:
				// Angel 6002 StopSearch：清设置+关窗+state=0
				stop_search();
				break;
			case Buttons::BtPause:
				// Angel 6001 HoldSearch@0x879364：暂挂（保留设置/窗口，仅发注销包）
				hold_search();
				break;
			case Buttons::BtReg:
				// PARTY_SEARCH_REGISTER(220) 在 s9 为空 stub → Start 代理（与 SoftKey S 一致）
				start_search();
				break;
			default:
				break;
		}

		return Button::State::NORMAL;
	}
}
