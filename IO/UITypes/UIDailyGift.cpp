//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																						//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.												//
//																						//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of					//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the					//
//	GNU Affero General Public License for more details.							//
//																						//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
//////////////////////////////////////////////////////////////////////////////////
#include "UIDailyGift.h"

#include "UISoftKey.h"

#include "../UI.h"
#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h"

#include "../../Audio/Audio.h"
#include "../../Data/ItemData.h"
#include "../../MapleStory.h"
#include "../../Net/Packets/DailyGiftPackets.h"
#include "../../Util/Locale.h"
#include "../../Util/Misc.h"
#include "../../Util/UiAssetResolve.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UIDailyGift::UIDailyGift() : UIDragElement<PosDAILYGIFT>()
	{
		hover_slot = -1;
		pressed_slot = -1;
		claim_hover = false;
		claim_pressed = false;
		has_newitem_flash = false;
		progress_visual = 0.0f;
		open_alpha = 0.0f;
		flash_slot = -1;
		flash_remain = 0;
		// B6：假日期仅在 0x3722 快照未到达时兜底；收到快照后由 apply_snapshot 回填真值。
		date_month_start = 10;
		date_day_start = 1;
		date_month_end = 10;
		date_day_end = 31;
		// 真数据未到前的保守初值：全锁、无图标，避免闪出「假可领」误导。
		for (int16_t i = 0; i < kTotalDays; ++i)
			cells[i] = CellVisual::Locked;

		init_layout();
		init_digit_glyphs();
		rebuild_cells();
		refresh_status_texts();
		result_text = Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::YELLOW, "");

		// 192 原生资源优先：UiAssetResolve::window4("dailyGift")（节点名小写，与
		// ShortCutUI 范式一致）。资源由 lead 统一入库；有则画整窗 backgrnd，
		// 无则回退既有 ColorBox 灰框。原生节点缺失不应影响协议/交互。
#ifdef USE_NX
		// 192 原生资源经 orange-wz batch_convert_key(192零IV→GMS) 后，以独立
		// Data/UI/DailyGiftStage.img 入库（散装 img 会由 ImgFiles 合并进 UI.nx）。
		// 先查独立 img 根，再回退 window4("dailyGift")，兼容并进 UIWindow4.img 的历史方案。
		nl::node gift = nl::nx::UI["DailyGiftStage.img"]["dailyGift"];
		if (!gift)
			gift = UiAssetResolve::window4("dailyGift");
		// 高版本完整原生窗是 backgrnd2（741×677：5 条规则 + 等级范围怪物计数框 + 正确日期条/格标签）；
		// backgrnd（741×647）是残缺版（3 条规则、错乱日期条、无计数框），仅作老包兜底。
		nl::node bg = gift["backgrnd2"];
		if (!UiAssetResolve::usable(bg)) bg = gift["backgrnd"];
		if (UiAssetResolve::usable(bg))
		{
			native_bg = Texture(bg);
			has_native_bg = native_bg.is_valid();
			if (has_native_bg)
			{
				// 原生 741×677 整窗：以贴图真实尺寸为准，保持既有拖动/关闭行为。
				const Point<int16_t> native_dim(native_bg.width(), native_bg.height());
				const Point<int16_t> bg_origin = native_bg.get_origin();
				dimension = native_dim;
				dragarea = Point<int16_t>(native_dim.x(), kTitleH);
				// 2026-12-15：backgrnd2 的 origin=(0,9) 会让「按 PNG 像素量出的」格/日期/计数
				// 叠层全部错位 9px（此前只画底图+图标看不出来，补原生 deco 后必须统一基准）。
				// 把底图 origin 归一到 0：此后所有 PNG 像素坐标可直接当锚点相对偏移用，
				// 与 button:Reward 自带 origin 的落点也一致（均相对同一窗口锚点）。
				if (bg_origin.x() != 0 || bg_origin.y() != 0)
					native_bg.shift(bg_origin);

				// 2026-12-15：backgrnd2 之外还有整套原生 deco/数字/按钮节点，此前全部闲置：
				// term/count 数字帧、termPos0..7/countPos0..1 位置、complete 完成图、
				// button:Reward 四态领取钮、mvpLv/mvpBonus/mvpMedal 高级礼物装饰。
				auto load_digits = [](nl::node group, std::array<Texture, 10>& out)
				{
					bool any = false;
					for (int d = 0; d < 10; ++d)
					{
						out[d] = Texture(group[std::to_string(d)]);
						any = any || out[d].is_valid();
					}
					return any;
				};
				has_native_term = load_digits(gift["term"], native_term);
				has_native_count = load_digits(gift["count"], native_count);
				for (int i = 0; i < 8; ++i)
					native_term_pos[i] = static_cast<Point<int16_t>>(gift["termPos" + std::to_string(i)]);
				native_count_pos0 = static_cast<Point<int16_t>>(gift["countPos0"]);
				native_count_pos1 = static_cast<Point<int16_t>>(gift["countPos1"]);

				native_complete = Texture(gift["complete"]);

				nl::node mvp = gift["mvpLv"];
				native_mvp_backgrnd = Texture(mvp["backgrnd"]);
				native_mvp_backgrnd2 = Texture(mvp["backgrnd2"]);
				for (int t = 1; t <= 7; ++t)
				{
					const std::string key = std::to_string(t);
					native_mvp_lv[t] = Texture(mvp[key]);
					native_mvp_bonus[t] = Texture(gift["mvpBonus"][key]["2"]);
					native_mvp_medal[t] = Texture(gift["mvpMedal"][key]);
				}
				static const char* kDayKeys[7] = { "day_07_01", "day_11_01", "day_11_02",
					"day_11_03", "day_21", "day_23", "day_28" };
				for (int d = 0; d < 7; ++d)
					native_mvp_day[d + 1] = Texture(mvp[kDayKeys[d]]);
				has_native_mvp = native_mvp_backgrnd.is_valid() || native_mvp_backgrnd2.is_valid()
					|| native_mvp_lv[1].is_valid() || native_mvp_medal[1].is_valid();

				nl::node reward = gift["button:Reward"]["normal"]["0"];
				if (UiAssetResolve::usable(reward))
				{
					native_reward_origin = Texture(reward).get_origin();
					has_native_reward_btn = true;
				}
			}
		}
		if (!has_native_bg)
			LOG(LOG_WARN, "[DailyGift] 192 native window4(\"dailyGift\")/backgrnd unavailable; gray-box fallback");
#endif

		// 2026-12-10 修复：按钮坐标/尺寸必须按当前生效窗（原生 741×677 或灰盒 560×520）取，
		// 不能一律用灰盒 kWinW/kWinH——否则原生模式下关闭钮/CLAIM 落在窗中间、格子命中区比绘制格小一圈。
		const int16_t view_w = has_native_bg ? kNativeWinW : kWinW;
		const int16_t view_h = has_native_bg ? kNativeWinH : kWinH;
		const int16_t hit_w = has_native_bg ? kNativeSlotW : kSlotW;
		const int16_t hit_h = has_native_bg ? kNativeSlotH : kSlotH;

		nl::node close = UiAssetResolve::close_btn();
		if (close)
			buttons[Buttons::CLOSE] = std::make_unique<MapleButton>(close, Point<int16_t>(view_w - 22, 3));
		else
			buttons[Buttons::CLOSE] = std::make_unique<AreaButton>(Point<int16_t>(view_w - 22, 3), Point<int16_t>(13, 13));

		for (int16_t i = 0; i < kTotalDays; ++i)
		{
			Point<int16_t> origin = slot_origin(i);
			buttons[Buttons::SLOT_BASE + i] = std::make_unique<AreaButton>(
				origin, Point<int16_t>(hit_w, hit_h));
		}

		if (has_native_bg && has_native_reward_btn)
		{
			// 原生 button:Reward 是 198×70 的大图，origin=(-521,-563) 指回共享图集的远处锚点。
			// MapleButton 以 position 为 anchor、贴图左上角 = position - origin；
			// 传 (0,0) 时左上角自然落在 (521,563)（窗右下、紧挨计数框下），正是原生落位。
			buttons[Buttons::CLAIM] = std::make_unique<MapleButton>(gift["button:Reward"], Point<int16_t>(0, 0));
		}
		else
		{
			const int16_t claim_x = view_w - 150;
			const int16_t claim_y = view_h - 52;
			buttons[Buttons::CLAIM] = std::make_unique<AreaButton>(
				Point<int16_t>(claim_x, claim_y), Point<int16_t>(130, 36));
		}

		nl::node item_new = nl::nx::UI["UIWindow2.img"]["Item"]["New"]["inventory"];
		if (!item_new)
			item_new = nl::nx::UI["UIWindow.img"]["Item"]["New"]["inventory"];

		if (item_new)
		{
			newitem_flash = Animation(item_new);
			has_newitem_flash = true;
		}

		if (!has_native_bg)
		{
			dimension = Point<int16_t>(kWinW, kWinH);
			dragarea = Point<int16_t>(kWinW, kTitleH);
		}

		center_if_position_unset(dimension);

		// 构造即请求配置快照（侧栏点击发 OPEN → 0x3722/0 → handler emplace 本窗）。
		// 若 handler 是 emplace 本窗后到达的快照，本次 OPEN 回包时本窗已存在，
		// 直接进入 apply_snapshot，不会重复开窗。
		DailyGiftOpenPacket().dispatch();
		LOG(LOG_INFO, "[DailyGift] open; native_bg=" << has_native_bg
			<< "; 0x3721 OPEN dispatched");
	}

	void UIDailyGift::init_layout()
	{
		window_bg = ColorBox(kWinW, kWinH, Color::Name::MINESHAFT, 0.95f);
		title_bar = ColorBox(kWinW, kTitleH, Color::Name::DARKGREY, 1.0f);
		banner_box = ColorBox(kWinW - 8, kBannerH, Color::Name::JAPANESELAUREL, 1.0f);
		grid_bg = ColorBox(kWinW - 8, kRows * (kSlotH + kSlotGapY) + kGridPadY * 2,
			Color::Name::TUNA, 0.9f);
		footer_box = ColorBox(kWinW - 8, kFooterH - 8, Color::Name::BLACK, 0.92f);

		slot_fill = ColorBox(kSlotW - 2, kSlotH - 2, Color::Name::EMPEROR, 0.95f);
		slot_border = ColorBox(kSlotW, kSlotH, Color::Name::SILVER, 1.0f);
		slot_hover = ColorBox(kSlotW, kSlotH, Color::Name::LIGHTBLUE, 0.35f);
		slot_pressed = ColorBox(kSlotW, kSlotH, Color::Name::BLACK, 0.35f);
		slot_claimed = ColorBox(kSlotW - 2, kSlotH - 2, Color::Name::DARKGREY, 0.7f);
		slot_highlight = ColorBox(kSlotW, kSlotH, Color::Name::SUPERNOVA, 1.0f);
		// 道具槽底板：真图标先画在其上，再叠底板透明蒙层统一观感。
		item_slot_empty = ColorBox(36, 36, Color::Name::MINESHAFT, 0.55f);
		claimed_badge = ColorBox(18, 18, Color::Name::PERSIANGREEN, 1.0f);
		progress_track = ColorBox(160, 10, Color::Name::DARKGREY, 1.0f);
		progress_fill = ColorBox(1, 10, Color::Name::PERSIANGREEN, 1.0f);
		claim_btn = ColorBox(130, 36, Color::Name::PERSIANGREEN, 1.0f);
		flash_box = ColorBox(kSlotW, kSlotH, Color::Name::WHITE, 0.6f);

		// 静态文案进 locale 绑定表（切语言后已开窗立刻换字）；动态值另走 change_text。
		title_text = Text(Text::Font::A11B, Text::Alignment::CENTER, Color::Name::YELLOW);
		bind_text(title_text, "dailygift.title");
		banner_sub = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE);
		bind_text(banner_sub, "dailygift.banner_sub");
		banner_main = Text(Text::Font::A18M, Text::Alignment::LEFT, Color::Name::WHITE);
		bind_text(banner_main, "dailygift.banner_main");

		for (int i = 0; i < 6; ++i)
		{
			footer_rules[i] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE);
			bind_text(footer_rules[i], "dailygift.rule_" + std::to_string(i + 1));
		}

		progress_label = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE);
		bind_text(progress_label, "dailygift.progress");
		claim_label = Text(Text::Font::A12B, Text::Alignment::CENTER, Color::Name::WHITE);
		bind_text(claim_label, "dailygift.claim");
		claimed_mark = Text(Text::Font::A12B, Text::Alignment::CENTER, Color::Name::WHITE, "V");

		status_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "");
	}

	void UIDailyGift::init_digit_glyphs()
	{
		// 每位独立字形，运行时按位拼数字（对等 docs digits/digit_N.png）
		for (int i = 0; i < 10; ++i)
		{
			const std::string ch(1, static_cast<char>('0' + i));
			digit_glyphs[i] = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::WHITE, ch);
			digit_glyphs_date[i] = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::WHITE, ch);
		}

		day_prefix = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE);
		bind_text(day_prefix, "dailygift.day_prefix");
		day_suffix = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE);
		bind_text(day_suffix, "dailygift.day_suffix");
		date_month_unit = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::WHITE);
		bind_text(date_month_unit, "dailygift.date_month");
		date_day_unit = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::WHITE);
		bind_text(date_day_unit, "dailygift.date_day");
		date_range_sep = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::WHITE, " ~ ");
		date_bang = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::WHITE, "!");
	}

	void UIDailyGift::apply_snapshot(int8_t cd, int32_t mask, int8_t lmin, int8_t qdone,
		int32_t kills, int8_t premium, const std::array<int32_t, kTotalDays>& ids,
		const std::array<int32_t, kTotalDays>& counts,
		int8_t start_month, int8_t start_day, int8_t end_month, int8_t end_day)
	{
		current_day = cd;
		claimed_mask = mask;
		level_min = lmin;
		quest_done = qdone;
		kill_count = kills;
		premium_left = premium;
		reward_item_ids = ids;
		reward_counts = counts;
		// B6：真日期回填（灰盒 draw_date_range / 原生 draw_native_date_range 共用）。
		date_month_start = start_month;
		date_day_start = start_day;
		date_month_end = end_month;
		date_day_end = end_day;
		has_snapshot = true;

		refresh_icon_textures();
		rebuild_cells();
		refresh_status_texts();

		LOG(LOG_INFO, "[DailyGift] apply_snapshot day=" << static_cast<int>(cd)
			<< " mask=" << mask << " levelMin=" << static_cast<int>(lmin)
			<< " questDone=" << static_cast<int>(qdone) << " kills=" << kills
			<< " premiumLeft=" << static_cast<int>(premium)
			<< " date=" << static_cast<int>(date_month_start) << "/" << static_cast<int>(date_day_start)
			<< "-" << static_cast<int>(date_month_end) << "/" << static_cast<int>(date_day_end));
	}

	void UIDailyGift::refresh_icon_textures()
	{
		// 28 格真图标：ItemData::get(id).get_icon(false)（NORMAL，非 cash 变体）。
		// 服务端未下发 / id<=0 的格子留空 Texture，draw_slot 走空槽底板，不崩。
		for (int16_t i = 0; i < kTotalDays; ++i)
		{
			reward_icons[i] = Texture();
			if (reward_item_ids[i] > 0)
				reward_icons[i] = ItemData::get(reward_item_ids[i]).get_icon(false);
		}
	}

	void UIDailyGift::rebuild_cells()
	{
		for (int16_t i = 0; i < kTotalDays; ++i)
		{
			const int16_t day = static_cast<int16_t>(i + 1);
			const bool claimed = (claimed_mask & (1 << i)) != 0;
			if (claimed)
				cells[i] = CellVisual::Claimed;
			else if (has_snapshot && day <= current_day)
				cells[i] = CellVisual::Available;
			else
				cells[i] = CellVisual::Locked;
		}

		// 进度条动画目标（真 killCount / 300）。
		const float target = kKillTarget > 0
			? std::min(1.0f, static_cast<float>(std::max(0, kill_count)) / static_cast<float>(kKillTarget))
			: 0.0f;
		progress_visual = target;
	}

	void UIDailyGift::refresh_status_texts()
	{
		// 等级门 + premiumLeft 均来自快照，事件驱动更新，故不进 locale 绑定表。
		const std::string gate = Locale::format("dailygift.level_gate", std::to_string(static_cast<int>(level_min)));
		const std::string prem = Locale::format("dailygift.premium_left", std::to_string(static_cast<int>(premium_left)));
		status_text.change_text(gate + "   " + prem);
	}

	bool UIDailyGift::is_highlight_day(int16_t day_1based) const
	{
		// premium 日的金色角标仅作视觉装饰；可领/已领/锁定仍以 cells 为准。
		for (int16_t d : kHighlightDays)
		{
			if (d == day_1based)
				return true;
		}
		return false;
	}

	Point<int16_t> UIDailyGift::slot_origin(int16_t day_index) const
	{
		const int16_t col = static_cast<int16_t>(day_index % kCols);
		const int16_t row = static_cast<int16_t>(day_index / kCols);
		// 原生 741x647 整窗：格子几何由 orange-wz 导出 PNG 像素实测，
		// 物品图标须落在这些烧录好的格子里（灰盒坐标与原图不符导致"物品不在格中"）。
		if (has_native_bg)
			return Point<int16_t>(
				static_cast<int16_t>(kNativeSlotX0 + col * kNativeSlotStepX),
				static_cast<int16_t>(kNativeSlotY0 + row * kNativeSlotStepY));

		const int16_t grid_top = kTitleH + kBannerH + 8;
		return Point<int16_t>(
			static_cast<int16_t>(kGridPadX + col * (kSlotW + kSlotGapX)),
			static_cast<int16_t>(grid_top + kGridPadY + row * (kSlotH + kSlotGapY)));
	}

	Rectangle<int16_t> UIDailyGift::slot_bounds(int16_t day_index) const
	{
		Point<int16_t> o = slot_origin(day_index);
		const Point<int16_t> sz = has_native_bg
			? Point<int16_t>(kNativeSlotW, kNativeSlotH)
			: Point<int16_t>(kSlotW, kSlotH);
		return Rectangle<int16_t>(o, o + sz);
	}

	int16_t UIDailyGift::slot_at(Point<int16_t> cursor_offset) const
	{
		for (int16_t i = 0; i < kTotalDays; ++i)
		{
			if (slot_bounds(i).contains(cursor_offset))
				return i;
		}
		return -1;
	}

	int16_t UIDailyGift::draw_digits(int32_t value, Point<int16_t> origin, float alpha, bool zero_pad2, bool date_style) const
	{
		if (value < 0)
			value = 0;

		std::vector<int> digits;
		if (value == 0)
		{
			digits.push_back(0);
		}
		else
		{
			int32_t v = value;
			while (v > 0)
			{
				digits.push_back(v % 10);
				v /= 10;
			}
			for (size_t i = 0, j = digits.size(); i + 1 < j; ++i, --j)
				std::swap(digits[i], digits[j - 1]);
		}

		if (zero_pad2 && digits.size() < 2)
			digits.insert(digits.begin(), 0);

		const auto& glyphs = date_style ? digit_glyphs_date : digit_glyphs;
		int16_t x = 0;
		for (int d : digits)
		{
			const int idx = (d >= 0 && d <= 9) ? d : 0;
			glyphs[idx].draw(DrawArgument(origin + Point<int16_t>(x, 0), alpha));
			x = static_cast<int16_t>(x + kDigitAdvance);
		}
		return x;
	}

	void UIDailyGift::draw_day_label(int16_t day_1based, Point<int16_t> slot_abs, float alpha) const
	{
		// 「第」+ digits + 「天」居中于格子顶部
		const int16_t num_w = (day_1based >= 10) ? static_cast<int16_t>(2 * kDigitAdvance) : kDigitAdvance;
		const int16_t prefix_w = day_prefix.width();
		const int16_t suffix_w = day_suffix.width();
		const int16_t total_w = static_cast<int16_t>(prefix_w + num_w + suffix_w);
		Point<int16_t> cursor(
			static_cast<int16_t>(slot_abs.x() + (kSlotW - total_w) / 2),
			static_cast<int16_t>(slot_abs.y() + 3));

		day_prefix.draw(DrawArgument(cursor, alpha));
		cursor = cursor + Point<int16_t>(prefix_w, 0);
		const int16_t used = draw_digits(day_1based, cursor, alpha, false);
		cursor = cursor + Point<int16_t>(used, 0);
		day_suffix.draw(DrawArgument(cursor, alpha));
	}

	void UIDailyGift::draw_date_range(Point<int16_t> origin, float alpha) const
	{
		// MM月 DD日 ~ MM月 DD日!
		Point<int16_t> cursor = origin;
		auto draw_md = [&](int16_t month, int16_t day)
		{
			cursor = cursor + Point<int16_t>(draw_digits(month, cursor, alpha, true, true), 0);
			date_month_unit.draw(DrawArgument(cursor, alpha));
			cursor = cursor + Point<int16_t>(date_month_unit.width() + 2, 0);
			cursor = cursor + Point<int16_t>(draw_digits(day, cursor, alpha, true, true), 0);
			date_day_unit.draw(DrawArgument(cursor, alpha));
			cursor = cursor + Point<int16_t>(date_day_unit.width(), 0);
		};

		draw_md(date_month_start, date_day_start);
		date_range_sep.draw(DrawArgument(cursor, alpha));
		cursor = cursor + Point<int16_t>(date_range_sep.width(), 0);
		draw_md(date_month_end, date_day_end);
		date_bang.draw(DrawArgument(cursor, alpha));
	}

	void UIDailyGift::draw(float inter) const
	{
		const float alpha = open_alpha;
		(void)inter;

		if (has_native_bg)
		{
			// 192 原生整窗 backgrnd2（741×677）：横幅/28格标签/5条规则/计数框标签/日期气泡
			// 已烧录；但动态部分（起止日期数字、kill 计数、图标、已领、高级礼物、领取钮）
			// 必须用原生 deco 节点补画——此前只画底图+图标，是"实现不全"的直接根因。
			native_bg.draw(DrawArgument(position, alpha));
			draw_native_date_range(alpha);
			for (int16_t i = 0; i < kTotalDays; ++i)
			{
				draw_slot(i, alpha);
			}
			// 已领角标/MVP 装饰暂不铺：complete 是 100×100 整格图（高版本仅小角标），
			// mvpLv/mvpBonus/mvpMedal 的父级落点未导出，盲目贴会盖住 28 格。
			// 二者均预留函数，待真机截图/原生布局证据到位再启用（见交付记录）。
			// 2026-12-10：backgrnd2 烧录了「等级范围怪物 /」标签，但数值须动态画（真 kill_count）。
			draw_native_kill_count(alpha);
			// 领奖结果（服务端事件驱动）叠在原生图底部文字区，避免完全无反馈。
			result_text.draw(DrawArgument(position + Point<int16_t>(kNativeWinW / 2, kNativeWinH - 96), alpha));
			UIElement::draw_buttons(alpha);
			return;
		}
		// ↓ 灰盒回退：仅原生资源未入库时走全套自绘。
		window_bg.draw(DrawArgument(position, alpha));
		title_bar.draw(DrawArgument(position, alpha));
		title_text.draw(DrawArgument(position + Point<int16_t>(kWinW / 2, 3), alpha));

		const Point<int16_t> banner_pos = position + Point<int16_t>(4, kTitleH + 2);
		banner_box.draw(DrawArgument(banner_pos, alpha));
		banner_sub.draw(DrawArgument(banner_pos + Point<int16_t>(12, 10), alpha));
		banner_main.draw(DrawArgument(banner_pos + Point<int16_t>(12, 32), alpha));

		ColorBox bubble(170, 28, Color::Name::ENDEAVOUR, 0.95f);
		bubble.draw(DrawArgument(banner_pos + Point<int16_t>(kWinW - 210, 22), alpha));
		draw_date_range(banner_pos + Point<int16_t>(kWinW - 200, 28), alpha);

		const int16_t grid_top = kTitleH + kBannerH + 8;
		grid_bg.draw(DrawArgument(position + Point<int16_t>(4, grid_top), alpha));

		for (int16_t i = 0; i < kTotalDays; ++i)
			draw_slot(i, alpha);

		const int16_t footer_y = kWinH - kFooterH;
		footer_box.draw(DrawArgument(position + Point<int16_t>(4, footer_y + 4), alpha));

		for (int i = 0; i < 6; ++i)
			footer_rules[i].draw(DrawArgument(position + Point<int16_t>(14, footer_y + 10 + i * 14), alpha));

		draw_progress_bar(position + Point<int16_t>(kWinW - 180, footer_y + 18));
		draw_claim_button(position + Point<int16_t>(kWinW - 150, kWinH - 52));

		// 等级门 / premiumLeft 与最近领奖结果提示（动态文案）。
		status_text.draw(DrawArgument(position + Point<int16_t>(14, footer_y + 4), alpha));
		result_text.draw(DrawArgument(position + Point<int16_t>(kWinW / 2, kWinH - 72), alpha));

		UIElement::draw_buttons(alpha);
	}

	void UIDailyGift::draw_slot(int16_t day_index, float alpha) const
	{
		const Point<int16_t> abs = position + slot_origin(day_index);
		const CellVisual state = cells[day_index];
		const bool claimed = state == CellVisual::Claimed;
		const bool locked = state == CellVisual::Locked;
		const bool available = state == CellVisual::Available;

		// 格子尺寸：原生烧录格 vs 灰盒自绘格。
		const int16_t cell_w = has_native_bg ? kNativeSlotW : kSlotW;
		const int16_t cell_h = has_native_bg ? kNativeSlotH : kSlotH;

		if (!has_native_bg)
		{
			if (available)
				slot_highlight.draw(DrawArgument(abs, alpha)); // 可领格高亮
			else
				slot_border.draw(DrawArgument(abs, alpha));
			slot_fill.draw(DrawArgument(abs + Point<int16_t>(1, 1), alpha));
		}

		// 真图标：服务端下发 rewardItemIds[day] → ItemData 图标画在格子内容区中央。
		// 原生模式只叠图标/数量，不画边框灰蒙（原图已烧录格子状态外观）。
		const Texture& icon = reward_icons[day_index];
		if (icon.is_valid())
		{
			const Point<int16_t> icon_pos(
				static_cast<int16_t>((cell_w - icon.width()) / 2),
				static_cast<int16_t>((cell_h - icon.height()) / 2));
			icon.draw(DrawArgument(abs + icon_pos, locked ? alpha * 0.35f : alpha));

			// B2：原生模式点击反馈。旧实现 hover/pressed 框都在 !has_native_bg 门控内，
			// 真机路径（有原生烧录背景）点击后无任何"圈住物品"反馈；用户误认 premium
			// 金角为选中态。这里按 icon 实际尺寸 + 4px padding 画四条 1px 半透明描边，
			// 覆盖图标轮廓而非整格，避免遮挡 192 原生格子的烧录外观。
			if (has_native_bg && !claimed && !locked &&
				(hover_slot == day_index || pressed_slot == day_index))
			{
				const bool pressed = pressed_slot == day_index;
				const Color::Name edge = pressed ? Color::Name::YELLOW : Color::Name::WHITE;
				const float edge_alpha = alpha * (pressed ? 0.65f : 0.35f);  // 上线级：半透明描边
				const Point<int16_t> box = abs + icon_pos + Point<int16_t>(-4, -4);
				const int16_t bw = static_cast<int16_t>(icon.width() + 8);
				const int16_t bh = static_cast<int16_t>(icon.height() + 8);
				ColorBox(bw, 1, edge, edge_alpha).draw(box);                       // 上
				ColorBox(bw, 1, edge, edge_alpha).draw(box + Point<int16_t>(0, bh - 1)); // 下
				ColorBox(1, bh, edge, edge_alpha).draw(box);                       // 左
				ColorBox(1, bh, edge, edge_alpha).draw(box + Point<int16_t>(bw - 1, 0)); // 右
			}
		}
		else if (!has_native_bg)
		{
			item_slot_empty.draw(DrawArgument(abs + Point<int16_t>((cell_w - 36) / 2, 26), alpha));
		}

		// 数量：服务端已下发 reward_counts[28]，画在图标右下角（原生道具格惯例）。
		// x 右对齐到格子右缘留 3px，y 在图标下方；count<=1 不画。
		if (day_index < static_cast<int16_t>(reward_counts.size()))
		{
			const int32_t count = reward_counts[day_index];
			if (count > 1)
			{
				const std::string cnt = std::to_string(count);
				int16_t digits_w = static_cast<int16_t>(cnt.size() * kDigitAdvance);
				Point<int16_t> c(
					static_cast<int16_t>(abs.x() + cell_w - 3 - digits_w),
					static_cast<int16_t>(abs.y() + cell_h - kDigitAdvance - 2));
				for (char ch : cnt)
				{
					const int idx = (ch >= '0' && ch <= '9') ? (ch - '0') : 0;
					digit_glyphs[idx].draw(DrawArgument(c, alpha));
					c = c + Point<int16_t>(kDigitAdvance, 0);
				}
			}
		}

		if (!has_native_bg)
		{
			// 仅灰盒模式画格子状态装饰；原生图的已领/未解锁外观已烧录，不再叠加。
			if (locked)
			{
				ColorBox lock(cell_w - 2, cell_h - 2, Color::Name::DARKGREY, 0.65f);
				lock.draw(DrawArgument(abs + Point<int16_t>(1, 1), alpha));
			}
			else if (claimed)
			{
				slot_claimed.draw(DrawArgument(abs + Point<int16_t>(1, 1), alpha * 0.9f));
				claimed_badge.draw(DrawArgument(abs + Point<int16_t>(cell_w - 22, 4), alpha));
				claimed_mark.draw(DrawArgument(abs + Point<int16_t>(cell_w - 13, 5), alpha));
			}
			if (hover_slot == day_index && !claimed && !locked)
				slot_hover.draw(DrawArgument(abs, alpha));
			if (pressed_slot == day_index && !claimed && !locked)
				slot_pressed.draw(DrawArgument(abs, alpha));
			draw_day_label(static_cast<int16_t>(day_index + 1), abs, alpha);
		}

		// premium 日金色角标（视觉装饰，与领取状态无关）。
		if (is_highlight_day(static_cast<int16_t>(day_index + 1)))
		{
			ColorBox mvp(12, 12, Color::Name::SUPERNOVA, 1.0f);
			mvp.draw(DrawArgument(abs + Point<int16_t>(3, 3), alpha));
		}

		if (flash_slot == day_index && flash_remain > 0)
		{
			// 视觉闪光仅由本地点击触发；格子是否变「已领」完全由 0x3722 结果驱动。
			const float flash_a = alpha * (static_cast<float>(flash_remain) / 18.0f);
			if (has_newitem_flash)
				newitem_flash.draw(DrawArgument(abs + Point<int16_t>(1, 1), flash_a), 1.0f);
			else
				flash_box.draw(DrawArgument(abs, flash_a));
		}
	}

	void UIDailyGift::draw_progress_bar(Point<int16_t> origin) const
	{
		progress_label.draw(origin);
		progress_track.draw(origin + Point<int16_t>(0, 16));

		const int16_t fill_w = static_cast<int16_t>(160.0f * progress_visual);
		if (fill_w > 0)
		{
			ColorBox fill(fill_w, 10, Color::Name::PERSIANGREEN, 1.0f);
			fill.draw(origin + Point<int16_t>(0, 16));
		}

		// 进度数字用 0-9 拼装：真 killCount / 300。
		Point<int16_t> num_pos = origin + Point<int16_t>(0, 30);
		num_pos = num_pos + Point<int16_t>(draw_digits(kill_count, num_pos, 1.0f, true), 0);
		Text slash(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::LIGHTGREEN, " / ");
		slash.draw(num_pos);
		num_pos = num_pos + Point<int16_t>(slash.width(), 0);
		draw_digits(kKillTarget, num_pos, 1.0f, true);
	}

	void UIDailyGift::draw_claim_button(Point<int16_t> origin) const
	{
		Color::Name color = Color::Name::PERSIANGREEN;
		float opc = 1.0f;
		if (claim_pressed)
		{
			color = Color::Name::JAPANESELAUREL;
			opc = 0.85f;
		}
		else if (claim_hover)
		{
			color = Color::Name::LIGHTGREEN;
		}

		ColorBox btn(130, 36, color, opc);
		btn.draw(origin);
		claim_label.draw(origin + Point<int16_t>(65, 10));
	}

	void UIDailyGift::draw_native_kill_count(float alpha) const
	{
		// backgrnd2 烧录了「等级范围怪物 /」标签与斜杠（实测 x≈670），但斜杠两侧的
		// 两个数字都要动态画：左=当前杀怪数、右=目标 300（高版本截图 "000 / 300"）。
		// orange-wz 实测 countPos1=(637,537) 在斜杠左（当前值槽），
		//               countPos0=(677,537) 在斜杠右（目标值槽）。
		if (!has_snapshot)
			return;

		const int16_t slot_w = has_native_count ? 8 : kDigitAdvance;
		const int16_t y = native_count_pos1.y(); // 两槽 y 相同（537）

		// 逐位绘制助手：原生 count/0..9 优先，缺则回退通用字形（真机未验，如实声明）。
		auto draw_num = [&](const std::string& text, int16_t x)
		{
			for (size_t i = 0; i < text.size(); ++i)
			{
				const int idx = (text[i] >= '0' && text[i] <= '9') ? (text[i] - '0') : 0;
				const Point<int16_t> p(position.x() + x + static_cast<int16_t>(i * slot_w),
					position.y() + y);
				if (has_native_count)
					native_count[idx].draw(DrawArgument(p, alpha));
				else
					digit_glyphs[idx].draw(DrawArgument(p, alpha));
			}
		};

		// 当前值：固定 3 位零填充，左对齐从 countPos1=(637,537) 起，末位紧邻斜杠左侧。
		// 高版本截图中的 "000 / 300" 正是这个排布。
		int cur_val = std::max(0, kill_count);
		if (cur_val > 999)
			cur_val = 999;
		char cur_buf[4];
		std::snprintf(cur_buf, sizeof(cur_buf), "%03d", cur_val);
		draw_num(cur_buf, native_count_pos1.x());

		// 目标值：左对齐从 countPos0 起，固定为 kKillTarget（一般 300）。
		const std::string target = std::to_string(kKillTarget);
		draw_num(target, native_count_pos0.x());
	}

	void UIDailyGift::draw_native_date_range(float alpha) const
	{
		// 顶栏日期气泡：高版本截图为 10月01日 ~ 10月31日，8 个数字位由 termPos0..7 定位。
		// termPos0..3 = 起始 月十位/月个位/日十位/日个位（两行交叉：y47/65），
		// termPos4..7 = 截止 月十位/月个位/日十位/日个位。
		// 服务端真日期由 apply_snapshot 回填（0x3722 包尾 4B），无快照时用兜底假值。
		const uint8_t vals[8] = {
			static_cast<uint8_t>(date_month_start / 10), static_cast<uint8_t>(date_month_start % 10),
			static_cast<uint8_t>(date_day_start / 10), static_cast<uint8_t>(date_day_start % 10),
			static_cast<uint8_t>(date_month_end / 10), static_cast<uint8_t>(date_month_end % 10),
			static_cast<uint8_t>(date_day_end / 10), static_cast<uint8_t>(date_day_end % 10)
		};
		for (int i = 0; i < 8; ++i)
		{
			const Point<int16_t> p = position + native_term_pos[i];
			if (has_native_term)
				native_term[vals[i] % 10].draw(DrawArgument(p, alpha));
			else
				digit_glyphs_date[vals[i] % 10].draw(DrawArgument(p, alpha));
		}
	}

	void UIDailyGift::draw_native_claimed_mark(int16_t day_index, float alpha) const
	{
		// 原生 complete（100×100）是完成/已领图，居中叠在对应格上（格≈102×101）。
		if (!native_complete.is_valid())
			return;
		const Point<int16_t> o = slot_origin(day_index);
		const Point<int16_t> p(
			static_cast<int16_t>(o.x() + (kNativeSlotW - native_complete.width()) / 2),
			static_cast<int16_t>(o.y() + (kNativeSlotH - native_complete.height()) / 2));
		native_complete.draw(DrawArgument(position + p, alpha * 0.85f));
	}

	void UIDailyGift::draw_native_mvp_bonus(float alpha) const
	{
		// 高级/MVP 礼物装饰：按 premiumLeft 决定 tier（服务端固定 1，故 tier=1）。
		// 节点 mvpLv/backgrnd(171×88) 与 mvpLv/1..7（80×81）在高版本截图中位于界面右侧，
		// 具体锚点 orange-wz 只给了各节点自身 origin（-1,1）/(-5,6)，未给父级 pos；
		// 依据 backgrnd2 尺寸把它们放在右侧空白带（x≈556,y≈112），避免压住 28 格与规则。
		if (!has_native_mvp || premium_left <= 0)
			return;
		const int tier = std::min<int>(static_cast<int>(premium_left), 7);
		const Point<int16_t> base(556, 112); // 右侧高级礼物区（原生 mvp 装饰带）

		if (native_mvp_backgrnd.is_valid())
			native_mvp_backgrnd.draw(DrawArgument(position + base, alpha));
		if (native_mvp_lv[tier].is_valid())
			native_mvp_lv[tier].draw(DrawArgument(position + base + Point<int16_t>(-5, 6), alpha));
		if (native_mvp_bonus[tier].is_valid())
			native_mvp_bonus[tier].draw(DrawArgument(position + base + Point<int16_t>(-72, -23), alpha));
		if (native_mvp_medal[tier].is_valid())
			native_mvp_medal[tier].draw(DrawArgument(position + base + Point<int16_t>(-1, 2), alpha));
		const Texture& day_tex = native_mvp_day[tier].is_valid() ? native_mvp_day[tier] : native_mvp_backgrnd2;
		if (day_tex.is_valid())
			day_tex.draw(DrawArgument(position + base + Point<int16_t>(0, 6), alpha * 0.9f));
	}

	void UIDailyGift::update()
	{
		UIElement::update();

		if (open_alpha < 1.0f)
		{
			open_alpha += 0.08f;
			if (open_alpha > 1.0f)
				open_alpha = 1.0f;
		}

		const float target = kKillTarget > 0
			? std::min(1.0f, static_cast<float>(std::max(0, kill_count)) / static_cast<float>(kKillTarget))
			: 0.0f;
		const float step = (target - progress_visual) / 12.0f;
		if (std::abs(step) > 0.0001f)
		{
			progress_visual += step;
			if ((step > 0.0f && progress_visual > target) || (step < 0.0f && progress_visual < target))
				progress_visual = target;
		}

		if (flash_remain > 0)
		{
			--flash_remain;
			if (has_newitem_flash)
				newitem_flash.update(6);
			if (flash_remain <= 0)
				flash_slot = -1;
		}
	}

	void UIDailyGift::remove_cursor()
	{
		UIDragElement::remove_cursor();
		hover_slot = -1;
		hover_slot_tip = -1;
		pressed_slot = -1;
		claim_hover = false;
		claim_pressed = false;
	}

	Cursor::State UIDailyGift::send_cursor(bool clicked, Point<int16_t> cursor_offset)
	{
		Cursor::State drag_state = UIDragElement::send_cursor(clicked, cursor_offset);
		if (dragged)
			return drag_state;

		Point<int16_t> local = cursor_offset - position;

		// 2026-12-10：与构造函数同口径，原生窗用 741×677，灰盒用 560×520。
		const int16_t view_w = has_native_bg ? kNativeWinW : kWinW;
		const int16_t view_h = has_native_bg ? kNativeWinH : kWinH;
		Rectangle<int16_t> claim_rc;
		if (has_native_bg && has_native_reward_btn)
		{
			// 原生 button:Reward 命中区 = 贴图矩形；与 MapleButton::bounds 同口径。
			const Point<int16_t> lt = -native_reward_origin;
			claim_rc = Rectangle<int16_t>(lt, lt + Point<int16_t>(198, 70));
		}
		else
		{
			const int16_t claim_x = view_w - 150;
			const int16_t claim_y = view_h - 52;
			claim_rc = Rectangle<int16_t>(
				Point<int16_t>(claim_x, claim_y),
				Point<int16_t>(claim_x + 130, claim_y + 36));
		}

		claim_hover = claim_rc.contains(local);
		if (!clicked)
			claim_pressed = false;

		int16_t slot = slot_at(local);
		hover_slot = slot;

		// hover 变化时弹道具 tooltip（物品名/数量/说明走原生 ItemTooltip）。
		if (slot != hover_slot_tip)
		{
			hover_slot_tip = slot;
			if (slot >= 0 && slot < static_cast<int16_t>(reward_item_ids.size())
				&& reward_item_ids[slot] > 0)
				UI::get().show_item(Tooltip::Parent::ITEMINVENTORY, reward_item_ids[slot]);
			else
				UI::get().clear_tooltip(Tooltip::Parent::ITEMINVENTORY);
		}

		if (clicked)
		{
			if (claim_hover)
				claim_pressed = true;
			pressed_slot = slot;
		}
		else
		{
			pressed_slot = -1;
		}

		Cursor::State btn_state = UIElement::send_cursor(clicked, cursor_offset);
		if (btn_state == Cursor::State::CANCLICK || claim_hover || slot >= 0)
			return Cursor::State::CANCLICK;

		return btn_state;
	}

	void UIDailyGift::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape) { close(); return; }
		if (!pressed) return;
		if (keycode == 'C' || keycode == 'c' || keycode == 'S' || keycode == 's')
		{
			// 保留既有空行为（关闭/Layout 等不变）。
		}
	}

	UIElement::Type UIDailyGift::get_type() const
	{
		return TYPE;
	}

	Button::State UIDailyGift::button_pressed(uint16_t buttonid)
	{
		if (buttonid == Buttons::CLOSE)
		{
			close();
			return Button::State::NORMAL;
		}

		if (buttonid == Buttons::CLAIM)
		{
			// 底部「领取礼物」：领当前日（若可领）。
			if (has_snapshot && current_day > 0 && current_day <= kTotalDays)
			{
				const int16_t idx = static_cast<int16_t>(current_day - 1);
				if (cells[idx] == CellVisual::Available)
					request_claim(current_day);
			}
			return Button::State::NORMAL;
		}

		if (buttonid >= Buttons::SLOT_BASE && buttonid < Buttons::SLOT_BASE + kTotalDays)
		{
			const int16_t idx = static_cast<int16_t>(buttonid - Buttons::SLOT_BASE);
			request_claim(static_cast<int16_t>(idx + 1));
			return Button::State::NORMAL;
		}

		return Button::State::NORMAL;
	}

	void UIDailyGift::request_claim(int16_t day)
	{
		const int16_t idx = static_cast<int16_t>(day - 1);
		if (!has_snapshot || idx < 0 || idx >= kTotalDays)
			return;
		if (cells[idx] != CellVisual::Available)
			return; // 已领 / 未解锁不可发领取包

		// 真实领取只发 0x3721 CLAIM；本地仅保留闪光动画，不预置「已领」态。
		DailyGiftClaimPacket(day).dispatch();
		play_claim_flash(idx);
		LOG(LOG_INFO, "[DailyGift] 0x3721 CLAIM day=" << day);
	}

	void UIDailyGift::play_claim_flash(int16_t day_index)
	{
		flash_slot = day_index;
		flash_remain = 18;
		if (has_newitem_flash)
			newitem_flash.reset();
		Sound(Sound::Name::BUTTONCLICK).play();
	}

	void UIDailyGift::close()
	{
		LOG(LOG_INFO, "[DailyGift] close");
		deactivate();
	}

	void UIDailyGift::on_claim_result(int8_t result_code, int8_t day, int32_t item_id, int32_t count)
	{
		// 真实结果由服务端驱动：仅成功码把对应格置为已领；失败码给出可见提示。
		static const char* kFailHint[] = {
			"", "等级不足", "杀怪不足", "已领过", "非当前日", "月限已尽"
		};

		if (result_code == 0)
		{
			const int16_t idx = static_cast<int16_t>(day - 1);
			if (idx >= 0 && idx < kTotalDays)
			{
				claimed_mask |= (1 << idx);
				cells[idx] = CellVisual::Claimed;
			}
			result_text.change_text(Locale::format("dailygift.claim_ok",
				std::to_string(static_cast<int>(day)) + " x" + std::to_string(count)));
			LOG(LOG_INFO, "[DailyGift] claim OK day=" << static_cast<int>(day)
				<< " item=" << item_id << " count=" << count);
		}
		else
		{
			const int code = static_cast<int>(result_code);
			const std::string hint = (code >= 1 && code <= 5)
				? kFailHint[code] : "领取失败";
			result_text.change_text(Locale::format("dailygift.claim_fail", hint));
			// 失败不推进格子状态；闪光结束后自然消失，不残留假已领。
			LOG(LOG_WARN, "[DailyGift] claim FAIL code=" << code << " day=" << static_cast<int>(day));
		}
	}
}
