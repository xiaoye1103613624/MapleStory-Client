//////////////////////////////////////////////////////////////////////////////////
// UIClientInfo — 小地图下方的客户端信息展示（2026-12-18）
//  行1：FPS（绿/黄/红分级） + 延迟（绿/黄/红；回环/未连接显示 --）
//  行2：游戏时间（与 UIBuffList 同格式） + 天气图标 + 天气文字
//  位置跟随小地图（MIN/NORMAL/MAX 三态尺寸不同），整体字号≈地图标题(A11M/B)。
//  天气项 hover 显示详细天气系统 tooltip（UI::show_text）。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"
#include "../../Graphics/LocalPngTexture.h"
#include "../../Graphics/Text.h"
#include "../../Weather/WeatherTypes.h"

#include <cstdint>

namespace ms
{
	class UIClientInfo : public UIElement
	{
	public:
		static constexpr Type TYPE = UIElement::Type::CLIENTINFO; // 独立分型，不抢 MINIMAP 槽
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = false;

		UIClientInfo();

		void draw(float alpha) const override;
		void update() override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void remove_cursor() override;
		UIElement::Type get_type() const override { return TYPE; }

	private:
		// 依据小地图当前位置/尺寸重排本窗位置与行 y。
		void relayout();
		static Color::Name perf_color(int value, int green, int yellow);
		static const char* sky_name(weather::Sky sky);

		LocalPngTexture icons_[24];
		int16_t icon_src_w_ = 0, icon_src_h_ = 0;

		Text fps_label_;
		Text fps_outline_;
		Text rtt_label_;
		Text rtt_outline_;
		Text clock_label_;
		Text weather_label_;
		Text weather_outline_;

		int last_fps_ = -1;
		int last_rtt_ = -1;       // -1 = 无网络数据（显示 --）
		int16_t last_minute_ = -1;
		int16_t last_date_ = 0;
		weather::Sky last_sky_ = weather::Sky::CLEAR;
		bool hover_weather_ = false;
		Point<int16_t> position_;
		int16_t line_y1_ = 0, line_y2_ = 0;
	};
}
