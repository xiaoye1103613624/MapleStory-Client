//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon.cpp — 皇家美容院整套（UI/RoyalSalon.img 真实 083 素材）。见 .h。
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
		// 显示序 0=脸型 1=发型 2=皮肤；素材 Tab 节点 0=脸型 1=发型 2=皮肤（皮肤新绘制）
		const int DISPLAY_TAB_ART[3] = { 0, 1, 2 };
		const char* STATE_NODE[4] = { "normal", "disabled", "mouseOver", "pressed" };

		std::string eqp_name(int32_t protocolTab, int32_t id)
		{
#ifdef USE_NX
			if (id > 0 && (protocolTab == 0 || protocolTab == 1))
			{
				const char* folder = (protocolTab == 0) ? "Hair" : "Face";
				nl::node n = nl::nx::String["Eqp.img"]["Eqp"][folder][std::to_string(id)]["name"];
				if (n) { const std::string s = n.get_string(); if (!s.empty()) return s; }
			}
#else
			(void)protocolTab; (void)id;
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
				while (!s.empty()) { s.pop_back(); t.change_text(s + u8"…"); if (t.width() <= maxw) return t; }
				return t;
			}
			return Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, name);
		}
	}

	UIBeautySalon::UIBeautySalon()
		: info(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
		, pageText(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "")
		, searchText(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::GRAY, u8"发型名称 / ID")
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 19);
		layout_policy = LayoutPolicy::SavedPosClamped;

#ifdef USE_NX
		nl::node root = nl::nx::UI["RoyalSalon.img"];
		if (root)
		{
			backgrnd = Texture(root["backgrnd"]);                 // 593×600，4×5 槽位框已烘焙
			nl::node tabNode = root["Tab"];
			for (int i = 0; i < 3; ++i)
			{
				const std::string n = std::to_string(DISPLAY_TAB_ART[i]);
				tabEnabled[i] = Texture(tabNode["enabled"][n]);
				tabDisabled[i] = Texture(tabNode["disabled"][n]);
			}
			auto loadBtn = [&root](std::array<Texture,4>& dst, const char* name) {
				nl::node b = root[name];
				for (int s = 0; s < 4; ++s) dst[s] = Texture(b[STATE_NODE[s]]["0"]);
			};
			loadBtn(applyFaceStates, "BtApplyFace");
			loadBtn(applyHairStates, "BtApplyHair");
			loadBtn(onStates, "BtOn");
			loadBtn(offStates, "BtOff");
			loadBtn(prevStates, "BtPrev");
			loadBtn(nextStates, "BtNext");
			loadBtn(closeStates, "BtClose");
			loadBtn(okStates, "BtOK2");
			loadBtn(cancelStates, "BtCancel2");
			slotHM = Texture(root["Slot"]["HM"]);
			slotFM = Texture(root["Slot"]["FM"]);
			noticeBg = Texture(root["Notice3"]["background"]);
			if (!noticeBg.is_valid()) noticeBg = Texture(root["Notice3"]["backgrnd"]);
			has_native = backgrnd.is_valid();
		}
#endif
		if (!has_native)
			LOG(LOG_WARN, "[BeautySalon] RoyalSalon.img load failed");

		last_look_hash = look_hash();
		try { last_map_id = Stage::get().get_mapid(); } catch (...) { last_map_id = -1; }
		page = 0;
		rebuild_avatars();
		BeautyRequestPacket().dispatch();
		rebuild();
		center_if_position_unset(dimension);
		LOG(LOG_INFO, "[BeautySalon] opened RoyalSalon capacity=" << BeautyState::capacity());
	}

	int32_t UIBeautySalon::display_to_protocol(int32_t d) const
	{
		// 显示 0=脸型->协议 Face(1)；显示 1=发型->协议 Hair(0)；显示 2=皮肤->协议 Skin(2)
		return (d == 0) ? 1 : (d == 1) ? 0 : 2;
	}

	int32_t UIBeautySalon::display_to_art(int32_t d) const { return DISPLAY_TAB_ART[d]; }

	int32_t UIBeautySalon::max_page() const
	{
		const int32_t cap = BeautyState::capacity();
		return std::max(0, (cap + PAGE_SLOTS - 1) / PAGE_SLOTS - 1);
	}

	int32_t UIBeautySalon::slot_at(int pageIndex) const { return page * PAGE_SLOTS + pageIndex; }

	Point<int16_t> UIBeautySalon::slot_origin(int pageIndex) const
	{
		return Point<int16_t>(GRID_X0 + (pageIndex % COLS) * GRID_STEP_X,
			GRID_Y0 + (pageIndex / COLS) * GRID_STEP_Y);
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
		const int32_t pt = display_to_protocol(tab);
		for (int p = 0; p < PAGE_SLOTS; ++p)
		{
			avatar_valid[p] = false;
			const int gi = slot_at(p);
			if (gi >= BeautyState::capacity()) continue;
			const BeautyState::Slot s = BeautyState::slot(pt, gi);
			// 按 v83 原始源码 BuildSlotAvatar:819「if (!s.bIsSaved) return;」：
			// 只有已存档槽才画 avatar（存档造型）；未存档槽只画 Slot 占位图（enableHM/FM），不画角色。
			if (!s.saved || s.id <= 0) continue;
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
			if (pt == 0) { avatars[p].set_hair(s.id); avatars[p].remove_equip(EquipSlot::Id::HAT); avatars[p].remove_equip(EquipSlot::Id::EYEACC); }
			else if (pt == 1) {
				bool ok = false;
				try {
#ifdef USE_NX
					const std::string faceimg = "000" + std::to_string(s.id) + ".img";
					ok = static_cast<bool>(nl::nx::Character["Face"][faceimg]);
#else
					ok = true;
#endif
				} catch (...) { ok = false; }
				if (!ok) continue;
				avatars[p].set_face(s.id);
				avatars[p].remove_equip(EquipSlot::Id::HAT);
				avatars[p].remove_equip(EquipSlot::Id::EYEACC);
			}
			else { avatars[p].set_body(s.id); }
			avatar_valid[p] = true;
		}
		last_look_hash = look_hash();
	}

	void UIBeautySalon::refresh_names()
	{
		const int32_t pt = display_to_protocol(tab);
		for (int p = 0; p < PAGE_SLOTS; ++p)
		{
			slot_names[p] = Text();
			if (pt == 2) continue; // 皮肤无名字
			const int gi = slot_at(p);
			if (gi >= BeautyState::capacity()) continue;
			const BeautyState::Slot s = BeautyState::slot(pt, gi);
			if (!s.saved || s.id <= 0) continue;
			const std::string name = eqp_name(pt, s.id);
			if (name.empty()) continue;
			const Point<int16_t> so = slot_origin(p);
			slot_name_pos[p] = Point<int16_t>(so.x() + NAME_X + NAME_W / 2, so.y() + NAME_Y + 8);
			slot_names[p] = fitted_name(name, NAME_W);
		}
	}

	void UIBeautySalon::rebuild()
	{
		buttons.clear();
		// 页脚文案（Config/Txt：共 {0} 款 / 第 {0}/{1} 页）
		const int32_t cap = BeautyState::capacity();
		info.change_text(u8"共 " + std::to_string(cap) + u8" 款");
		pageText.change_text(u8"第 " + std::to_string(page + 1) + u8" / "
			+ std::to_string(max_page() + 1) + u8" 页");
		buttons[BtClose] = std::make_unique<AreaButton>(Point<int16_t>(CLOSE_X, CLOSE_Y), Point<int16_t>(15, 15));
		for (int i = 0; i < 3; ++i)
			buttons[static_cast<uint16_t>(BtTab0 + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(TAB_X0 + i * TAB_STEP, TAB_Y), Point<int16_t>(TAB_W, TAB_H));
		buttons[BtPrev] = std::make_unique<AreaButton>(Point<int16_t>(PREV_X, PREV_Y), Point<int16_t>(58, 22));
		buttons[BtNext] = std::make_unique<AreaButton>(Point<int16_t>(NEXT_X, NEXT_Y), Point<int16_t>(58, 22));
		buttons[BtOn] = std::make_unique<AreaButton>(Point<int16_t>(OUTFIT_X, OUTFIT_Y), Point<int16_t>(81, 18));
		buttons[BtOff] = std::make_unique<AreaButton>(Point<int16_t>(OUTFIT_X, OUTFIT_Y - 22), Point<int16_t>(81, 18));

		const int32_t pt = display_to_protocol(tab);
		for (int p = 0; p < PAGE_SLOTS; ++p)
		{
			const int gi = slot_at(p);
			if (gi >= BeautyState::capacity()) continue;
			const BeautyState::Slot s = BeautyState::slot(pt, gi);
			const Point<int16_t> so = slot_origin(p);
			auto btn = std::make_unique<AreaButton>(
				Point<int16_t>(so.x() + APPLY_X, so.y() + APPLY_Y), Point<int16_t>(APPLY_W, APPLY_H));
			// 方案B：所有格可点（不再因 unlocked=0 全禁用）
			buttons[static_cast<uint16_t>(BtMain + p)] = std::move(btn);
			(void)s;
		}
		if (confirm_apply)
		{
			buttons[BtConfirmYes] = std::make_unique<AreaButton>(Point<int16_t>(164+155, 242+86), Point<int16_t>(47, 19));
			buttons[BtConfirmNo] = std::make_unique<AreaButton>(Point<int16_t>(164+205, 242+86), Point<int16_t>(47, 19));
		}
		refresh_names();
	}

	void UIBeautySalon::draw(float inter) const
	{
		UIDragElement<PosBEAUTYSALON>::draw(inter);
		if (!has_native) return;

		backgrnd.draw(DrawArgument(position)); // 593×600，4×5 槽位框已烘焙
		// 3 tab：显示序 tab 选中用 enabled，其余 disabled
		for (int i = 0; i < 3; ++i)
		{
			const Texture& t = (i == tab) ? tabEnabled[i] : tabDisabled[i];
			if (t.is_valid()) t.draw(DrawArgument(position + Point<int16_t>(TAB_X0 + i * TAB_STEP, TAB_Y)));
		}
		// 搜索框提示（Search 框已烘焙在背景，只画文字）
		searchText.draw(position + Point<int16_t>(SEARCH_X + 2, SEARCH_Y));

		if (!BeautyState::has_data())
		{
			if (closeStates[0].is_valid()) closeStates[0].draw(DrawArgument(position + Point<int16_t>(CLOSE_X, CLOSE_Y)));
			return;
		}

		const int32_t pt = display_to_protocol(tab);
		for (int p = 0; p < PAGE_SLOTS; ++p)
		{
			const int gi = slot_at(p);
			if (gi >= BeautyState::capacity()) continue;
			const Point<int16_t> so = position + slot_origin(p);
			const bool locked = gi >= BeautyState::unlocked();
			const BeautyState::Slot s = BeautyState::slot(pt, gi);
			// 空槽占位（v83 文档：!bIsSaved 画 enableHM/FM 占位，不画角色）
			if (!s.saved)
			{
				const Texture& ph = (pt == 1) ? slotFM : slotHM; // 协议 Face 用 FM，其余 HM
				// 原生尺寸（HM 43×48/FM 39×46），在格内水平居中、底部对齐 avatar 脚点(60,78)，不放大。
				// Config.emptyMask(4,87) 是名牌上的空文字占位坐标，不是头像占位——上轮误用导致左下偏移。
				if (ph.is_valid())
					ph.draw(DrawArgument(Point<int16_t>(
						so.x() + (SLOT_W - ph.width()) / 2,
						so.y() + AVATAR_FOOT_Y - ph.height())));
			}
			// 名字（皮肤跳过）
			if (s.saved && !slot_names[p].get_text().empty()) slot_names[p].draw(slot_name_pos[p] + position);
			// avatar：只对已存档槽画存档造型（v83 BuildSlotAvatar:819），未存槽无 avatar
			if (avatar_valid[p])
				avatars[p].draw(DrawArgument(so + Point<int16_t>(AVATAR_FOOT_X, AVATAR_FOOT_Y)), inter);
			// 按钮：已存档=应用造型；未存档=保存造型（素材无 Save 图，暂用 Apply 图，语义靠服务端 save/apply 分流）
			{
				(void)locked;
				const std::array<Texture,4>& set = (pt == 0) ? applyHairStates : applyFaceStates;
				const Button::State bs = buttons.count(static_cast<uint16_t>(BtMain + p))
					? buttons.at(static_cast<uint16_t>(BtMain + p))->get_state() : Button::State::NORMAL;
				const int si = (bs == Button::State::MOUSEOVER) ? 2 : (bs == Button::State::PRESSED) ? 3 : 0;
				if (set[si].is_valid()) set[si].draw(DrawArgument(
					Point<int16_t>(so.x() + APPLY_X, so.y() + APPLY_Y), Point<int16_t>(APPLY_W, APPLY_H)));
			}
		}

		// 页脚：上一页/下一页/原型/计数/页码
		prevStates[page > 0 ? 0 : 3].draw(DrawArgument(position + Point<int16_t>(PREV_X, PREV_Y)));
		nextStates[page < max_page() ? 0 : 3].draw(DrawArgument(position + Point<int16_t>(NEXT_X, NEXT_Y)));
		offStates[0].draw(DrawArgument(position + Point<int16_t>(OUTFIT_X, OUTFIT_Y)));
		info.draw(position + Point<int16_t>(COUNT_X, COUNT_Y));
		pageText.draw(position + Point<int16_t>(PAGE_X, PAGE_Y));

		const Button::State cs = buttons.count(BtClose) ? buttons.at(BtClose)->get_state() : Button::State::NORMAL;
		const int ci = (cs == Button::State::PRESSED) ? 2 : (cs == Button::State::MOUSEOVER) ? 1 : 0;
		if (closeStates[ci].is_valid()) closeStates[ci].draw(DrawArgument(position + Point<int16_t>(CLOSE_X, CLOSE_Y)));

		if (confirm_apply)
		{
			if (noticeBg.is_valid()) noticeBg.draw(DrawArgument(position + Point<int16_t>(164, 242)));
			Text q(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, u8"确定要应用这个造型吗？");
			q.draw(position + Point<int16_t>(164+133, 242+20));
			// BtOK2/BtCancel2：Config.notice.ok(155,86)/cancel(205,86) 相对弹窗(164,242)
			const Button::State ys = buttons.count(BtConfirmYes) ? buttons.at(BtConfirmYes)->get_state() : Button::State::NORMAL;
			const Button::State ns = buttons.count(BtConfirmNo) ? buttons.at(BtConfirmNo)->get_state() : Button::State::NORMAL;
			const int yi = (ys == Button::State::MOUSEOVER) ? 2 : (ys == Button::State::PRESSED) ? 3 : 0;
			const int ni = (ns == Button::State::MOUSEOVER) ? 2 : (ns == Button::State::PRESSED) ? 3 : 0;
			if (okStates[yi].is_valid()) okStates[yi].draw(DrawArgument(position + Point<int16_t>(164+155, 242+86)));
			if (cancelStates[ni].is_valid()) cancelStates[ni].draw(DrawArgument(position + Point<int16_t>(164+205, 242+86)));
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
		if (now != last_look_hash) rebuild_avatars();
		static bool last_data = false;
		static int last_cap = -1;
		if (BeautyState::has_data() != last_data || BeautyState::capacity() != last_cap)
		{
			last_data = BeautyState::has_data();
			last_cap = BeautyState::capacity();
			page = std::min(page, max_page());
			rebuild_avatars(); rebuild();
		}
		// 不逐帧 update：v83 原始 BuildSlotAvatar 用 CAvatar_Init(stand) 后由引擎渲染静态站姿，
		// 没有每帧推进。之前自加的 avatars[p].update(32) 造成 20× 帧推进（动效过快），
		// 且 update() 内 delay-stelapsed 无符号下疑/threshold 异常是 c0000409 fastfail 的嫌疑面——删除。
	}

	void UIBeautySalon::send_key(int32_t keycode, bool pressed, bool escape)
	{
		(void)keycode;
		if (!pressed || !escape) return;
		if (confirm_apply) { confirm_apply = false; pending_apply_slot = -1; rebuild(); return; }
		deactivate();
	}

	Cursor::State UIBeautySalon::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		return UIDragElement<PosBEAUTYSALON>::send_cursor(clicked, cursorpos);
	}

	void UIBeautySalon::remove_cursor()
	{
		UIDragElement<PosBEAUTYSALON>::remove_cursor();
	}

	Button::State UIBeautySalon::button_pressed(uint16_t id)
	{
		if (confirm_apply)
		{
			if (id == BtConfirmYes)
			{
				if (pending_apply_slot >= 0)
				{
					const int gi = page * PAGE_SLOTS + pending_apply_slot;
					const int32_t pt = display_to_protocol(tab);
					const BeautyState::Slot sl = BeautyState::slot(pt, gi);
					Sound(Sound::Name::BUTTONCLICK).play();
					// 方案B：空槽先保存当前造型，已存槽才应用
					if (!sl.saved)
						BeautySavePacket(static_cast<int16_t>(gi), static_cast<int16_t>(pt)).dispatch();
					else
						BeautyApplyPacket(static_cast<int16_t>(gi), static_cast<int16_t>(pt)).dispatch();
				}
				confirm_apply = false; pending_apply_slot = -1; rebuild(); return Button::State::PRESSED;
			}
			if (id == BtConfirmNo) { confirm_apply = false; pending_apply_slot = -1; rebuild(); return Button::State::NORMAL; }
			return Button::State::DISABLED;
		}
		if (id == BtClose) { Sound(Sound::Name::MENUDOWN).play(); deactivate(); return Button::State::PRESSED; }
		if (id >= BtTab0 && id <= BtTab2)
		{
			const int32_t nt = id - BtTab0;
			if (nt != tab) { tab = nt; Sound(Sound::Name::TAB).play(); rebuild_avatars(); rebuild(); }
			return Button::State::PRESSED;
		}
		if (id == BtPrev) { if (page > 0) { --page; rebuild_avatars(); rebuild(); } return Button::State::PRESSED; }
		if (id == BtNext) { if (page < max_page()) { ++page; rebuild_avatars(); rebuild(); } return Button::State::PRESSED; }
		if (id == BtOn) { // 恢复现状：用当前角色外观保存/应用到当前槽语义，简化为请求数据刷新
			Sound(Sound::Name::BUTTONCLICK).play(); BeautyRequestPacket().dispatch(); return Button::State::PRESSED; }
		if (id == BtOff) { Sound(Sound::Name::BUTTONCLICK).play(); BeautyUnlockPacket(0).dispatch(); return Button::State::PRESSED; }
		if (id >= BtMain && id < BtMain + PAGE_SLOTS)
		{
			const int p = id - BtMain;
			// 方案B：所有格可应用（不再因 unlocked=0 拦截）
			confirm_apply = true; pending_apply_slot = p; rebuild(); return Button::State::PRESSED;
		}
		return Button::State::NORMAL;
	}

	UIElement::Type UIBeautySalon::get_type() const { return TYPE; }
}
