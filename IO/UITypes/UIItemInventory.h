//////////////////////////////////////////////////////////////////////////////////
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
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"

#include "../Components/Slider.h"
#include "../Components/Textfield.h"
#include "../../Graphics/Geometry.h"

namespace ms
{
	// The Item inventory
	class UIItemInventory : public UIDragElement<PosINV>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::ITEMINVENTORY;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIItemInventory(const Inventory& inventory);

		void draw(float inter) const override;
		void update() override;

		void doubleclick(Point<int16_t> position) override;
		bool send_icon(const Icon& icon, Point<int16_t> position) override;
		void toggle_active() override;
		// 2026-12-05 单向联动：主背包开→扩展开、关→扩展关。
		void makeactive() override;
		void deactivate() override;
		void remove_cursor() override;
		Cursor::State send_cursor(bool pressed, Point<int16_t> position) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		void send_scroll(double yoffset) override;

		UIElement::Type get_type() const override;

		void modify(InventoryType::Id type, int16_t pos, int8_t mode, int16_t arg);
		// 显示侧：show_sort=false → BtGather；true → BtSort（「下一步动作」）。
		// 对齐 Angel 083 CUIItem::SetArrangeButton(nTI, nState) @ 0x81e3a6。
		void set_arrange_button(InventoryType::Id type, bool show_sort);
		void set_sort(bool enabled);
		void change_tab(InventoryType::Id type);
		void clear_new();
		// 服务端整理/合并后整槽位重排：重载图标并回到第 1 页（对齐原生整理回首页）。
		void refresh_after_sort();

		int16_t get_selected_slot() const { return selected_slot; }
		InventoryType::Id get_tab() const { return tab; }
		// 2026-12-02 two-step equip: after WITHDRAW from bag, item lands in player inventory.
		// Let UIBagWindow::update find the real positive slot by itemId, then send
		// EquipItemPacket(slot, EquipSlot). Read-only query; never mutates inventory.
		int16_t find_item_slot(int32_t itemid, InventoryType::Id where) const;
		// 2026-12-02 two-step equip: resolve the target EquipSlot for an itemId
		// (thin wrapper over Inventory::find_equipslot). NONE means not equippable.
		EquipSlot::Id equip_slot_for_item(int32_t itemid) const;

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		void show_item(int16_t slot);
		void clear_tooltip();
		void load_icons();
		void update_slot(int16_t slot);
		bool is_visible(int16_t slot) const;
		bool is_not_visible(int16_t slot) const;
		bool can_wear_equip(int16_t slot) const;
		int16_t slot_by_position(Point<int16_t> position) const;
		uint16_t button_by_tab(InventoryType::Id tab) const;
		Point<int16_t> get_slotpos(int16_t slot) const;
		Point<int16_t> get_tabpos(InventoryType::Id tab) const;
		Icon* get_icon(int16_t slot);
		void set_full(bool enabled);

		// 展开态翻页（上限×2，格区几何零改动）：rel=1..96 相对格，abs=offset+rel 绝对槽。
		int16_t page_count() const;          // ceil(slotmax(tab)/96)
		void apply_page(int16_t p);          // 唯一改页入口：clamp→offset→输入框→按钮态
		void change_page(int16_t delta);     // 上一页/下一页/滚轮
		void sync_page_chrome();             // 刷新 prev/next 按钮 enabled 态

		class ItemIcon : public Icon::Type
		{
		public:
			ItemIcon(const UIItemInventory& parent, InventoryType::Id sourcetab, EquipSlot::Id eqsource, int16_t source, int32_t item_id, int16_t count, bool untradable, bool cashitem);

			void drop_on_stage() const override;
			void drop_on_equips(EquipSlot::Id eqslot) const override;
			bool drop_on_items(InventoryType::Id tab, EquipSlot::Id eqslot, int16_t slot, bool equip) const override;
			void drop_on_bindings(Point<int16_t> cursorposition, bool remove) const override;
			void set_count(int16_t count) override;
			Icon::IconType get_type() override;
			int16_t get_inventory_slot() const override { return source; }
			int32_t get_item_id() const override { return item_id; }
			InventoryType::Id get_inventory_tab() const override { return sourcetab; }

		private:
			InventoryType::Id sourcetab;
			EquipSlot::Id eqsource;
			int16_t source;
			int32_t item_id;
			int16_t count;
			bool untradable;
			bool cashitem;
			const UIItemInventory& parent;
		};

		enum Buttons
		{
			BT_CLOSE,
			BT_TAB_EQUIP,
			BT_TAB_USE,
			BT_TAB_ETC,
			BT_TAB_SETUP,
			BT_TAB_CASH,
			BT_TAB_DEC,
			BT_BAG,   // 2026-11-30 打开收纳背包（UIBagWindow）
			BT_COIN,
			BT_POINT,
			BT_GATHER,
			BT_SORT,
			BT_FULL,
			BT_SMALL,
			BT_UPGRADE,
			BT_APPRAISE,
			BT_EXTRACT,
			BT_DISASSEMBLE,
			BT_TOAD,
			BT_COIN_SM,
			BT_POINT_SM,
			BT_GATHER_SM,
			BT_SORT_SM,
			BT_UPGRADE_SM,
			BT_APPRAISE_SM,
			BT_EXTRACT_SM,
			BT_DISASSEMBLE_SM,
			BT_TOAD_SM,
			BT_CASHSHOP,
			BT_PAGE_PREV,
			BT_PAGE_NEXT
		};

		const Inventory& inventory;

		Animation newitemslot;
		Animation newitemtaben;
		Animation newitemtabdis;
		// v83 tab 底衬 = New/Tab0(gray)/Tab1(pink) plate (the button); the 装备/消耗/...
		// labels are separate text-only sprites drawn on top, selected->enabled(white).
		Texture tabtext_en[5];
		Texture tabtext_dis[5];
		Texture projectile;
		Texture disabled;
		Text mesolabel;
		Text maplepointslabel;
		Slider slider;

		std::map<int16_t, std::unique_ptr<Icon>> icons;
		std::map<InventoryType::Id, std::pair<int16_t, int16_t>> slotrange;

		InventoryType::Id tab;
		InventoryType::Id newtab;
		int16_t newslot;
		int16_t selected_slot = 0;
		int16_t slot_col;
		int16_t slot_row;
		int16_t slot_space_x;
		int16_t slot_space_y;
		int16_t max_slots;
		int16_t max_full_slots;
		int16_t icon_width;
		int16_t icon_height;
		bool ignore_tooltip;

		// 每页签整理钮状态：false=显示 Gather，true=显示 Sort（原生 m_anSortBtState[nTI]）。
		bool arrange_bt_state[InventoryType::Id::LENGTH];
		bool sort_enabled; // 当前 tab 的 arrange_bt_state 缓存，供 set_full 重排
		bool full_enabled;

		// 展开态翻页：当前页首格偏移（0/96/192...），默认第 1 页。
		int16_t full_page_offset = 0;
		Textfield page_input;    // 页码输入框（兼作页码显示，仅数字）
		Point<int16_t> page_input_pos;   // 输入框左上角（窗口相对）
		Point<int16_t> page_input_dim;   // 输入框尺寸
		ColorBox page_input_frame;       // 输入框可见底板（Release 也画）
		Texture backgrnd;
		Texture backgrnd2;
		Texture backgrnd3;
		Texture full_backgrnd;
		Texture full_backgrnd2;
		Texture full_backgrnd3;
		Point<int16_t> bg_dimensions;
		Point<int16_t> bg_full_dimensions;
		Point<int16_t> slot_pos;

#if LOG_LEVEL >= LOG_UI
		Text slot_labels[128];
#endif
	};
}