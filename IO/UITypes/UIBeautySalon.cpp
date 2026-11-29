//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon.cpp — 见 .h。
//////////////////////////////////////////////////////////////////////////////////
#include "UIBeautySalon.h"

#include "../UI.h"
#include "../Components/AreaButton.h"
#include "../../Net/Packets/BeautyPackets.h"
#include "../../Graphics/Geometry.h"
#include "../../MapleStory.h"   // LOG：开窗里程碑（上线级 INFO）

namespace ms
{
	UIBeautySalon::UIBeautySalon()
		: title(Text::Font::A13M, Text::Alignment::LEFT, Color::Name::YELLOW, u8"美容院"),
		  info(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 24);
		layout_policy = LayoutPolicy::SavedPosClamped;
		// A1 整改：CN_50100 实为「192 魔女森林抽奖窗」底图（orange-wz 实测 803×713），
		// 本窗在 UIWindow.img 中无任何 Beauty 专属底图（search 命中 0）。
		// 继续加载会把黑花纹边框/女立绘/「发现了神秘的魔文森林」烧字串进美容院，
		// 故移除 WZ 底图加载，改为纯色自绘底板 + 标题条，保证内容文字可读。
		window_bg = ColorBox(WIN_W, WIN_H, Color::Name::MINESHAFT, 0.95f);
		title_bar = ColorBox(WIN_W, TITLE_H, Color::Name::DARKGREY, 1.0f);

		BeautyRequestPacket().dispatch();
		rebuild();

		// 首次打开且未拖动过则按视口居中；用户手动摆位后不再干预。
		center_if_position_unset(dimension);
		LOG(LOG_INFO, "[BeautySalon] opened; self-drawn bg " << WIN_W << "x" << WIN_H
			<< "; CN_50100 removed, centered=" << dimension.x() << "x" << dimension.y());
	}

	void UIBeautySalon::rebuild()
	{
		buttons.clear();
		row_texts.clear();
		buttons[BtClose] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 24, 4), Point<int16_t>(20, 18));
		buttons[BtTab0] = std::make_unique<AreaButton>(Point<int16_t>(8, 26), Point<int16_t>(60, 20));
		buttons[BtTab1] = std::make_unique<AreaButton>(Point<int16_t>(72, 26), Point<int16_t>(60, 20));
		buttons[BtTab2] = std::make_unique<AreaButton>(Point<int16_t>(136, 26), Point<int16_t>(60, 20));
		buttons[BtRequest] = std::make_unique<AreaButton>(Point<int16_t>(210, 26), Point<int16_t>(60, 20));
		buttons[BtUnlock] = std::make_unique<AreaButton>(Point<int16_t>(274, 26), Point<int16_t>(80, 20));

		const char* tabs[3] = { u8"发型", u8"脸型", u8"肤色" };
		info.change_text(std::string(tabs[tab]) + u8"  解锁:" + std::to_string(BeautyState::unlocked()));
		for (int i = 0; i < 6; ++i)
		{
			const BeautyState::Slot s = BeautyState::slot(tab, i);
			const bool locked = i >= BeautyState::unlocked();
			std::string label = std::to_string(i + 1) + ": "
				+ (locked ? u8"[未解锁]" : (s.saved ? std::to_string(s.id) : u8"[空]"));
			row_texts.push_back(Text(Text::Font::A11M, Text::Alignment::LEFT,
				Color::Name::WHITE, label));
			const int16_t y = static_cast<int16_t>(ROW_Y0 + i * ROW_H);
			buttons[static_cast<uint16_t>(BtSave + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(110, y), Point<int16_t>(50, 20));
			buttons[static_cast<uint16_t>(BtApply + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(164, y), Point<int16_t>(50, 20));
			buttons[static_cast<uint16_t>(BtDelete + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(218, y), Point<int16_t>(50, 20));
		}
	}

	void UIBeautySalon::draw(float inter) const
	{
		UIDragElement<PosBEAUTYSALON>::draw(inter);
		// 自绘深色底板 + 标题条替代被移除的 CN_50100 美术，避免串窗烧字。
		window_bg.draw(DrawArgument(position));
		title_bar.draw(DrawArgument(position));
		title.draw(position + Point<int16_t>(8, 4));
		info.draw(position + Point<int16_t>(8, 28));
		for (size_t i = 0; i < row_texts.size(); ++i)
			row_texts[i].draw(position + Point<int16_t>(8, static_cast<int16_t>(ROW_Y0 + i * ROW_H)));
	}

	void UIBeautySalon::update()
	{
		UIDragElement<PosBEAUTYSALON>::update();
		// 数据到达后（首次或切换）刷新列表
		static bool last_data = false;
		if (BeautyState::has_data() != last_data)
		{
			last_data = BeautyState::has_data();
			rebuild();
		}
	}

	void UIBeautySalon::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed) return;
		if (escape) deactivate();
	}

	Button::State UIBeautySalon::button_pressed(uint16_t id)
	{
		if (id == BtClose) { deactivate(); return Button::State::NORMAL; }
		if (id >= BtTab0 && id <= BtTab2) { tab = id - BtTab0; rebuild(); return Button::State::NORMAL; }
		if (id == BtRequest) { BeautyRequestPacket().dispatch(); return Button::State::NORMAL; }
		if (id == BtUnlock) { BeautyUnlockPacket(0).dispatch(); return Button::State::NORMAL; }
		if (id >= BtSave && id < BtSave + 6) { BeautySavePacket(id - BtSave, tab).dispatch(); return Button::State::NORMAL; }
		if (id >= BtApply && id < BtApply + 6) { BeautyApplyPacket(id - BtApply, tab).dispatch(); return Button::State::NORMAL; }
		if (id >= BtDelete && id < BtDelete + 6) { BeautyDeletePacket(id - BtDelete, tab).dispatch(); return Button::State::NORMAL; }
		return Button::State::DISABLED;
	}

	UIElement::Type UIBeautySalon::get_type() const { return TYPE; }
}
