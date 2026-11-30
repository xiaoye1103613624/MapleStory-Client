//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon.cpp — 见 .h。2026-11-30 接原生 New.img/beautyRoom 全套精灵。
//////////////////////////////////////////////////////////////////////////////////
#include "UIBeautySalon.h"

#include "../UI.h"
#include "../../Gameplay/Stage.h"
#include "../Components/AreaButton.h"
#include "../../Net/Packets/BeautyPackets.h"
#include "../../MapleStory.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		// 参考端页签文案（造型/整容/发型），仅显示；协议 tab 索引 0/1/2 不变。
		const char* TAB_LABEL[3] = { u8"造型", u8"整容", u8"发型" };
		// tab:Tab 的原生节点索引是 0/1/3（无 2）。
		const int TAB_NODE[3] = { 0, 1, 3 };
	}

	UIBeautySalon::UIBeautySalon()
		: info(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 19);
		layout_policy = LayoutPolicy::SavedPosClamped;

#ifdef USE_NX
		// 2026-11-30：接原生资源。旧实现误删的 CN_50100 是魔女森林抽奖窗（错图），
		// 正确资源一直在 live Data/UI/New.img/beautyRoom，此前从未加载。
		nl::node br = nl::nx::UI["New.img"]["beautyRoom"];
		if (br)
		{
			backgrnd = Texture(br["backgrnd"]);
			slotNormal = Texture(br["Slot"]["layer:slot"]);
			slotLocked = Texture(br["Slot"]["layer:unavailableSlot"]);
			closeBtn = Texture(br["BtClose"]["normal"]["0"]);
			deleteBtn = Texture(br["Slot"]["button:Delete"]["normal"]["0"]);
			nl::node tabs = br["tab:Tab"];
			const char* applyNames[3] = { "button:ApplyHair", "button:ApplyFace", "button:ApplySkin" };
			const char* saveNames[3] = { "button:SaveHair", "button:SaveFace", "button:SaveSkin" };
			const char* prevNames[3] = { "enableHM", "enableFM", "enableSM" };
			for (int i = 0; i < 3; ++i)
			{
				const std::string tn = std::to_string(TAB_NODE[i]);
				tabNormal[i] = Texture(tabs["normal"][tn]);
				tabSelected[i] = Texture(tabs["selected"][tn]);
				applyBtn[i] = Texture(br["Slot"][applyNames[i]]["normal"]["0"]);
				saveBtn[i] = Texture(br["Slot"][saveNames[i]]["normal"]["0"]);
				applyBtnDisabled[i] = Texture(br["Slot"][applyNames[i]]["disabled"]["0"]);
				saveBtnDisabled[i] = Texture(br["Slot"][saveNames[i]]["disabled"]["0"]);
				previewFrame[i] = Texture(br["Slot"][prevNames[i]]);
			}
			has_native = backgrnd.is_valid();
		}
#endif
		if (!has_native)
			LOG(LOG_WARN, "[BeautySalon] New.img/beautyRoom missing; native UI unavailable");

		// 角色头像预览：复制玩家 look（与 UICashShop:330 同款）。
		avatar_look = Stage::get().get_player().get_look();
		avatar_look.set_direction(false);
		has_avatar_look = true;

		BeautyRequestPacket().dispatch();
		rebuild();
		center_if_position_unset(dimension);
		LOG(LOG_INFO, "[BeautySalon] opened; native_ui=" << has_native);
	}

	void UIBeautySalon::rebuild()
	{
		buttons.clear();
		row_texts.clear();
		row_pos.clear();
		// 关闭按钮：原生 13×13，放右上角。
		buttons[BtClose] = std::make_unique<AreaButton>(
			Point<int16_t>(WIN_W - 20, 3), Point<int16_t>(16, 16));
		// 三个页签：43×19，横排。
		for (int i = 0; i < 3; ++i)
			buttons[static_cast<uint16_t>(BtTab0 + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(TAB_X0 + i * 44, TAB_Y), Point<int16_t>(43, 19));
		buttons[BtRequest] = std::make_unique<AreaButton>(
			Point<int16_t>(WIN_W - 90, 3), Point<int16_t>(60, 16));
		buttons[BtUnlock] = std::make_unique<AreaButton>(
			Point<int16_t>(WIN_W - 155, 3), Point<int16_t>(60, 16));

		info.change_text(std::string(TAB_LABEL[tab]) + u8"  解锁:" + std::to_string(BeautyState::unlocked()));
		for (int i = 0; i < 6; ++i)
		{
			const int col = i % 3;
			const int row = i / 3;
			const int16_t sx = static_cast<int16_t>(SLOT_X0 + col * SLOT_GAP_X);
			const int16_t sy = static_cast<int16_t>(SLOT_Y0 + row * SLOT_GAP_Y);
			const BeautyState::Slot s = BeautyState::slot(tab, i);
			const bool locked = i >= BeautyState::unlocked();
			if (!locked && s.saved)
			{
				// 槽位内显示 id 文本（头像预览需 CharLook 集成，本轮以 id 占位）。
				row_texts.push_back(Text(Text::Font::A11M, Text::Alignment::CENTER,
					Color::Name::WHITE, std::to_string(s.id)));
				row_pos.push_back(Point<int16_t>(sx + SLOT_W / 2, sy + SLOT_H / 2));
			}
			// 每槽三个操作按钮：应用 / 保存 / 删除（95×24 / 95×24 / 15×16），放在槽位底部。
			buttons[static_cast<uint16_t>(BtApply + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(sx + 8, sy + SLOT_H - 52), Point<int16_t>(95, 24));
			buttons[static_cast<uint16_t>(BtSave + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(sx + 8, sy + SLOT_H - 26), Point<int16_t>(95, 24));
			buttons[static_cast<uint16_t>(BtDelete + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(sx + SLOT_W - 20, sy + 4), Point<int16_t>(16, 16));
		}
	}

	void UIBeautySalon::draw(float inter) const
	{
		UIDragElement<PosBEAUTYSALON>::draw(inter);
		if (!has_native)
			return;

		backgrnd.draw(DrawArgument(position));
		// 页签：选中/普通态。
		for (int i = 0; i < 3; ++i)
		{
			const Texture& t = (i == tab) ? tabSelected[i] : tabNormal[i];
			if (t.is_valid())
				t.draw(DrawArgument(position + Point<int16_t>(TAB_X0 + i * 44, TAB_Y)));
		}
		// 3×2 槽位：已解锁画 slot + 预览框，未解锁画锁头格。
		for (int i = 0; i < 6; ++i)
		{
			const int col = i % 3;
			const int row = i / 3;
			const Point<int16_t> sp = position + Point<int16_t>(
				SLOT_X0 + col * SLOT_GAP_X, SLOT_Y0 + row * SLOT_GAP_Y);
			const bool locked = i >= BeautyState::unlocked();
			(locked ? slotLocked : slotNormal).draw(DrawArgument(sp));
			if (!locked && previewFrame[tab].is_valid())
				previewFrame[tab].draw(DrawArgument(sp + Point<int16_t>(30, 12)));
			// 2026-11-30：第一解锁格画玩家角色头像预览（参考端「占位和预览」）。
			if (!locked && i == 0 && has_avatar_look)
			{
				// 朝向在构造期设好；draw 为 const，不在此改状态。
				avatar_look.draw(DrawArgument(sp + Point<int16_t>(SLOT_W / 2, SLOT_H - 40)), inter);
			}
			// 应用/保存/删除按钮始终显示；未解锁格用 disabled 态（参考端 UI 完整）。
			const Texture& apply_tex = locked ? applyBtnDisabled[tab] : applyBtn[tab];
			const Texture& save_tex = locked ? saveBtnDisabled[tab] : saveBtn[tab];
			if (apply_tex.is_valid())
				apply_tex.draw(DrawArgument(sp + Point<int16_t>(8, SLOT_H - 52)));
			if (save_tex.is_valid())
				save_tex.draw(DrawArgument(sp + Point<int16_t>(8, SLOT_H - 26)));
			if (deleteBtn.is_valid())
				deleteBtn.draw(DrawArgument(sp + Point<int16_t>(SLOT_W - 20, 4)));
		}
		for (size_t i = 0; i < row_texts.size(); ++i)
			row_texts[i].draw(position + row_pos[i]);
		if (closeBtn.is_valid())
			closeBtn.draw(DrawArgument(position + Point<int16_t>(WIN_W - 20, 3)));
		info.draw(position + Point<int16_t>(TAB_X0, 3));
	}

	void UIBeautySalon::update()
	{
		UIDragElement<PosBEAUTYSALON>::update();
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
		if (id == BtUnlock) { BeautyUnlockPacket(tab).dispatch(); return Button::State::NORMAL; }
		if (id >= BtSave && id < BtSave + 6) { BeautySavePacket(id - BtSave, tab).dispatch(); return Button::State::NORMAL; }
		if (id >= BtApply && id < BtApply + 6) { BeautyApplyPacket(id - BtApply, tab).dispatch(); return Button::State::NORMAL; }
		if (id >= BtDelete && id < BtDelete + 6) { BeautyDeletePacket(id - BtDelete, tab).dispatch(); return Button::State::NORMAL; }
		return Button::State::DISABLED;
	}

	UIElement::Type UIBeautySalon::get_type() const { return TYPE; }
}
