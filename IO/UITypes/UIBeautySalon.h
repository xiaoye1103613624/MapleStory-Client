//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon — 美容院造型槽窗（60 槽容量，5 列×3 行一屏 15 槽 + 滚动条）。
// 数据源 BeautyState（0x174 DATA，capacity 来自服务端配置，默认60/硬上限60）。
// 2026-12-11 方案A：按参考截图重做布局（全身预览 + 滚动），配色走原生083风格。
// 协议 tab 索引 0=Hair / 1=Face / 2=Skin 不变；显示文案 发型/脸型/皮肤。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Geometry.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"
#include "../../Character/Look/CharLook.h"
#include "../../Util/BeautyState.h"
#include "../Components/Slider.h"

#include <array>
#include <vector>
#include <string>
#include <cstdint>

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
		void send_scroll(double yoffset) override;
		Button::State button_pressed(uint16_t buttonid) override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void remove_cursor() override;
		UIElement::Type get_type() const override;

	private:
		// 容量与网格：服务端容量 0..60；一屏 5 列×3 行 = 15 槽，滚动查看更多。
		static constexpr int16_t WIN_W = 600;
		static constexpr int16_t WIN_H = 500;
		static constexpr int16_t COLS = 5;
		static constexpr int16_t ROWS = 3;
		static constexpr int16_t PAGE_SLOTS = COLS * ROWS; // 15
		static constexpr int16_t SLOT_W = 108;   // 槽卡绘制宽（原生121拉伸到108）
		static constexpr int16_t SLOT_H = 120;   // 槽卡绘制高（原生153拉伸到120）
		static constexpr int16_t SLOT_GAP_X = 4;  // 槽卡间水平间隔（列距 = SLOT_W + 4 = 112）
		static constexpr int16_t SLOT_GAP_Y = 128; // 槽卡间垂直间隔（行距128 > 槽高120，留8px）
		static constexpr int16_t GRID_X0 = 12;
		static constexpr int16_t GRID_Y0 = 58;
		static constexpr int16_t BTN_W = 72;
		static constexpr int16_t BTN_H = 22;
		static constexpr int16_t DEL_BTN_W = 44;
		static constexpr int16_t DEL_BTN_H = 20;
		static constexpr int16_t TAB_X0 = 12;
		static constexpr int16_t TAB_Y = 30;
		static constexpr int16_t TAB_W = 70;
		static constexpr int16_t TAB_H = 22;
		static constexpr int32_t BEAUTY_ITEM_ID = 5920000;

		enum Buttons : uint16_t
		{
			BtClose = 1,
			BtTab0 = 10, BtTab1, BtTab2,
			BtRequest = 20,
			BtUnlock = 21,
			BtMain = 100,       // + visible slot index (0..PAGE_SLOTS-1)
			BtDelete = 300,     // + visible slot index
			BtConfirmYes = 400,
			BtConfirmNo = 401
		};

		int32_t tab = 0;
		int32_t scroll_row = 0;   // 当前起始行（0..max(0, ceil(capacity/COLS)-ROWS)）

		// 文档/行为状态
		int32_t last_map_id = -1;
		bool hover_button_active = false;
		int hovered_slot = -1;
		int hovered_name_slot(Point<int16_t> cursorpos) const;

		int32_t max_scroll_row() const;     // 可滚动最大起始行
		int32_t slot_at(int32_t pageIndex) const; // 页内索引 -> 全局槽号（= scroll_row*COLS + pageIndex）
		void on_slider_moved(bool upwards);

		void rebuild();
		void rebuild_avatars();
		void refresh_names();
		uint64_t look_hash() const;
		Point<int16_t> slot_origin(int pageIndex) const;

		// —— 原生精灵（全部来自 beautyNative.img/beautyRoom，非自绘色块）——
		Texture backgrnd;      // 397×370 黑金属窗框+金字标题（整图拉伸到大窗）
		Texture slotNormal;    // Slot/layer:slot 121×153 银灰槽位卡
		Texture slotLocked;    // Slot/disableSlot 灰锁罩
		Texture closeBtn;
		std::array<Texture, 4> closeBtnStates4; // BtClose normal/pressed/disabled/mouseOver
		std::array<Texture, 3> tabNormal;
		std::array<Texture, 3> tabSelected;
		// 原生保存/应用四态：[tab][state]（95×24 青蓝保存 / 黄绿应用）
		std::array<std::array<Texture, 4>, 3> saveBtnStates;
		std::array<std::array<Texture, 4>, 3> applyBtnStates;
		Texture deleteBtn;
		std::array<Texture, 4> deleteBtnStates;
		std::array<Texture, 3> previewEnable;
		std::array<Texture, 3> previewDisable;
		Slider slider;

		// 一屏 15 个 avatar（只渲染可见页，避免 60 个 CharLook 同时开销）
		std::array<CharLook, PAGE_SLOTS> avatars;
		std::array<bool, PAGE_SLOTS> avatar_valid{};
		uint64_t last_look_hash = 0;

		std::array<Text, PAGE_SLOTS> slot_names;
		std::array<Point<int16_t>, PAGE_SLOTS> slot_name_pos;

		bool confirm_delete = false;
		int pending_delete_slot = -1;

		bool has_native = false;
		mutable std::vector<Text> row_texts;
		mutable std::vector<Point<int16_t>> row_pos;
		Text info;
		Text previewSizeText;
	};
}
