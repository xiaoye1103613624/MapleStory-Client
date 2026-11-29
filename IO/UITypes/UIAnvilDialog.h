//////////////////////////////////////////////////////////////////////////////////
// UIAnvilDialog — 融合外观窗。左槽 skin（被牺牲）/右槽 base（保留），
// 槽位用有符号字节表示（冒险岛装备 wire：负=装备槽）。选好后发 FusionAnvilPacket。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Geometry.h"   // ColorBox：自绘底板/标题条
#include "../../Graphics/Text.h"

namespace ms
{
	class UIAnvilDialog : public UIDragElement<PosANVILDIALOG>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::ANVILDIALOG;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIAnvilDialog();

		void draw(float inter) const override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		Button::State button_pressed(uint16_t buttonid) override;
		UIElement::Type get_type() const override;

	private:
		enum Buttons : uint16_t
		{
			BtClose = 1,
			BtSkinDec, BtSkinInc,
			BtBaseDec, BtBaseInc,
			BtApply
		};

		static constexpr int16_t WIN_W = 300;
		static constexpr int16_t WIN_H = 130;
		static constexpr int16_t TITLE_H = 24;   // 标题条高度，与 dragarea 一致

		int16_t skin_slot = -5;
		int16_t base_slot = -11;
		// A1：CN_50100 是魔女森林底图，本窗专用资源缺失，改自绘深色底避免串窗。
		ColorBox window_bg;   // MINESHAFT 0.95f 底板
		ColorBox title_bar;   // DARKGREY 标题条
		mutable Text info;
		void refresh();
	};
}
