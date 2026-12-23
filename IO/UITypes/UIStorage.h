////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																				//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.											//
//																				//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of				//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the				//
//	GNU Affero General Public License for more details.							//
//																				//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"

#include "../../Character/Inventory/InventoryType.h"
#include "../../Graphics/SpecialText.h"
#include "../../Graphics/Texture.h"
#include "../../IO/Components/Icon.h"

#include <vector>

namespace ms
{
	// 仓库中的单件物品（仅记录渲染/交互所需字段）。
	struct StoredItem
	{
		int16_t slot;
		InventoryType::Id type;
		int32_t itemid;
		int16_t quantity;
	};

	class UIStorage : public UIElement
	{
	public:
		static constexpr Type TYPE = UIElement::Type::STORAGE;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = false;

		UIStorage();

		void draw(float alpha) const override;
		void update() override;
		void doubleclick(Point<int16_t> cursorpos) override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		UIElement::Type get_type() const override;

		// 由 StorageHandler 填充
		void set_storage(uint8_t slots, int64_t meso, std::vector<StoredItem> items);
		void update_items(uint8_t slots, std::vector<StoredItem> items);
		void set_meso(uint8_t slots, int64_t meso);
		void show_error(uint8_t code);
		void set_npc(int32_t npcid);   // 开窗 NPC id → 左上立绘（StorageHandlers 0x16 下发）

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		enum Buttons : uint16_t
		{
			// 原生 CTrunkDlg@0x7C618E 控件 id：1000=BtGet取出 / 1001=BtPut存入
			// 1002=BtSort整理 / 1003=BtOutCoin取钱 / 1004=BtInCoin存钱
			BtGet,       // id1000 (154,35)  掏出道具
			BtPut,       // id1001 (384,15)  道具保管
			BtArrange,   // id1002 (154,55)  道具排列/整理
			BtOutCoin,   // id1003 (5,294)   取钱
			BtInCoin,    // id1004 (236,294) 存钱
			BtClose,
			BtTab0,      // 右列分类页签 装备/消耗/设置/其它/特殊
			BtTab1,
			BtTab2,
			BtTab3,
			BtTab4
		};
		static constexpr uint16_t BT_TAB0 = BtTab0;
		static constexpr int16_t TAB_COUNT = 5;
		void change_tab(int16_t idx);

		// 083 IDA 绘制函数权威（beidou sub_7C77EE/7C7C56；不用 MinMS、不靠背景猜测）：
		// 左列存入 5 行 Y=107/147/187/227/267；右列取出 4 行 Y=147/187/227/267；step40。
		static constexpr int16_t ROW_STEP = 40;
		static constexpr int16_t LEFT_ROWS = 5;
		static constexpr int16_t RIGHT_ROWS = 4;
		static constexpr int16_t LEFT_Y0 = 107;    // IDA v59=107
		static constexpr int16_t RIGHT_Y0 = 147;   // IDA v60=147
		// 每行绝对 x（相对窗口 position，IDA 立即数）
		static constexpr int16_t LEFT_BG_X = 44;    // 底图/选中框 x（IDA a2=44）
		static constexpr int16_t LEFT_ICON_X = 9;   // 图标 x（IDA a4=9）
		static constexpr int16_t LEFT_NAME_X = 50;  // 名称 x（IDA a2=50）
		static constexpr int16_t RIGHT_BG_X = 273;  // 底图/选中框 x（IDA a2=273）
		static constexpr int16_t RIGHT_ICON_X = 238;// 图标 x（IDA a4=238）
		static constexpr int16_t RIGHT_NAME_X = 279;// 名称 x（IDA a2=279）
		static constexpr int16_t SEL_W = 162;
		static constexpr int16_t SEL_H = 35;

		// 右列玩家背包单件（本地 Inventory 读取，非下行包）
		struct InvItem { int32_t itemid; int16_t count; int16_t slot; };

		Point<int16_t> slot_pos(int16_t slot) const;
		int16_t slot_by_position(Point<int16_t> pos) const;
		void prompt_meso(bool deposit);
		const StoredItem* selected_item() const;
		void refresh_inventory_items();          // 按当前页签从本地背包刷右列
		void draw_row_card(int16_t bgX, int16_t iconX, int16_t nameX, int16_t lineY,
		                   int32_t itemid, int16_t count, bool show_count, bool selected) const;

		uint8_t capacity;
		int64_t meso;
		int16_t selected_slot = -1;
		std::vector<StoredItem> stored;      // 左列仓库物品（当前显示）
		std::vector<StoredItem> stored_all;  // 服务端全量
		std::vector<InvItem> inventory_items; // 右列玩家背包物品（本地读取，按页签过滤）
		int16_t inventory_selection = -1;
		int16_t storage_offset = 0;
		int16_t inventory_offset = 0;
		OutlinedText mesolabel;

		// 原生 Trunk 控件素材（orange-wz 导出，见 evidence/Trunk_*）
		bool has_select = false;
		bool has_entry = false;
		Texture select_tex;   // Trunk/select 162×35 行选中框
		Texture entry_tex;    // Trunk/en    199×35 条目框
		Texture tab_enabled[5];   // Trunk/Tab/enabled[i]  选中文字（粉）
		Texture tab_disabled[5];  // Trunk/Tab/disabled[i] 未选中文字（灰）
		Texture tab_plate_idle[5];     // Item/New/Tab0[i] 未选中底片（灰）
		Texture tab_plate_selected[5]; // Item/New/Tab1[i] 选中底片（粉）
		bool has_tabs = false;
		bool has_tab_plates = false;
		int16_t active_tab = 0;
		Texture disabled_slot;   // 空格 X（Trunk/disabled → Item/disabled 回退）
		bool has_disabled = false;

		// 运行时人偶（照搬 UIShop 范本）：左上 NPC 立绘 + 右上角色 CharLook
		Texture npc;
		bool has_npc = false;
	};
}
