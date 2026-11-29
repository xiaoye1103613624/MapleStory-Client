//////////////////////////////////////////////////////////////////////////////////
//	PartySearch UI：BtStart→222 / BtStop·Pause→223；列表板无 S→C（匹配走组队邀请）
//////////////////////////////////////////////////////////////////////////////////
#include "UIPartySearch.h"
#include "UISoftKey.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../../Gameplay/Stage.h"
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

		nl::node close = UiAssetResolve::close_btn();

		if (close)
		{
			buttons[Buttons::BtClose] = std::make_unique<MapleButton>(
				close,
				Point<int16_t>(static_cast<int16_t>(dimension.x() - 21), 5)
			);
		}

		// 底排 5 钮：留左右安全边距，避免贴框裁切（真机 305 宽窗左缘曾切掉「开始」）。
		const int16_t by = static_cast<int16_t>(dimension.y() - 36);
		const int16_t btn_xs[5] = { 18, 74, 130, 186, 242 };
		auto place = [&](Buttons id, nl::node n, int16_t x)
		{
			if (n)
				buttons[id] = std::make_unique<MapleButton>(n, Point<int16_t>(x, by));
		};

		place(Buttons::BtStart, root["BtStart"], btn_xs[0]);
		place(Buttons::BtStop, root["BtStop"], btn_xs[1]);
		place(Buttons::BtPause, root["BtPause"], btn_xs[2]);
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

		center_if_position_unset(dimension);
#endif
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
		LOG(LOG_DEBUG, "UIPartySearch: START min=" << min_level << " max=" << max_level);
		// members 字段服务端忽略；jobs 全职业位掩码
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
