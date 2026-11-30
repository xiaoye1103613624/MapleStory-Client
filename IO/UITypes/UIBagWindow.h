////////////////////////////////////////////////////////////////////////////////
//  UIBagWindow — 收纳背包（独立额外储物空间，5 分类 tab）
//
//  2026-11-30：5 tab = 装备/消耗/设置/其他/特殊（与主背包 InventoryType 一致），
//  用主背包同款 Tab plate + Locale i18n 文字（不用参考扩展的烘焙 tab 图片）。
//  底部 Textfield 支持中文/英文模糊子串搜索；每格数量用 Icon::set_count（ItemNo）。
//  槽位上限 slotLimit 来自服务端快照（与主背包 slotmax 同源），显示 N/M 并分页。
//  协议：C→S 0x3724（BagWindowPacket），S→C 0x3725（BagWindowSync::pump）。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../Components/Icon.h"
#include "../Components/Textfield.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"
#include "../../Net/Handlers/BagWindowSync.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ms
{
	class UIBagWindow : public UIDragElement<PosBAGWINDOW>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::BAGWINDOW;
		static constexpr bool FOCUSED = true;
		static constexpr bool TOGGLED = false;

		static constexpr int16_t WIN_W = 207;
		static constexpr int16_t WIN_H = 248;
		static constexpr int16_t KINDS = 5;
		static constexpr int16_t COLS = 5;
		static constexpr int16_t ROWS = 5;
		static constexpr int16_t VISIBLE = COLS * ROWS;   // 25
		static constexpr int16_t CELL = 31;
		static constexpr int16_t PITCH_X = 36;
		static constexpr int16_t PITCH_Y = 34;
		static constexpr int16_t GRID_X = 8;
		static constexpr int16_t GRID_Y = 50;

		UIBagWindow();
		~UIBagWindow() override;

		void draw(float inter) const override;
		void update() override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		UIElement::Type get_type() const override;

		// 由主线程 pump 调用：落地某一分类的快照。
		void apply_snapshot(const BagWindowSnapshot& snap);

	private:
		enum Buttons : uint16_t
		{
			BT_TAB0 = 0,
			BT_TAB4 = BT_TAB0 + KINDS - 1,
			BT_SORT,
			BT_MERGE,
			BT_CLOSE,
			BT_PAGE_UP,
			BT_PAGE_DOWN
		};

		void rebuild_icons();
		size_t slot_at(Point<int16_t> cursorpos) const;   // 返回可见格索引，VISIBLE=未命中
		void request_open();

		Texture backgrnd;
		Texture tab_plate_normal[KINDS];
		Texture tab_plate_pressed[KINDS];
		std::array<std::unique_ptr<Icon>, VISIBLE> icons;
		std::vector<BagSlotItem> items[KINDS];   // 每个分类的全量道具（按 slot）
		int16_t slot_limits[KINDS] = {};

		int8_t kind = 0;          // 当前分类 0..4
		int16_t page = 0;         // 当前页（每页 25 格）
		bool has_data[KINDS] = {};

		Textfield search_field;
		Text count_label;
		Text page_label;
	};
}
