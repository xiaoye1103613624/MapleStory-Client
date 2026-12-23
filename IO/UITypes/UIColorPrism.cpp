//////////////////////////////////////////////////////////////////////////////////
// UIColorPrism.cpp - 七彩棱镜染色窗（完整目标空间，0x11D / 0x184）。
//////////////////////////////////////////////////////////////////////////////////
#include "UIColorPrism.h"

#include "../UI.h"
#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h"
#include "../Components/Button.h"
#include "../Components/Icon.h"
#include "../UITypes/UIEquipInventory.h"
#include "../UITypes/UINotice.h"
#include "../../Character/Player.h"
#include "../../Character/Inventory/Inventory.h"
#include "../../Data/ItemData.h"
#include "../../Data/SkillData.h"
#include "../../Gameplay/Stage.h"
#include "../../Graphics/Geometry.h"
#include "../../Graphics/TintContext.h"
#include "../../Net/Packets/ColorPrismPackets.h"
#include "../../Util/Locale.h"
#include "../../Util/UiAssetResolve.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

#include <cmath>
#include <string>

namespace ms
{
	namespace
	{
		const char* const ROW_KEYS[3] = {
			"colorprism.hue", "colorprism.sat", "colorprism.light"
		};

		int16_t clamp_row(int16_t row, int32_t v)
		{
			const int32_t lo = (row == 0) ? UIColorPrism::SLIDER_MIN : UIColorPrism::CHROMA_MIN;
			const int32_t hi = (row == 0) ? UIColorPrism::SLIDER_MAX : UIColorPrism::CHROMA_MAX;
			return static_cast<int16_t>(v < lo ? lo : (v > hi ? hi : v));
		}
	}

	void UIColorPrism::ensure_open()
	{
		ensure_open(-1);
	}

	void UIColorPrism::ensure_open(int16_t prism_pos)
	{
		auto ui = UI::get().get_element<UIColorPrism>();
		if (!ui)
			ui = UI::get().emplace<UIColorPrism>();
		else if (!ui->is_active())
			ui->makeactive();
		if (ui)
		{
			ui->prism_pos = prism_pos;
			LOG(LOG_INFO, "[ColorPrism] ensure_open prismPos=" << prism_pos);
		}
	}

	UIColorPrism::UIColorPrism()
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, TITLE_H);
		layout_policy = LayoutPolicy::SavedPosClamped;

		label_title = Text(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE,
			Locale::text("colorprism.title"));
		for (int16_t r = 0; r < ROW_COUNT; ++r)
		{
			row_labels[r] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
				Locale::text(ROW_KEYS[r]));
			row_values[r] = Text(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::BLACK, "0");
		}
		drop_hint = Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::DARKGREY,
			Locale::text("colorprism.drop_hint"));

#ifdef USE_NX
		nl::node prism = nl::nx::UI["UIWindow.img"]["ColorPrism"];
		if (!prism)
			prism = nl::nx::UI["ColorPrism.img"];
		nl::node bg = prism["backgrnd"];
		if (UiAssetResolve::usable(bg))
		{
			backgrnd = Texture(bg);
			backgrnd_look = Texture(prism["backgrndLook"]);
			has_assets = true;
			LOG(LOG_INFO, "[ColorPrism] backgrnd loaded " << backgrnd.width() << "x" << backgrnd.height());
		}
		else
		{
			LOG(LOG_WARN, "[ColorPrism] ColorPrism/backgrnd missing");
		}

		const char* const TRACK_NODES[3] = { "trackTone", "trackChroma", "trackBright" };
		for (int16_t r = 0; r < ROW_COUNT; ++r)
		{
			nl::node t = prism[TRACK_NODES[r]];
			if (UiAssetResolve::usable(t))
				track[r] = Texture(t);
		}

		nl::node slider = nl::nx::UI["Basic.img"]["Slider"];
		const char* const THUMB_NODES[3] = { "thumbNormal", "thumbPressed", "thumbMouseOver" };
		for (int16_t i = 0; i < 3; ++i)
		{
			nl::node n = slider[THUMB_NODES[i]];
			if (UiAssetResolve::usable(n)) thumb[i] = Texture(n);
		}
		if (!thumb[0])
		{
			nl::node alt = slider["thumb"];
			if (UiAssetResolve::usable(alt)) thumb[0] = Texture(alt);
			if (!thumb[2] && thumb[0]) thumb[2] = thumb[0];
			if (!thumb[1] && thumb[0]) thumb[1] = thumb[0];
		}

		// LayerBt/{item,glow}/{normal,on,off} 14x14 双图层 chip。
		nl::node layer_bt = prism["LayerBt"];
		const char* const CHIP_NAMES[2] = { "item", "glow" };
		const char* const CHIP_STATES[3] = { "normal", "on", "off" };
		for (int c = 0; c < 2; ++c)
			for (int s = 0; s < 3; ++s)
			{
				nl::node n = layer_bt[CHIP_NAMES[c]][CHIP_STATES[s]];
				if (UiAssetResolve::usable(n)) chip[c][s] = Texture(n);
			}

		// 页签用 Basic.img/Tab2/enabled/disabled（若可用）。
		nl::node tab2 = nl::nx::UI["Basic.img"]["Tab2"];
		nl::node tn = tab2["enabled"];
		nl::node tp = tab2["disabled"];
		if (UiAssetResolve::usable(tn)) tab_normal = Texture(tn);
		if (UiAssetResolve::usable(tp)) tab_pressed = Texture(tp);
#endif

		auto add_area = [&](uint16_t id, Point<int16_t> p, Point<int16_t> s) {
			buttons[id] = std::make_unique<AreaButton>(p, s);
		};
		add_area(BtOff, Point<int16_t>(12, BTN_T), Point<int16_t>(BTN_W, BTN_H));
		add_area(BtCancel, Point<int16_t>(WIN_W - 12 - BTN_W * 2 - 8, BTN_T), Point<int16_t>(BTN_W, BTN_H));
		add_area(BtOK, Point<int16_t>(WIN_W - 12 - BTN_W, BTN_T), Point<int16_t>(BTN_W, BTN_H));
		add_area(BtClose, Point<int16_t>(CLOSE_X, CLOSE_Y), Point<int16_t>(CLOSE_SIZE, CLOSE_SIZE));
		add_area(BtChipItem, Point<int16_t>(CHIP_X[0], CHIP_Y), Point<int16_t>(CHIP_SIZE, CHIP_SIZE));
		add_area(BtChipGlow, Point<int16_t>(CHIP_X[1], CHIP_Y), Point<int16_t>(CHIP_SIZE, CHIP_SIZE));
		for (int t = 0; t < TAB_COUNT; ++t)
			add_area(BtPrevTab + t, Point<int16_t>(TAB_X[t], TAB_T), Point<int16_t>(TAB_W, TAB_H));

		center_if_position_unset(dimension);
		locale_gen = Locale::alive() ? Locale::get().generation() : 0;
		refresh_labels();
		LOG(LOG_INFO, "[ColorPrism] window constructed " << WIN_W << "x" << WIN_H
			<< " assets=" << has_assets);
	}

	void UIColorPrism::refresh_labels()
	{
		for (int16_t r = 0; r < ROW_COUNT; ++r)
		{
			row_labels[r].change_text(Locale::text(ROW_KEYS[r]));
			row_values[r].change_text(std::to_string(slider[r]));
		}
		label_title.change_text(Locale::text("colorprism.title"));
		drop_hint.change_text(Locale::text("colorprism.drop_hint"));
	}

	std::string UIColorPrism::tab_name(DyeTab tab) const
	{
		switch (tab)
		{
		case TAB_ITEM:  return Locale::text("colorprism.tab0");
		case TAB_SKILL: return Locale::text("colorprism.tab2");
		case TAB_HAIR:  return Locale::text("colorprism.tab3");
		case TAB_EYES:  return Locale::text("colorprism.tab4");
		case TAB_SKIN:  return Locale::text("colorprism.tab5");
		default:        return Locale::text("colorprism.tab0");
		}
	}

	void UIColorPrism::set_tab(DyeTab tab)
	{
		if (tab < TAB_ITEM || tab >= TAB_COUNT || current_tab == tab) return;
		current_tab = tab;
		refresh_labels();
		// 切页改变目标 key → 重载该目标已保存的染色并刷新预览。
		auto it = own_dyes.find(current_tint_key());
		if (it != own_dyes.end()) sync_from_dye(&it->second);
		else reset_sliders();
		LOG(LOG_INFO, "[ColorPrism] tab -> " << static_cast<int>(tab) << " " << tab_name(tab));
	}

	void UIColorPrism::cycle_tab(int8_t dir)
	{
		int8_t next = static_cast<int8_t>(current_tab) + dir;
		if (next < 0) next = TAB_COUNT - 1;
		else if (next >= TAB_COUNT) next = 0;
		set_tab(static_cast<DyeTab>(next));
	}

	void UIColorPrism::apply_dye_list(const std::vector<DyeEntry>& entries)
	{
		own_dyes.clear();
		for (const auto& e : entries) own_dyes[e.item_id] = e;
		LOG(LOG_INFO, "[ColorPrism] DYE_LIST entries=" << entries.size());
		auto it = own_dyes.find(current_tint_key());
		if (it != own_dyes.end()) sync_from_dye(&it->second);
		else if (!has_target()) reset_sliders();
		preview_refresh();
	}

	void UIColorPrism::apply_dye_merge(int32_t char_id, const std::vector<DyeEntry>& entries)
	{
		auto& table = foreign_dyes[char_id];
		table.clear();
		for (const auto& e : entries) table[e.item_id] = e;
	}

	bool UIColorPrism::has_target() const
	{
		switch (current_tab)
		{
		case TAB_ITEM:  return has_item && item_id > 0;
		case TAB_SKILL: return has_skill && skill_id > 0;
		default:        return true;
		}
	}

	int32_t UIColorPrism::current_tint_key() const
	{
		switch (current_tab)
		{
		case TAB_ITEM:
			if (!has_item || item_id <= 0) return 0;
			if (layer == 1 && item_id >= 5010000 && item_id <= 5019999) return item_id;
			return item_id + (layer == 1 ? CP_KEY_EFFECT_BIAS : 0);
		case TAB_SKILL:
			return has_skill && skill_id > 0 ? skill_id + CP_KEY_SKILL_BIAS : 0;
		case TAB_HAIR: return CP_KEY_HAIR;
		case TAB_EYES: return CP_KEY_FACE;
		case TAB_SKIN: return CP_KEY_SKIN;
		default: return 0;
		}
	}

	bool UIColorPrism::chip_enabled(int c) const
	{
		if (current_tab != TAB_ITEM || !has_item) return false;
		if (item_id >= 5010000 && item_id <= 5019999) return c == 1; // cash effect: glow only
		// 与 coloring-prism2 一致：两枚 chip 代表同一装备的两个独立图层，
		// 本体总可用；特效图层对现金武器/有 effect art 的装备开放，允许预先选中再拖入。
		if (c == 0) return true;
		return (item_id / 10000 == 170) || (item_id < 5010000 && has_item);
	}

	void UIColorPrism::apply_layer(int c)
	{
		if (!chip_enabled(c)) return;
		layer = c;
		auto it = own_dyes.find(current_tint_key());
		if (it != own_dyes.end()) sync_from_dye(&it->second);
		else reset_sliders();
		LOG(LOG_INFO, "[ColorPrism] layer -> " << c << " key=" << current_tint_key());
	}

	void UIColorPrism::sync_from_dye(const DyeEntry* dye)
	{
		if (!dye) { reset_sliders(); return; }
		slider[0] = clamp_row(0, dye->hue);
		slider[1] = clamp_row(1, dye->chroma);
		slider[2] = clamp_row(2, dye->bright);
		refresh_labels();
	}

	void UIColorPrism::preview_refresh()
	{
		const int32_t key = current_tint_key();
		if (!key) return;
		TintCache::HSL hsl;
		hsl.hue = static_cast<int16_t>(slider[0]);
		hsl.chroma = static_cast<int8_t>(slider[1]);
		hsl.bright = static_cast<int8_t>(slider[2]);

		const int32_t own = Stage::get().get_player().get_oid();
		std::unordered_map<int32_t, TintCache::HSL> merged;
		for (const auto& kv : own_dyes)
			merged.emplace(kv.first, TintCache::HSL{
				static_cast<int16_t>(kv.second.hue),
				static_cast<int8_t>(kv.second.chroma),
				static_cast<int8_t>(kv.second.bright) });
		merged[key] = hsl;
		TintContext::get().set_char_tints(own, merged);
		LOG(LOG_DEBUG, "[ColorPrism] preview key=" << key
			<< " h=" << hsl.hue << " c=" << static_cast<int>(hsl.chroma)
			<< " b=" << static_cast<int>(hsl.bright));
	}

	void UIColorPrism::reset_sliders()
	{
		slider[0] = slider[1] = slider[2] = 0;
		refresh_labels();
		preview_refresh();
	}

	void UIColorPrism::confirm_and_close()
	{
		const int32_t key = current_tint_key();
		if (!key)
		{
			UI::get().emplace<UIOk>(Locale::text("colorprism.need_target"), [](bool) {});
			LOG(LOG_WARN, "[ColorPrism] CONFIRM rejected: no target");
			return;
		}
		const bool identity = (slider[0] == 0 && slider[1] == 0 && slider[2] == 0);
		ColorPrismConfirmPacket(key, slider[0], static_cast<int8_t>(slider[1]),
			static_cast<int8_t>(slider[2]), prism_pos, static_cast<uint8_t>(layer)).dispatch();
		if (identity) own_dyes.erase(key);
		else own_dyes[key] = DyeEntry{ key, slider[0], slider[1], slider[2] };
		preview_refresh();
		LOG(LOG_INFO, "[ColorPrism] 0x11D CONFIRM key=" << key
			<< " h=" << slider[0] << " c=" << slider[1] << " b=" << slider[2]
			<< " prismPos=" << prism_pos << " layer=" << layer);
		UI::get().emplace<UIOk>(Locale::text("colorprism.success"), [](bool) {});
		deactivate();
	}

	void UIColorPrism::clear_current(bool close_window)
	{
		const int32_t key = current_tint_key();
		if (key)
		{
			ColorPrismClearPacket(key, prism_pos, static_cast<uint8_t>(layer)).dispatch();
			own_dyes.erase(key);
			const int32_t own = Stage::get().get_player().get_oid();
			std::unordered_map<int32_t, TintCache::HSL> merged;
			for (const auto& kv : own_dyes)
				merged.emplace(kv.first, TintCache::HSL{
					static_cast<int16_t>(kv.second.hue),
					static_cast<int8_t>(kv.second.chroma),
					static_cast<int8_t>(kv.second.bright) });
			TintContext::get().set_char_tints(own, merged);
			LOG(LOG_INFO, "[ColorPrism] 0x11D CLEAR key=" << key);
		}
		reset_sliders();
		if (close_window) deactivate();
	}

	int32_t UIColorPrism::value(int16_t row) const
	{
		return row >= 0 && row < ROW_COUNT ? slider[row] : 0;
	}

	void UIColorPrism::set_value(int16_t row, int32_t v)
	{
		if (row < 0 || row >= ROW_COUNT) return;
		v = clamp_row(row, v);
		if (v == slider[row]) return;
		slider[row] = static_cast<int16_t>(v);
		refresh_labels();
		preview_refresh();
	}

	void UIColorPrism::set_value_from_x(int16_t row, int16_t x)
	{
		const int32_t lo = (row == 0) ? UIColorPrism::SLIDER_MIN : UIColorPrism::CHROMA_MIN;
		const int32_t hi = (row == 0) ? UIColorPrism::SLIDER_MAX : UIColorPrism::CHROMA_MAX;
		const int32_t raw = static_cast<int32_t>(x - TRACK_X) * (hi - lo)
			/ (TRACK_W - THUMB_W) + lo;
		set_value(row, raw);
	}

	int16_t UIColorPrism::thumb_x(int16_t row) const
	{
		const int32_t lo = (row == 0) ? UIColorPrism::SLIDER_MIN : UIColorPrism::CHROMA_MIN;
		const int32_t hi = (row == 0) ? UIColorPrism::SLIDER_MAX : UIColorPrism::CHROMA_MAX;
		return static_cast<int16_t>(TRACK_X + (value(row) - lo) * (TRACK_W - THUMB_W) / (hi - lo));
	}

	bool UIColorPrism::thumb_contains(int16_t row, Point<int16_t> local) const
	{
		if (row < 0 || row >= ROW_COUNT) return false;
		const int16_t x = thumb_x(row);
		const int16_t y = static_cast<int16_t>(ROW_TOPS[row] + (ROW_H - THUMB_H) / 2);
		return local.x() >= x && local.x() < x + THUMB_W
			&& local.y() >= y && local.y() < y + THUMB_H;
	}

	bool UIColorPrism::button_contains(uint16_t id, Point<int16_t> local) const
	{
		auto it = buttons.find(id);
		if (it == buttons.end() || !it->second) return false;
		return it->second->bounds(Point<int16_t>(0, 0)).contains(local);
	}

	bool UIColorPrism::is_in_well(Point<int16_t> local) const
	{
		return local.x() >= WELL_X && local.x() < WELL_X + WELL_SIZE
			&& local.y() >= WELL_Y && local.y() < WELL_Y + WELL_SIZE;
	}

	bool UIColorPrism::send_icon(const Icon& icon, Point<int16_t> cursor_position)
	{
		const Point<int16_t> local = cursor_position - position;
		Rectangle<int16_t> win{ position, position + dimension };
		if (!is_in_well(local) && !win.contains(cursor_position))
			return false;

		if (icon.get_type() == Icon::IconType::SKILL)
		{
			const int32_t sid = icon.get_skill_id();
		Player& player = Stage::get().get_player();
		if (sid <= 0 || !player.get_skills().has_skill(sid))
			{
				UI::get().emplace<UIOk>(Locale::text("colorprism.bad_item"), [](bool) {});
				LOG(LOG_WARN, "[ColorPrism] skill drop rejected id=" << sid);
				return true;
			}
			has_skill = true;
			skill_id = sid;
			has_item = false;
			item_id = 0;
			layer = 0;
			current_tab = TAB_SKILL;
			target_icon = SkillData::get(sid).get_icon(SkillData::NORMAL);
			auto it = own_dyes.find(sid + CP_KEY_SKILL_BIAS);
			sync_from_dye(it != own_dyes.end() ? &it->second : nullptr);
			LOG(LOG_INFO, "[ColorPrism] accepted skill=" << sid);
			return true;
		}

		// 装备：以当前选中装备槽为准（UIEquipInventory::send_cursor 在抓起时设置）。
		auto equips = UI::get().get_element<UIEquipInventory>();
		if (equips && equips->is_active())
		{
			EquipSlot::Id eqslot = equips->get_selected_eqslot();
			if (eqslot != EquipSlot::Id::NONE)
			{
				const Player& player = Stage::get().get_player();
				const int32_t iid = player.get_inventory().get_item_id(InventoryType::Id::EQUIPPED, eqslot);
				if (iid > 0)
				{
					has_item = true;
					item_id = iid;
					has_skill = false;
					skill_id = 0;
					current_tab = TAB_ITEM;
					// 现金特效道具只有特效图层；其余默认本体，可切 chip。
					layer = (iid >= 5010000 && iid <= 5019999) ? 1 : 0;
					target_icon = Texture(ItemData::get_display_icon(iid));
					auto it = own_dyes.find(current_tint_key());
					sync_from_dye(it != own_dyes.end() ? &it->second : nullptr);
					LOG(LOG_INFO, "[ColorPrism] accepted item=" << iid << " layer=" << layer);
					return true;
				}
			}
		}

		// 现金特效道具（501xxxx）与任意装备：以图标携带的 itemId 为准。
		// UIEquipInventory 的 EquipIcon 不覆写 get_item_id()（返回 0），
		// 因此这里只接住确实带 itemId 的现金/背包图标，已穿戴装备由上方 selected_eqslot 分支处理。
		const int32_t iid = icon.get_item_id();
		if (iid >= 5010000 && iid <= 5019999)
		{
			has_item = true;
			item_id = iid;
			has_skill = false;
			skill_id = 0;
			current_tab = TAB_ITEM;
			layer = 1;
			target_icon = Texture(ItemData::get_display_icon(iid));
			auto it = own_dyes.find(current_tint_key());
			sync_from_dye(it != own_dyes.end() ? &it->second : nullptr);
			LOG(LOG_INFO, "[ColorPrism] accepted cash effect=" << iid);
			return true;
		}

		UI::get().emplace<UIOk>(Locale::text("colorprism.bad_item"), [](bool) {});
		LOG(LOG_WARN, "[ColorPrism] drop rejected");
		return true;
	}

	void UIColorPrism::draw_tab_labels() const
	{
		const char* const LABELS[TAB_COUNT] = { "Items", "Skills", "Hair", "Eyes", "Skin" };
		for (int t = 0; t < TAB_COUNT; ++t)
		{
			Text label(Text::Font::A11M, Text::Alignment::CENTER,
				current_tab == t ? Color::Name::WHITE : Color::Name::DARKGREY, LABELS[t]);
			label.draw(DrawArgument(position + Point<int16_t>(TAB_X[t], TAB_T + (TAB_H - 12) / 2)));
		}
	}

	void UIColorPrism::draw(float inter) const
	{
		const float fade = fade_alpha();
		const Point<int16_t> org = position;

		if (backgrnd)
			backgrnd.draw(DrawArgument(org) + fade);

		// 蓝带说明文案（Items/Skills 三行，Hair/Eyes/Skin 两行居中）。
		static const char* const kBannerDrop[2][3] = {
			{ "Drag an item onto the slot.", "Adjust the sliders, then press OK.", "One Coloring Prism is used per dye." },
			{ "Drag a skill onto the slot.", "Press attack to preview the cast.", "One Coloring Prism is used per dye." },
		};
		static const char* const kBannerLook[2] = {
			"Adjust the sliders, then press OK.",
			"One Coloring Prism is used per dye.",
		};
		if (current_tab == TAB_ITEM || current_tab == TAB_SKILL)
		{
			const int idx = (current_tab == TAB_SKILL) ? 1 : 0;
			for (int i = 0; i < 3; ++i)
			{
				Text line(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, kBannerDrop[idx][i]);
				line.draw(DrawArgument(org + Point<int16_t>(BANNER_TEXT_X,
					BANNER_TEXT_T + i * BANNER_LINE_H)) + fade);
			}
		}
		else
		{
			for (int i = 0; i < 2; ++i)
			{
				Text line(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE, kBannerLook[i]);
				line.draw(DrawArgument(org + Point<int16_t>(BANNER_FULL_X,
					BANNER_LOOK_T + i * BANNER_LINE_H)) + fade);
			}
		}

		if (target_icon)
			target_icon.draw(DrawArgument(org + Point<int16_t>(
				WELL_X + (WELL_SIZE - ICON_SIZE) / 2, WELL_Y + (WELL_SIZE - ICON_SIZE) / 2)) + fade);

		// 玩家独立快照预览（draw_preview + TintContext::Scope）。
		const Player& player = Stage::get().get_player();
		{
			TintContext::Scope tint_scope(player.get_oid());
			player.draw_preview(org + Point<int16_t>(AVATAR_X, AVATAR_Y), inter);
		}

		draw_tab_labels();

		// LayerBt 双图层 chip（仅 Items 页且有目标时）。
		if (current_tab == TAB_ITEM && has_item)
		{
			for (int c = 0; c < 2; ++c)
			{
				const int state = !chip_enabled(c) ? 2 : ((layer == c) ? 1 : 0);
				if (chip[c][state])
					chip[c][state].draw(DrawArgument(org + Point<int16_t>(CHIP_X[c], CHIP_Y)) + fade);
			}
		}

		for (int16_t r = 0; r < ROW_COUNT; ++r)
		{
			const int16_t y = ROW_TOPS[r];
			const Point<int16_t> track_pos(org + Point<int16_t>(TRACK_X, y + (ROW_H - TRACK_H) / 2));
			if (track[r])
				track[r].draw(DrawArgument(track_pos) + fade);
			else
			{
				ColorBox groove(TRACK_W, TRACK_H, Color::Name::DARKGREY, 0.55f);
				groove.draw(DrawArgument(track_pos, fade));
				ColorBox groove_inner(TRACK_W - 2, TRACK_H - 2, Color::Name::LIGHTGREY, 0.8f);
				groove_inner.draw(DrawArgument(track_pos + Point<int16_t>(1, 1), fade));
			}
			const int16_t tx = thumb_x(r);
			const Texture& th = (drag_row == r && thumb[1]) ? thumb[1] : thumb[0];
			if (th)
				th.draw(DrawArgument(org + Point<int16_t>(tx, y + (ROW_H - THUMB_H) / 2)) + fade);
			row_values[r].draw(DrawArgument(org + Point<int16_t>(VALUE_X + VALUE_W,
				y + (ROW_H - 13) / 2)) + fade);
		}

		UIElement::draw_buttons(inter);
	}

	void UIColorPrism::update()
	{
		UIElement::update();
		if (Locale::alive() && Locale::get().generation() != locale_gen)
		{
			locale_gen = Locale::get().generation();
			refresh_labels();
		}
		if (drag_row >= 0 && !UI::get().is_primary_down())
			drag_row = -1;
	}

	Cursor::State UIColorPrism::send_cursor(bool clicked, Point<int16_t> cursor)
	{
		const Point<int16_t> local = cursor - position;
		const uint16_t tab_ids[TAB_COUNT] = {
			BtPrevTab, static_cast<uint16_t>(BtPrevTab + 1), static_cast<uint16_t>(BtPrevTab + 2),
			static_cast<uint16_t>(BtPrevTab + 3), static_cast<uint16_t>(BtPrevTab + 4)
		};
		for (uint16_t id : { BtOff, BtCancel, BtOK, BtClose, BtChipItem, BtChipGlow })
		{
			if (button_contains(id, cursor - position))
				return UIElement::send_cursor(clicked, cursor);
		}
		for (uint16_t id : tab_ids)
		{
			if (button_contains(id, cursor - position))
				return UIElement::send_cursor(clicked, cursor);
		}

		// 直接点击页签标签（不局限于 TAB_T..TAB_T+TAB_H 的按钮矩形）。
		static constexpr int16_t TAB_TITLE_H = 42;
		if (local.y() >= TAB_T && local.y() < TAB_T + TAB_TITLE_H)
		{
			for (int t = 0; t < TAB_COUNT; ++t)
			{
				if (local.x() >= TAB_X[t] && local.x() < TAB_X[t] + TAB_W)
				{
					if (clicked) set_tab(static_cast<DyeTab>(t));
					return Cursor::State::CANCLICK;
				}
			}
		}
		Cursor::State ret = UIElement::send_cursor(clicked, cursor);
		if (ret == Cursor::State::CANCLICK || ret == Cursor::State::CANCLICK2)
			return ret;

		if (drag_row >= 0)
		{
			if (UI::get().is_primary_down())
			{
				set_value_from_x(drag_row, local.x());
				return Cursor::State::HSCROLLIDLE;
			}
			drag_row = -1;
			return Cursor::State::IDLE;
		}
		for (int16_t r = 0; r < ROW_COUNT; ++r)
		{
			if (thumb_contains(r, local))
			{
				if (clicked)
				{
					drag_row = r;
					return Cursor::State::HSCROLLIDLE;
				}
				return Cursor::State::HSCROLL;
			}
		}
		return UIDragElement::send_cursor(clicked, cursor);
	}

	void UIColorPrism::send_key(int32_t keycode, bool pressed, bool escape)
	{
		(void)keycode;
		if (pressed && escape)
		{
			LOG(LOG_INFO, "[ColorPrism] ESC close");
			deactivate();
		}
	}

	Button::State UIColorPrism::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
		case BtOff: clear_current(false); return Button::State::PRESSED;
		case BtCancel: clear_current(true); return Button::State::PRESSED;
		case BtOK: confirm_and_close(); return Button::State::PRESSED;
		case BtClose: deactivate(); return Button::State::PRESSED;
		case BtPrevTab: cycle_tab(-1); return Button::State::PRESSED;
		case BtChipItem: apply_layer(0); return Button::State::PRESSED;
		case BtChipGlow: apply_layer(1); return Button::State::PRESSED;
		default:
			if (buttonid >= BtPrevTab + 1 && buttonid < BtPrevTab + 1 + TAB_COUNT)
			{
				set_tab(static_cast<DyeTab>(buttonid - (BtPrevTab + 1)));
				return Button::State::PRESSED;
			}
			return Button::State::NORMAL;
		}
	}

	UIElement::Type UIColorPrism::get_type() const
	{
		return TYPE;
	}
}
