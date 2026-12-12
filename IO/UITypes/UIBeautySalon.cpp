//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon.cpp — 见 .h。2026-12-11 方案A：60槽/一屏15/滚动/全身预览。
//////////////////////////////////////////////////////////////////////////////////
#include "UIBeautySalon.h"

#include "../UI.h"
#include "../../Gameplay/Stage.h"
#include "../../Character/Player.h"
#include "../../Character/Inventory/Inventory.h"
#include "../Components/AreaButton.h"
#include "../../Net/Packets/BeautyPackets.h"
#include "../../Audio/Audio.h"
#include "../../MapleStory.h"

#include <algorithm>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		const char* TAB_LABEL[3] = { u8"发型", u8"脸型", u8"皮肤" };
		const int TAB_NODE[3] = { 0, 1, 3 };
		const char* STATE_NODE[4] = { "normal", "disabled", "mouseOver", "pressed" };

		std::string eqp_name(int32_t tab, int32_t id)
		{
#ifdef USE_NX
			if (id > 0 && (tab == 0 || tab == 1))
			{
				const char* folder = (tab == 0) ? "Hair" : "Face";
				nl::node n = nl::nx::String["Eqp.img"]["Eqp"][folder][std::to_string(id)]["name"];
				if (n) { const std::string s = n.get_string(); if (!s.empty()) return s; }
			}
#else
			(void)tab; (void)id;
#endif
			return std::string();
		}

		Text fitted_name(const std::string& name, int16_t maxw)
		{
			static const Text::Font FONTS[2] = { Text::Font::A12M, Text::Font::A11M };
			for (int k = 0; k < 2; ++k)
			{
				Text t(FONTS[k], Text::Alignment::CENTER, Color::Name::WHITE, name);
				if (t.width() <= maxw) return t;
				std::string s = name;
				while (!s.empty())
				{
					s.pop_back();
					t.change_text(s + u8"…");
					if (t.width() <= maxw) return t;
				}
				return t;
			}
			return Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, name);
		}
	}

	UIBeautySalon::UIBeautySalon()
		: info(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
		, previewSizeText(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::WHITE, "120x120")
		, slider(Slider::NORMAL_JUDGEGRAY, Range<int16_t>(GRID_Y0 + 4, GRID_Y0 + ROWS * SLOT_GAP_Y - SLOT_GAP_Y + SLOT_H - 4),
			WIN_W - 22, 1, 1, [this](bool up) { on_slider_moved(up); })
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 19);
		layout_policy = LayoutPolicy::SavedPosClamped;

#ifdef USE_NX
		// 2026-12-12：恢复原生 beautyRoom 组件（从覆盖前备份导出为独立 beautyNative.img）。
		// 全部为原生贴图：黑金属窗框+金字标题、银灰槽位卡、金色tab、青蓝保存/黄绿应用按钮、Q版占位、灰锁。
		nl::node br = nl::nx::UI["beautyNative.img"]["beautyRoom"];
		if (br)
		{
			backgrnd = Texture(br["backgrnd"]);
			slotNormal = Texture(br["Slot"]["layer:slot"]);
			slotLocked = Texture(br["Slot"]["disableSlot"]);
			closeBtn = Texture(br["BtClose"]["normal"]["0"]);
			// BtClose 原生四态：normal/pressed/disabled/mouseOver（索引对齐 STATE_NODE）
			for (int s = 0; s < 4; ++s)
				closeBtnStates4[s] = Texture(br["BtClose"][STATE_NODE[s]]["0"]);
			nl::node tabs = br["tab:Tab"];
			const char* prevEnable[3] = { "enableHM", "enableFM", "enableSM" };
			const char* prevDisable[3] = { "disableHM", "disableFM", "disableSM" };
			const char* applyNames[3] = { "button:ApplyHair", "button:ApplyFace", "button:ApplySkin" };
			const char* saveNames[3] = { "button:SaveHair", "button:SaveFace", "button:SaveSkin" };
			for (int i = 0; i < 3; ++i)
			{
				const std::string tn = std::to_string(TAB_NODE[i]);
				tabNormal[i] = Texture(tabs["normal"][tn]);
				tabSelected[i] = Texture(tabs["selected"][tn]);
				previewEnable[i] = Texture(br["Slot"][prevEnable[i]]);
				previewDisable[i] = Texture(br["Slot"][prevDisable[i]]);
				// 保存/应用四态（原生 95×24）
				for (int s = 0; s < 4; ++s)
				{
					saveBtnStates[i][s] = Texture(br["Slot"][saveNames[i]][STATE_NODE[s]]["0"]);
					applyBtnStates[i][s] = Texture(br["Slot"][applyNames[i]][STATE_NODE[s]]["0"]);
				}
			}
			deleteBtn = Texture(br["Slot"]["button:Delete"]["normal"]["0"]);
			for (int s = 0; s < 4; ++s)
				deleteBtnStates[s] = Texture(br["Slot"]["button:Delete"][STATE_NODE[s]]["0"]);
			has_native = backgrnd.is_valid();
		}
#endif
		if (!has_native)
			LOG(LOG_WARN, "[BeautySalon] native beautyRoom sprites unavailable");

		last_look_hash = look_hash();
		try { last_map_id = Stage::get().get_mapid(); } catch (...) { last_map_id = -1; }
		slider.setrows(1, std::max<int16_t>(1, max_scroll_row() + 1));
		rebuild_avatars();
		BeautyRequestPacket().dispatch();
		rebuild();
		center_if_position_unset(dimension);
		LOG(LOG_INFO, "[BeautySalon] opened capacity=" << BeautyState::capacity());
	}

	int32_t UIBeautySalon::max_scroll_row() const
	{
		const int32_t cap = BeautyState::capacity();
		const int32_t total_rows = (cap + COLS - 1) / COLS;
		return std::max(0, total_rows - ROWS);
	}

	int32_t UIBeautySalon::slot_at(int32_t pageIndex) const
	{
		return scroll_row * COLS + pageIndex;
	}

	void UIBeautySalon::on_slider_moved(bool upwards)
	{
		const int32_t next = std::clamp(scroll_row + (upwards ? -1 : 1), 0, max_scroll_row());
		if (next != scroll_row) { scroll_row = next; rebuild_avatars(); rebuild(); }
	}

	Point<int16_t> UIBeautySalon::slot_origin(int pageIndex) const
	{
		const int col = pageIndex % COLS;
		const int row = pageIndex / COLS;
		return Point<int16_t>(GRID_X0 + col * (SLOT_W + SLOT_GAP_X), GRID_Y0 + row * SLOT_GAP_Y);
	}

	uint64_t UIBeautySalon::look_hash() const
	{
		uint64_t h = 1469598103934665603ull;
		auto mix = [&h](uint64_t v) { h ^= v; h *= 1099511628211ull; };
		try
		{
			const CharLook& pl = Stage::get().get_player().get_look();
			mix(reinterpret_cast<uintptr_t>(pl.get_hair()));
			mix(reinterpret_cast<uintptr_t>(pl.get_face()));
			mix(reinterpret_cast<uintptr_t>(pl.get_body()));
			mix(static_cast<uint64_t>(pl.get_equips().get_equip(EquipSlot::Id::HAT)));
		}
		catch (...) { }
		return h;
	}

	void UIBeautySalon::rebuild_avatars()
	{
		for (int p = 0; p < PAGE_SLOTS; ++p)
		{
			avatar_valid[p] = false;
			const int gi = slot_at(p);
			if (gi >= BeautyState::capacity()) continue;
			const BeautyState::Slot s = BeautyState::slot(tab, gi);
			if (s.id <= 0) continue;   // 未保存槽沿用占位素材，不渲染 avatar
			try
			{
				const CharLook& pl = Stage::get().get_player().get_look();
				if (!pl.get_hair() || !pl.get_face() || !pl.get_body()) continue;
				avatars[p] = pl;
			}
			catch (...) { continue; }
			avatars[p].set_direction(false);
			avatars[p].set_stance(Stance::Id::STAND1);
			avatars[p].set_action("stand");
			if (tab == 0) { avatars[p].set_hair(s.id); avatars[p].remove_equip(EquipSlot::Id::HAT); avatars[p].remove_equip(EquipSlot::Id::EYEACC); }
			else if (tab == 1) { avatars[p].set_face(s.id); avatars[p].remove_equip(EquipSlot::Id::HAT); avatars[p].remove_equip(EquipSlot::Id::EYEACC); }
			else { avatars[p].set_body(s.id); }
			avatar_valid[p] = true;
		}
		last_look_hash = look_hash();
	}

	void UIBeautySalon::refresh_names()
	{
		for (int p = 0; p < PAGE_SLOTS; ++p)
		{
			slot_names[p] = Text();
			if (tab == 2) continue;
			const int gi = slot_at(p);
			if (gi >= BeautyState::capacity()) continue;
			const BeautyState::Slot s = BeautyState::slot(tab, gi);
			if (!s.saved || s.id <= 0) continue;
			const std::string name = eqp_name(tab, s.id);
			if (name.empty()) continue;
			const Point<int16_t> sp = slot_origin(p);
			slot_name_pos[p] = Point<int16_t>(sp.x() + SLOT_W / 2, sp.y() + SLOT_H - 26);
			slot_names[p] = fitted_name(name, SLOT_W - 12);
		}
	}

	void UIBeautySalon::rebuild()
	{
		buttons.clear();
		row_texts.clear();
		row_pos.clear();

		buttons[BtClose] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 20, 3), Point<int16_t>(16, 16));
		for (int i = 0; i < 3; ++i)
			buttons[static_cast<uint16_t>(BtTab0 + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(TAB_X0 + i * (TAB_W + 4), TAB_Y), Point<int16_t>(TAB_W, TAB_H));
		buttons[BtRequest] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 90, 3), Point<int16_t>(60, 16));
		buttons[BtUnlock] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 155, 3), Point<int16_t>(60, 16));

		info.change_text(std::string(TAB_LABEL[tab]) + u8"  解锁:"
			+ std::to_string(BeautyState::unlocked()) + u8"/" + std::to_string(BeautyState::capacity()));

		for (int p = 0; p < PAGE_SLOTS; ++p)
		{
			const int gi = slot_at(p);
			if (gi >= BeautyState::capacity()) continue;
			const BeautyState::Slot s = BeautyState::slot(tab, gi);
			const bool locked = gi >= BeautyState::unlocked();
			const Point<int16_t> sp = slot_origin(p);
			const Point<int16_t> btnpos(sp.x() + (SLOT_W - BTN_W) / 2, sp.y() + SLOT_H - BTN_H - 4);
			auto mainbtn = std::make_unique<AreaButton>(btnpos, Point<int16_t>(BTN_W, BTN_H));
			mainbtn->set_active(!locked);
			buttons[static_cast<uint16_t>(BtMain + p)] = std::move(mainbtn);
			if (s.saved && !locked)
				buttons[static_cast<uint16_t>(BtDelete + p)] = std::make_unique<AreaButton>(
					Point<int16_t>(sp.x() + SLOT_W - DEL_BTN_W - 4, sp.y() + 4), Point<int16_t>(DEL_BTN_W, DEL_BTN_H));
		}

		if (confirm_delete)
		{
			buttons[BtConfirmYes] = std::make_unique<AreaButton>(Point<int16_t>(190, 240), Point<int16_t>(80, 28));
			buttons[BtConfirmNo] = std::make_unique<AreaButton>(Point<int16_t>(330, 240), Point<int16_t>(80, 28));
		}
		refresh_names();
	}

	void UIBeautySalon::draw(float inter) const
	{
		UIDragElement<PosBEAUTYSALON>::draw(inter);
		if (!has_native) return;

		// 原生窗框整图拉伸到 600×500（金字标题/金属边框保留，内容区同步变大）
		backgrnd.draw(DrawArgument(position, Point<int16_t>(WIN_W, WIN_H)));
		for (int i = 0; i < 3; ++i)
		{
			const Texture& t = (i == tab) ? tabSelected[i] : tabNormal[i];
			if (t.is_valid()) t.draw(DrawArgument(position + Point<int16_t>(TAB_X0 + i * (TAB_W + 4), TAB_Y)));
		}
		if (!BeautyState::has_data())
		{
			if (closeBtnStates4[0].is_valid()) closeBtnStates4[0].draw(DrawArgument(position + Point<int16_t>(WIN_W - 20, 3)));
			info.draw(position + Point<int16_t>(TAB_X0, 3));
			previewSizeText.draw(position + Point<int16_t>(WIN_W - 96, 3));
			return;
		}

		for (int p = 0; p < PAGE_SLOTS; ++p)
		{
			const int gi = slot_at(p);
			if (gi >= BeautyState::capacity()) continue;
			const Point<int16_t> sp = position + slot_origin(p);
			const bool locked = gi >= BeautyState::unlocked();
			const BeautyState::Slot s = BeautyState::slot(tab, gi);
			// 原生槽卡 121×153 拉伸到 108×120，避免与相邻槽重叠（列距112/行距128 均留间隔）
			(locked ? slotLocked : slotNormal).draw(DrawArgument(sp, Point<int16_t>(SLOT_W, SLOT_H)));
			if (!s.saved && !locked && previewEnable[tab].is_valid())
				previewEnable[tab].draw(DrawArgument(sp + Point<int16_t>(SLOT_W / 2 - 30, 8)));
			if (!locked && avatar_valid[p])
				avatars[p].draw(DrawArgument(sp + Point<int16_t>(SLOT_W / 2, SLOT_H - 12)), inter);
			if (s.saved && !slot_names[p].get_text().empty()) slot_names[p].draw(slot_name_pos[p] + position);

			// 原生保存/应用按钮四态：STATE_NODE 索引 normal/disabled/mouseOver/pressed
			const Button::State bst = locked ? Button::State::DISABLED
				: (buttons.count(static_cast<uint16_t>(BtMain + p)) ? buttons.at(static_cast<uint16_t>(BtMain + p))->get_state() : Button::State::NORMAL);
			const int si = (bst == Button::State::DISABLED) ? 1
				: (bst == Button::State::MOUSEOVER) ? 2
				: (bst == Button::State::PRESSED) ? 3 : 0;
			const Texture& mainTex = s.saved ? applyBtnStates[tab][si] : saveBtnStates[tab][si];
			// 2026-12-12 修双重position：sp 已含 position（:275），按钮用局部 slot_origin 再叠 position。
			const Point<int16_t> so = slot_origin(p);
			const Point<int16_t> btnpos(position.x() + so.x() + (SLOT_W - BTN_W) / 2,
				position.y() + so.y() + SLOT_H - BTN_H - 4);
			if (mainTex.is_valid())
				mainTex.draw(DrawArgument(btnpos, Point<int16_t>(BTN_W, BTN_H)));
			if (s.saved && !locked && deleteBtnStates[0].is_valid())
				deleteBtnStates[0].draw(DrawArgument(
					Point<int16_t>(sp.x() + SLOT_W - DEL_BTN_W - 4, sp.y() + 4),
					Point<int16_t>(DEL_BTN_W, DEL_BTN_H)));
		}

		slider.draw(position);
		{
			const Button::State cs = buttons.count(BtClose) ? buttons.at(BtClose)->get_state() : Button::State::NORMAL;
			const int ci = (cs == Button::State::PRESSED) ? 1 : (cs == Button::State::DISABLED) ? 2 : 0;
			if (closeBtnStates4[ci].is_valid())
				closeBtnStates4[ci].draw(DrawArgument(position + Point<int16_t>(WIN_W - 20, 3)));
		}
		info.draw(position + Point<int16_t>(TAB_X0, 3));
		previewSizeText.draw(position + Point<int16_t>(WIN_W - 96, 3));

		if (confirm_delete)
		{
			ColorBox shade(WIN_W - 40, 90, Color::Name::BLACK, 0.82f);
			shade.draw(DrawArgument(position + Point<int16_t>(20, 240)));
			Text q(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, u8"确定要删除这个造型吗？");
			q.draw(position + Point<int16_t>(WIN_W / 2, 258));
			Text yes(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::YELLOW, u8"确认");
			Text no(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, u8"取消");
			yes.draw(position + Point<int16_t>(230, 292));
			no.draw(position + Point<int16_t>(370, 292));
		}
	}

	void UIBeautySalon::update()
	{
		UIDragElement<PosBEAUTYSALON>::update();
		{
			int32_t mid = -1;
			try { mid = Stage::get().get_mapid(); } catch (...) { mid = -1; }
			if (last_map_id == -1) last_map_id = mid;
			else if (mid != -1 && mid != last_map_id) { deactivate(); return; }
		}
		const uint64_t now = look_hash();
		if (now != last_look_hash) { rebuild_avatars(); }
		static bool last_data = false;
		static int last_cap = -1;
		if (BeautyState::has_data() != last_data || BeautyState::capacity() != last_cap)
		{
			last_data = BeautyState::has_data();
			last_cap = BeautyState::capacity();
			scroll_row = std::min(scroll_row, max_scroll_row());
			slider.setrows(1, std::max<int16_t>(1, max_scroll_row() + 1));
			rebuild_avatars(); rebuild();
		}
		for (int p = 0; p < PAGE_SLOTS; ++p)
			if (avatar_valid[p]) avatars[p].update(32);
	}

	void UIBeautySalon::send_scroll(double yoffset)
	{
		slider.send_scroll(yoffset);
	}

	int UIBeautySalon::hovered_name_slot(Point<int16_t> cursorpos) const
	{
		if (tab == 2) return -1;
		for (int p = 0; p < PAGE_SLOTS; ++p)
		{
			if (slot_names[p].get_text().empty()) continue;
			const Point<int16_t> c = slot_name_pos[p] + position;
			if (cursorpos.x() >= c.x() - SLOT_W / 2 && cursorpos.x() <= c.x() + SLOT_W / 2
				&& cursorpos.y() >= c.y() - 10 && cursorpos.y() <= c.y() + 10) return p;
		}
		return -1;
	}

	Cursor::State UIBeautySalon::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		if (slider.send_cursor(cursorpos - position, clicked) != Cursor::State::IDLE)
			return UIDragElement<PosBEAUTYSALON>::send_cursor(clicked, cursorpos);
		Cursor::State state = UIDragElement<PosBEAUTYSALON>::send_cursor(clicked, cursorpos);
		bool over_button = false;
		for (const auto& kv : buttons)
			if (auto* a = dynamic_cast<AreaButton*>(kv.second.get()))
				if (a->is_active() && a->bounds(position).contains(cursorpos)) { over_button = true; break; }
		if (over_button && !hover_button_active) Sound(Sound::Name::BUTTONOVER).play();
		hover_button_active = over_button;
		const int hs = hovered_name_slot(cursorpos);
		if (hs >= 0)
		{
			if (hs != hovered_slot) { hovered_slot = hs; UI::get().show_text(Tooltip::Parent::TEXT, slot_names[hs].get_text()); }
		}
		else if (hovered_slot >= 0) { hovered_slot = -1; UI::get().clear_tooltip(Tooltip::Parent::TEXT); }
		return state;
	}

	void UIBeautySalon::remove_cursor()
	{
		slider.remove_cursor();
		if (hovered_slot >= 0) { UI::get().clear_tooltip(Tooltip::Parent::TEXT); hovered_slot = -1; }
		hover_button_active = false;
		UIDragElement<PosBEAUTYSALON>::remove_cursor();
	}

	void UIBeautySalon::send_key(int32_t keycode, bool pressed, bool escape)
	{
		(void)keycode;
		if (!pressed || !escape) return;
		if (confirm_delete) { confirm_delete = false; pending_delete_slot = -1; rebuild(); return; }
		deactivate();
	}

	Button::State UIBeautySalon::button_pressed(uint16_t id)
	{
		if (confirm_delete)
		{
			if (id == BtConfirmYes)
			{
				if (pending_delete_slot >= 0 && pending_delete_slot < BeautyState::capacity())
				{
					Sound(Sound::Name::MENUDOWN).play();
					BeautyDeletePacket(static_cast<int16_t>(pending_delete_slot), static_cast<int16_t>(tab)).dispatch();
				}
				confirm_delete = false; pending_delete_slot = -1; rebuild(); return Button::State::PRESSED;
			}
			if (id == BtConfirmNo) { confirm_delete = false; pending_delete_slot = -1; rebuild(); return Button::State::NORMAL; }
			return Button::State::DISABLED;
		}
		if (id == BtClose) { Sound(Sound::Name::MENUDOWN).play(); deactivate(); return Button::State::PRESSED; }
		if (id >= BtTab0 && id <= BtTab2)
		{
			const int32_t ntab = id - BtTab0;
			if (ntab != tab) { tab = ntab; Sound(Sound::Name::TAB).play(); rebuild_avatars(); rebuild(); }
			return Button::State::PRESSED;
		}
		if (id == BtRequest) { Sound(Sound::Name::MENUUP).play(); BeautyRequestPacket().dispatch(); return Button::State::PRESSED; }
		if (id == BtUnlock)
		{
			int16_t pos = 0;
			try { pos = Stage::get().get_player().get_inventory().find_item(InventoryType::Id::CASH, BEAUTY_ITEM_ID); } catch (...) { pos = 0; }
			if (pos <= 0) { LOG(LOG_WARN, "[BeautySalon] UNLOCK no item"); return Button::State::DISABLED; }
			Sound(Sound::Name::MENUUP).play();
			BeautyUnlockPacket(pos).dispatch();
			return Button::State::PRESSED;
		}
		if (id >= BtMain && id < BtMain + PAGE_SLOTS)
		{
			const int p = id - BtMain;
			const int gi = slot_at(p);
			if (gi >= BeautyState::unlocked()) { return Button::State::DISABLED; }
			const BeautyState::Slot s = BeautyState::slot(tab, gi);
			if (s.saved) { Sound(Sound::Name::BUTTONCLICK).play(); BeautyApplyPacket(static_cast<int16_t>(gi), static_cast<int16_t>(tab)).dispatch(); }
			else { Sound(Sound::Name::MENUDOWN).play(); BeautySavePacket(static_cast<int16_t>(gi), static_cast<int16_t>(tab)).dispatch(); }
			return Button::State::PRESSED;
		}
		if (id >= BtDelete && id < BtDelete + PAGE_SLOTS)
		{
			const int p = id - BtDelete;
			const int gi = slot_at(p);
			if (gi >= BeautyState::unlocked() || !BeautyState::slot(tab, gi).saved) return Button::State::DISABLED;
			confirm_delete = true; pending_delete_slot = gi; rebuild(); return Button::State::PRESSED;
		}
		return Button::State::NORMAL;
	}

	UIElement::Type UIBeautySalon::get_type() const { return TYPE; }
}
