//////////////////////////////////////////////////////////////////////////////////
// UIClientInfo 实现。数据源：Window::get_perf_fps / Session::tcp_rtt_us /
// weather::State（游戏时间+天空）。位置跟随 UIMiniMap，随其 MIN/NORMAL/MAX 尺寸浮动。
//////////////////////////////////////////////////////////////////////////////////
#include "UIClientInfo.h"
#include "UIMiniMap.h"
#include "../Components/TextTooltip.h"   // TooltipBackdrop（角色名片同款背板）
#include "../UI.h"
#include "../Window.h"
#include "../../Net/Session.h"
#include "../../Constants.h"
#include "../../Weather/WeatherState.h"
#include "../../Weather/WeatherConfig.h"
#include "../../Weather/WeatherWind.h"
#include "../../Character/StatusSummary.h"

#include <string>
#include <cstdio>
#include <algorithm>

namespace ms
{
	namespace
	{
		static const char* sky_name_of(weather::Sky sky)
		{
			switch (sky)
			{
			case weather::Sky::CLEAR: return "晴空万里";
			case weather::Sky::RAIN: return "降雨";
			case weather::Sky::SNOW: return "降雪";
			case weather::Sky::OVERCAST: return "阴天/乌云密布";
			case weather::Sky::STORM: return "狂风暴雨/电闪雷鸣";
			case weather::Sky::BLIZZARD: return "暴雪";
			case weather::Sky::LEAVES: return "落叶（微风）";
			case weather::Sky::BLOSSOM: return "飞花";
			case weather::Sky::SANDSTORM: return "沙尘暴";
			default: return "未知";
			}
		}

		const char* kIconNames[24] = {
			"00_clear.png","01_partly_cloudy.png","02_shower.png","03_clear_night.png",
			"04_partly_cloudy_night.png","05_shower_night.png","06_overcast.png","07_light_rain.png",
			"08_moderate_rain.png","09_heavy_rain.png","10_storm_rain.png","11_thunderstorm.png",
			"12_thunder_hail.png","13_light_snow.png","14_moderate_snow.png","15_heavy_snow.png",
			"16_blizzard.png","17_sleet.png","18_freezing_rain.png","19_fog.png",
			"20_sandstorm.png","21_blowing_dust.png","22_floating_dust.png","23_haze.png"
		};
		// Sky -> 图标索引（按强度细分在 icon_index 里处理）
		int icon_index(weather::Sky sky, uint8_t lvl, bool night)
		{
			switch (sky)
			{
			case weather::Sky::CLEAR:     return night ? 3 : 0;
			case weather::Sky::OVERCAST:  return 6;
			case weather::Sky::RAIN:      return lvl == 0 ? 7 : (lvl == 2 ? 9 : 8);
			case weather::Sky::STORM:     return 11;
			case weather::Sky::SNOW:      return lvl == 0 ? 13 : (lvl == 2 ? 15 : 14);
			case weather::Sky::BLIZZARD:  return 16;
			case weather::Sky::LEAVES:    return 20;
			case weather::Sky::BLOSSOM:   return 17;
			case weather::Sky::SANDSTORM: return 20;
			default: return 0;
			}
		}
		std::string weather_detail(weather::Sky sky)
		{
			const char* name = sky_name_of(sky);
			std::string s = "[天气系统] 当前：";
			s += name;
			s += "\n天气由服务端权威下发（0x373D 天空/时钟、0x3741 强度、0x3742 现象），两包之间客户端本地推进。";
			s += "\n风向/风力驱动降雨斜度、雪花飘落与草木摇摆；强度档(轻/中/强)联动粒子密度、积水积雪与打滑。";
			s += "\n雷暴时云内电光游走 + 云地分叉闪电（远近分层）；地表按雨雪强度积累水坑/积雪。";
			return s;
		}
	}

	const char* UIClientInfo::sky_name(weather::Sky sky)
	{
		switch (sky)
		{
		case weather::Sky::CLEAR: return "晴空万里";
		case weather::Sky::RAIN: return "降雨";
		case weather::Sky::SNOW: return "降雪";
		case weather::Sky::OVERCAST: return "阴天/乌云密布";
		case weather::Sky::STORM: return "狂风暴雨/电闪雷鸣";
		case weather::Sky::BLIZZARD: return "暴雪";
		case weather::Sky::LEAVES: return "落叶（微风）";
		case weather::Sky::BLOSSOM: return "飞花";
		case weather::Sky::SANDSTORM: return "沙尘暴";
		default: return "未知";
		}
	}

	Color::Name UIClientInfo::perf_color(int value, int green, int yellow)
	{
		if (value < 0) return Color::Name::WHITE;
		// FPS 越高越好：>=green 绿，yellow..green 黄，<yellow 红。
		// 延迟越低越好：<=green 绿，green..yellow 黄，>yellow 红。
		// 两个语义相反，用两个函数区分，避免把 324 FPS 判成红色。
		return Color::Name::GREEN; // 仅占位，实际由 fps_color/rtt_color 决定
	}

	static Color::Name fps_color(int fps)
	{
		if (fps >= 50) return Color::Name::GREEN;
		if (fps >= 30) return Color::Name::YELLOW;
		return Color::Name::RED;
	}
	static Color::Name rtt_color(int ms)
	{
		if (ms <= 60) return Color::Name::GREEN;
		if (ms <= 150) return Color::Name::YELLOW;
		return Color::Name::RED;
	}

	UIClientInfo::UIClientInfo() :
		fps_label_(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::GREEN),
		fps_outline_(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK),
		rtt_label_(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::WHITE),
		rtt_outline_(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::BLACK),
		clock_label_(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE),
		weather_label_(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW),
		weather_outline_(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK)
	{
		for (int i = 0; i < 24; ++i)
		{
			icons_[i].load(0x70000000u + static_cast<size_t>(i),
				{ std::string("UI/WeatherIcons/") + kIconNames[i] });
		}
		if (icons_[0].is_valid())
		{
			icon_src_w_ = icons_[0].width();
			icon_src_h_ = icons_[0].height();
		}
		relayout();
	}

	void UIClientInfo::relayout()
	{
		auto mm = UI::get().get_element<UIMiniMap>();
		Point<int16_t> base(6, 110);
		int16_t mmh = 100;
		if (mm)
		{
			base = mm->get_abs_position();
			Point<int16_t> dim = mm->get_abs_dimension();
			mmh = dim.y() > 0 ? dim.y() : 100;
		}
		position_ = base + Point<int16_t>(4, mmh + 6);  // 小地图下方留 6px 间隔
		line_y1_ = position_.y();
		line_y2_ = line_y1_ + 18;                        // 行间保持 18px 间隔
		// 2026-12-20：同步基类 position/dimension——UIStateGame::get_front 用基类的
		// is_in_range 做命中判定，只维护自己的 position_ 会导致 hover 永不分发。
		position = position_;
		dimension = Point<int16_t>(186, 42);
	}

	void UIClientInfo::update()
	{
		relayout();
		// FPS
		const int fps = Window::get().get_perf_fps();
		if (fps != last_fps_)
		{
			last_fps_ = fps;
			char buf[24];
			std::snprintf(buf, sizeof(buf), "FPS %d", fps);
			fps_label_.change_text(buf);
			fps_outline_.change_text(buf);
			fps_label_.change_color(fps_color(fps));
		}
		// 延迟：内核 RTT；回环/未连接取不到 → --（与标题口径一致）
		uint64_t rtt_us = 0;
		int rtt_ms = Session::get().tcp_rtt_us(rtt_us) ? static_cast<int>(rtt_us / 1000) : -1;
		if (rtt_ms != last_rtt_)
		{
			last_rtt_ = rtt_ms;
			char buf[24];
			if (rtt_ms >= 0) std::snprintf(buf, sizeof(buf), "%d ms", rtt_ms);
			else std::snprintf(buf, sizeof(buf), "-- ms");
			rtt_label_.change_text(buf);
			rtt_outline_.change_text(buf);
			rtt_label_.change_color(rtt_ms < 0 ? Color::Name::WHITE : rtt_color(rtt_ms));
		}
		// 游戏时间（与 UIBuffList 同格式）
		const weather::State& wst = weather::State::get();
		const int minute = wst.has_state() ? wst.minute_of_day() : -1;
		const int date = wst.has_state() ? wst.game_date() : 0;
		if (minute != last_minute_ || date != last_date_)
		{
			last_minute_ = static_cast<int16_t>(minute);
			last_date_ = static_cast<int16_t>(date);
			char buf[32];
			if (minute < 0) buf[0] = '\0';
			else if (date > 0) std::snprintf(buf, sizeof(buf), "%02d月%02d日 %02d:%02d",
				date / 100, date % 100, minute / 60, minute % 60);
			else std::snprintf(buf, sizeof(buf), "%02d:%02d", minute / 60, minute % 60);
			clock_label_.change_text(buf);
		}
		// 天气文字
		const weather::Sky sky = wst.has_state() ? wst.sky() : weather::Sky::CLEAR;
		if (sky != last_sky_)
		{
			last_sky_ = sky;
			weather_label_.change_text(sky_name(sky));
			weather_outline_.change_text(sky_name(sky));
		}
	}

	void UIClientInfo::draw(float alpha) const
	{
		// 2026-12-21：与角色名片同款的半透明背板（TooltipBackdrop，程序描边），
		// 让 FPS/延迟/时间/天气不是悬在场景上的裸文字。
		{
			TooltipBackdrop backdrop;
			backdrop.draw(position_ + Point<int16_t>(-4, -3),
				static_cast<int16_t>(dimension.x() + 8),
				static_cast<int16_t>(dimension.y() + 6));
		}
		const weather::State& wst = weather::State::get();
		// 行1：FPS（左）+ 延迟（右，右缘对齐一个小地图宽）
		Point<int16_t> p1(position_.x(), line_y1_);
		fps_outline_.draw(DrawArgument(p1 + Point<int16_t>(1, 1), alpha));
		fps_label_.draw(DrawArgument(p1, alpha));
		const int16_t right_edge = position_.x() + 180;
		Point<int16_t> pr(right_edge, line_y1_);
		rtt_outline_.draw(DrawArgument(pr + Point<int16_t>(1, 1), alpha));
		rtt_label_.draw(DrawArgument(pr, alpha));

		// 行2：游戏时间 + 天气图标 + 天气文字（中间留间隔）
		Point<int16_t> p2(position_.x(), line_y2_);
		clock_label_.draw(DrawArgument(p2, alpha));
		const int16_t icon_x = position_.x() + 92;
		const int16_t icon_y = line_y2_ - 2;
		const int weather_idx = wst.has_state()
			? icon_index(wst.sky(), weather::Config::get().intensity(wst.sky()),
				wst.minute_of_day() >= 19 * 60 || wst.minute_of_day() < 6 * 60)
			: 0;
		if (icons_[weather_idx].is_valid())
		{
			const int16_t ih = icon_src_h_ > 0 ? 20 : 20;
			const int16_t iw = icon_src_w_ > 0
				? static_cast<int16_t>(ih * icon_src_w_ / icon_src_h_) : 20;
			icons_[weather_idx].draw(Point<int16_t>(icon_x, icon_y), iw, ih);
		}
		Point<int16_t> wt(icon_x + 24, line_y2_);
		weather_outline_.draw(DrawArgument(wt + Point<int16_t>(1, 1), alpha));
		weather_label_.draw(DrawArgument(wt, alpha));
	}

	Cursor::State UIClientInfo::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		(void)clicked;
		// 2026-12-21：整块信息板都可触发天气详情（此前只有天气文字那一小条热区，
		// 真机上鼠标很难精确落在里面，用户实测"根本看不到"）。
		const bool over = cursorpos.x() >= position_.x() - 4
			&& cursorpos.x() <= position_.x() + dimension.x() + 4
			&& cursorpos.y() >= position_.y() - 3
			&& cursorpos.y() <= position_.y() + dimension.y() + 3;
		// 2026-12-21：必须"只要悬停就每帧重挂"——UIStateGame::send_cursor 每帧入口
		// 先 clear_tooltip（:990），若只在 hover 状态变化那一帧 show_text，下一帧就被清，
		// 真机只看到一闪。与 2026-12-14 StatusTooltip 同范式（每帧重挂，不靠状态变化）。
		hover_weather_ = over;
		if (over)
		{
			// 2026-12-21：改用名片样式 tooltip（分区标题 + 标签/值两列），
			// 与角色状态汇总面板同款，而不是一整段纯文本。
			using Row = StatusSummary::Row;
			const weather::State& st = weather::State::get();
			const int lvl = weather::Config::get().intensity(last_sky_);
			std::vector<Row> rows;
			rows.push_back({ "天气系统", "", true });                    // 分区标题（黄）
			// 值列宽仅 ~100px（FRAME_WIDTH250 - PAD20 - LABEL_W130），
			// 中文一行约 8 字，超长会折行成"基址"般的碎行——全部压到 8 字内。
			rows.push_back({ "当前天空", sky_name(last_sky_), true });
			rows.push_back({ "强度档", lvl == 0 ? "轻" : (lvl == 2 ? "强" : "中"), true });
			rows.push_back({ "昼夜时刻", st.has_state() ? std::to_string(st.minute_of_day() / 60) + ":" +
				(std::to_string(st.minute_of_day() % 60).size() == 1 ? "0" : "") +
				std::to_string(st.minute_of_day() % 60) : "-", true });
			rows.push_back({ "主导风力", "风" + std::to_string(weather::Wind::get().force_level()), true });
			rows.push_back({ "天气来源", "服务端同步", true });
			rows.push_back({ "表现联动", "雨雪雷电草动", true });
			UI::get().show_status_rows(Tooltip::Parent::MINIMAP, rows);
		}
		return over ? Cursor::State::CANCLICK : Cursor::State::IDLE;
	}

	void UIClientInfo::remove_cursor()
	{
		if (hover_weather_)
		{
			hover_weather_ = false;
			UI::get().clear_tooltip(Tooltip::Parent::MINIMAP);
		}
	}
}
