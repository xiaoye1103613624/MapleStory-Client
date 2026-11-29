//////////////////////////////////////////////////////////////////////////////////
// UIAnvilDialog.cpp — 见 .h。
//////////////////////////////////////////////////////////////////////////////////
#include "UIAnvilDialog.h"

#include "../UI.h"
#include "../Components/AreaButton.h"
#include "../../Net/Packets/FusionAnvilPackets.h"
#include "../../Graphics/Geometry.h"
#include "../../MapleStory.h"   // LOG：开窗里程碑（上线级 INFO）

namespace ms
{
	UIAnvilDialog::UIAnvilDialog()
		: info(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 24);
		layout_policy = LayoutPolicy::SavedPosClamped;
		// A1 整改：CN_50100 实为「192 魔女森林抽奖窗」底图（orange-wz 实测 803×713），
		// 本窗无 Anvil 专属底图（UIWindow.img search 命中 0）；加载它会串入
		// 黑花纹边框/女立绘/「发现了神秘的魔文森林」烧字，故改纯色自绘底。
		window_bg = ColorBox(WIN_W, WIN_H, Color::Name::MINESHAFT, 0.95f);
		title_bar = ColorBox(WIN_W, TITLE_H, Color::Name::DARKGREY, 1.0f);

		refresh();

		buttons[BtClose] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 24, 4), Point<int16_t>(20, 18));
		buttons[BtSkinDec] = std::make_unique<AreaButton>(Point<int16_t>(100, 50), Point<int16_t>(24, 20));
		buttons[BtSkinInc] = std::make_unique<AreaButton>(Point<int16_t>(128, 50), Point<int16_t>(24, 20));
		buttons[BtBaseDec] = std::make_unique<AreaButton>(Point<int16_t>(100, 78), Point<int16_t>(24, 20));
		buttons[BtBaseInc] = std::make_unique<AreaButton>(Point<int16_t>(128, 78), Point<int16_t>(24, 20));
		buttons[BtApply] = std::make_unique<AreaButton>(Point<int16_t>(180, 64), Point<int16_t>(70, 24));

		// 首次打开且未拖动过则按视口居中；用户手动摆位后不再干预。
		center_if_position_unset(dimension);
		LOG(LOG_INFO, "[AnvilDialog] opened; self-drawn bg " << WIN_W << "x" << WIN_H
			<< "; CN_50100 removed");
	}

	void UIAnvilDialog::refresh()
	{
		info.change_text(u8"融合外观：skin(被牺牲)槽=" + std::to_string(skin_slot)
			+ u8"  base(保留)槽=" + std::to_string(base_slot)
			+ u8"\n用 ◀ ▶ 调整槽位（装备 wire 负值），需先放入 anvil 道具 5900000");
	}

	void UIAnvilDialog::draw(float inter) const
	{
		UIDragElement<PosANVILDIALOG>::draw(inter);
		// 自绘深色底板 + 标题条替代被移除的 CN_50100 美术，避免串窗烧字。
		window_bg.draw(DrawArgument(position));
		title_bar.draw(DrawArgument(position));
		info.draw(position + Point<int16_t>(10, 26));
	}

	void UIAnvilDialog::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed) return;
		if (escape) deactivate();
	}

	Button::State UIAnvilDialog::button_pressed(uint16_t id)
	{
		switch (id)
		{
			case BtClose: deactivate(); break;
			case BtSkinDec: skin_slot -= 1; refresh(); break;
			case BtSkinInc: skin_slot += 1; refresh(); break;
			case BtBaseDec: base_slot -= 1; refresh(); break;
			case BtBaseInc: base_slot += 1; refresh(); break;
			case BtApply:
				FusionAnvilPacket(0, skin_slot, base_slot).dispatch();
				break;
			default: return Button::State::DISABLED;
		}
		return Button::State::NORMAL;
	}

	UIElement::Type UIAnvilDialog::get_type() const { return TYPE; }
}
