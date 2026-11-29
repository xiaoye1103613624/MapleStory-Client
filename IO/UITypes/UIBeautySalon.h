//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon — 美容院造型槽窗（3 tab × 6 槽）。数据源 BeautyState（0x174 DATA）。
// 纯文本列表 + AreaButton，无 avatar 预览（预览为后续增强）；功能：保存/应用/删除/解锁。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Geometry.h"   // ColorBox：自绘底板/标题条
#include "../../Graphics/Text.h"
#include "../../Util/BeautyState.h"

#include <vector>

namespace ms
{
	class UIBeautySalon : public UIDragElement<PosBEAUTYSALON>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::BEAUTYSALON;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIBeautySalon();

		void draw(float inter) const override;
		void update() override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		Button::State button_pressed(uint16_t buttonid) override;
		UIElement::Type get_type() const override;

	private:
		enum Buttons : uint16_t
		{
			BtClose = 1,
			BtTab0 = 10, BtTab1, BtTab2,
			BtRequest = 20,
			BtUnlock = 21,
			BtSave = 100,    // + slot
			BtApply = 200,   // + slot
			BtDelete = 300   // + slot
		};

		static constexpr int16_t WIN_W = 380;
		static constexpr int16_t WIN_H = 320;
		static constexpr int16_t TITLE_H = 24;   // 标题条高度，与 dragarea 一致
		static constexpr int16_t ROW_H = 26;
		static constexpr int16_t ROW_Y0 = 60;

		int32_t tab = 0;
		void rebuild();
		// A1：CN_50100 是魔女森林底图，本窗专用资源缺失，改自绘深色底避免串窗。
		ColorBox window_bg;   // MINESHAFT 0.95f 底板
		ColorBox title_bar;   // DARKGREY 标题条
		mutable std::vector<Text> row_texts;
		Text title;
		Text info;
	};
}
