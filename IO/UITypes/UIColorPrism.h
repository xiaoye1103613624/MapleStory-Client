//////////////////////////////////////////////////////////////////////////////////
// UIColorPrism - 七彩棱镜染色窗（完整目标空间，0x11D / 0x184，2026-12-22）。
//
// 页签 Items | Skills | Hair | Eyes | Skin（与 coloring-prism2 的
// README.md:84 一致，Effects 折进 Items 的双图层 chip）：
//   Items  : 拖入任意已穿戴装备（现金/非现金）或已装备现金特效道具（501xxxx），
//            LayerBt/{item,glow} 两枚 chip 选 tintKey = itemId 或 itemId+10M；
//   Skills : 从技能窗拖入已学技能，tintKey = skillId+30M；
//   Hair / Eyes / Skin : 无需拖入，tintKey = 1 / 2 / 3。
// 三条滑条统一映射到 TintCache::HSL：hue -360..359（0 不变/正旋转/负绝对 -(deg+1)），
// chroma/bright -100..100。确认发 0x11D CONFIRM(tintKey,h,c,b,prismPos,layer)，
// 还原/BtOff/Cancel 发 CLEAR 或 identity CONFIRM；棱镜 5782000 由服务端在确认时消耗。
//
// 资源根：UI/UIWindow.img/ColoringPrism/{backgrnd,backgrndLook,trackTone,
// trackChroma,trackBright,LayerBt/...}；按钮用 Basic.img/BtOK2/BtCancel2/BtClose。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"
#include "../../Graphics/TintCache.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ms
{
	class UIColorPrism : public UIDragElement<PosCOLORPRISM>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::COLORPRISM;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		/// 0x184 DYE_LIST/DYE_MERGE 解出的一条染色（key 即 tintKey，有符号 HSL）。
		struct DyeEntry
		{
			int32_t item_id = 0;      // tintKey
			int32_t hue = 0;          // [-360,359] signed
			int32_t chroma = 0;       // [-100,100]
			int32_t bright = 0;       // [-100,100]
		};

		UIColorPrism();

		static void ensure_open();
		static void ensure_open(int16_t prism_pos);
		void apply_dye_list(const std::vector<DyeEntry>& entries);
		void apply_dye_merge(int32_t char_id, const std::vector<DyeEntry>& entries);

		void draw(float inter) const override;
		void update() override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursor) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		bool send_icon(const Icon& icon, Point<int16_t> cursor_position) override;
		Button::State button_pressed(uint16_t buttonid) override;
		UIElement::Type get_type() const override;

	public:
		static constexpr int16_t SLIDER_MIN = -360;
		static constexpr int16_t SLIDER_MAX = 359;
		static constexpr int16_t CHROMA_MIN = -100;
		static constexpr int16_t CHROMA_MAX = 100;

	private:
		enum Buttons : uint16_t
		{
			BtOff = 1000,
			BtCancel = 1001,
			BtOK = 1002,
			BtClose = 1003,
			BtPrevTab = 1004,
			BtNextTab = 1005,
			BtChipItem = 1006,
			BtChipGlow = 1007,
		};

		enum DyeTab : uint8_t
		{
			TAB_ITEM = 0,
			TAB_SKILL,
			TAB_HAIR,
			TAB_EYES,
			TAB_SKIN,
			TAB_COUNT
		};

		// 实拍 backgrnd 301x406（与 ColorPrism.img_runtime.json 一致）。
		static constexpr int16_t WIN_W = 301;
		static constexpr int16_t WIN_H = 406;
		static constexpr int16_t TITLE_H = 22;
		static constexpr int16_t CLOSE_X = WIN_W - 21;
		static constexpr int16_t CLOSE_Y = 4;
		static constexpr int16_t CLOSE_SIZE = 12;

		static constexpr int16_t TAB_T = 23;
		static constexpr int16_t TAB_H = 19;
		static constexpr int16_t TAB_W = 44;
		static constexpr int16_t TAB_X[TAB_COUNT] = { 6, 50, 102, 146, 190 };
		static constexpr int16_t TAB_SEP_X = 96;

		static constexpr int16_t WELL_X = 21;
		static constexpr int16_t WELL_Y = 59;
		static constexpr int16_t WELL_SIZE = 48;
		static constexpr int16_t ICON_SIZE = 32;

		static constexpr int16_t BANNER_TEXT_X = 76;
		static constexpr int16_t BANNER_TEXT_W = 213;
		static constexpr int16_t BANNER_TEXT_T = 62;
		static constexpr int16_t BANNER_LINE_H = 14;
		static constexpr int16_t BANNER_FULL_X = 8;
		static constexpr int16_t BANNER_FULL_W = 283;
		static constexpr int16_t BANNER_LOOK_T = 69;

		static constexpr int16_t AVATAR_X = 150;
		static constexpr int16_t AVATAR_Y = 226;

		// LayerBt 双图层 chip，画在预览区下沿居中。
		static constexpr int16_t CHIP_SIZE = 14;
		static constexpr int16_t CHIP_GAP = 6;
		static constexpr int16_t CHIP_Y = 253;
		static constexpr int16_t CHIP_X[2] = {
			AVATAR_X - CHIP_SIZE - CHIP_GAP / 2,
			AVATAR_X + CHIP_GAP / 2
		};

		static constexpr int16_t ROW_TOPS[3] = { 277, 309, 341 };
		static constexpr int16_t ROW_COUNT = 3;
		static constexpr int16_t ROW_H = 28;
		static constexpr int16_t TRACK_X = 68;
		static constexpr int16_t TRACK_W = 176;
		static constexpr int16_t TRACK_H = 8;
		static constexpr int16_t VALUE_X = 248;
		static constexpr int16_t VALUE_W = 46;
		static constexpr int16_t THUMB_W = 22;
		static constexpr int16_t THUMB_H = 14;
		static constexpr int16_t BTN_T = 380;
		static constexpr int16_t BTN_W = 47;
		static constexpr int16_t BTN_H = 18;

		void refresh_labels();
		void preview_refresh();
		void confirm_and_close();
		void clear_current(bool close_window);
		void reset_sliders();
		void set_tab(DyeTab tab);
		void cycle_tab(int8_t dir);
		std::string tab_name(DyeTab tab) const;
		void draw_tab_labels() const;
		int32_t current_tint_key() const;
		bool has_target() const;
		bool chip_enabled(int layer) const;
		void apply_layer(int layer);
		void sync_from_dye(const DyeEntry* dye);

		int32_t value(int16_t row) const;
		void set_value(int16_t row, int32_t v);
		void set_value_from_x(int16_t row, int16_t x);
		int16_t thumb_x(int16_t row) const;
		bool thumb_contains(int16_t row, Point<int16_t> local) const;
		bool button_contains(uint16_t id, Point<int16_t> local) const;
		bool is_in_well(Point<int16_t> local) const;

		DyeTab current_tab = TAB_ITEM;
		bool has_item = false;
		bool has_skill = false;
		int32_t item_id = 0;         // 已穿戴装备或现金特效道具模板 ID
		int32_t skill_id = 0;
		int layer = 0;               // 0=本体 / 1=特效图层
		int16_t prism_pos = -1;
		int16_t slider[ROW_COUNT] = { 0, 0, 0 };
		int16_t drag_row = -1;
		uint32_t locale_gen = 0;

		std::unordered_map<int32_t, DyeEntry> own_dyes;
		std::unordered_map<int32_t, std::unordered_map<int32_t, DyeEntry>> foreign_dyes;

		Text label_title;
		Text row_labels[ROW_COUNT];
		Text row_values[ROW_COUNT];
		Text drop_hint;

		Texture backgrnd;
		Texture backgrnd_look;
		Texture track[ROW_COUNT];
		Texture thumb[3];
		Texture target_icon;
		Texture chip[2][3];          // item/glow × normal/on/off
		Texture tab_normal;
		Texture tab_pressed;
		bool has_assets = false;
	};
}
