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

#include "../../Graphics/MemoryTexture.h"
#include "../UIDragElement.h"

#include <array>
#include <unordered_map>

namespace ms
{
	// The Equip inventory
	class UIEquipInventory : public UIDragElement<PosEQINV>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::EQUIPINVENTORY;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIEquipInventory(const Inventory& inventory);

		void draw(float inter) const override;

		void toggle_active() override;
		void makeactive() override;
		void deactivate() override;
		void remove_cursor() override;
		bool send_icon(const Icon& icon, Point<int16_t> position) override;

		void doubleclick(Point<int16_t> position) override;
		bool is_in_range(Point<int16_t> cursorpos) const override;
		Cursor::State send_cursor(bool pressed, Point<int16_t> position) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;

		UIElement::Type get_type() const override;

		void modify(int16_t pos, int8_t mode, int16_t arg);
		EquipSlot::Id get_selected_eqslot() const { return selected_eqslot; }

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		/// 辅助装备（及预留神秘装备）贴靠 + 生命周期：主窗驱动。
		void sync_side_panels();

		void show_equip(EquipSlot::Id slot);
		void clear_tooltip();
		void load_icons();
		void update_slot(EquipSlot::Id slot);
		EquipSlot::Id slot_by_position(Point<int16_t> position) const;
		void set_pet_panel(bool open);
		void change_pet_tab(uint16_t tabid);
		// 2026-11-26：机器人 / 神秘装备栏底部展开按钮（仿宠物面板开合）。
		void set_android_panel(bool open);
		void set_mystic_panel(bool open);
		// 宠物装备面板当前绘制原点（迁移后挂在机器人 UI 上）。
		Point<int16_t> pet_draw_origin() const;
		// 本格对当前角色是否存在（不可用 = 原生对该格逐像素改色，见 evidence §6）。
		bool slot_available(EquipSlot::Id slot) const;
		// 从底图裁出可判定槽位的改色版本，与 TINTABLE_SLOTS 一一对应。
		void build_disabled_cells();

		// 宠物装备面板：页内 bodypart ↔ 图标
		uint8_t current_pet_tab_index() const;
		void load_pet_icons();
		void update_pet_slot(int16_t bodypart);
		int16_t pet_bodypart_by_position(Point<int16_t> cursorpos) const;
		int32_t pet_equipped_itemid(int16_t bodypart) const;
		void show_pet_equip_tooltip(int16_t bodypart);

		class EquipIcon : public Icon::Type
		{
		public:
			EquipIcon(EquipSlot::Id source, bool cash = false);

			void drop_on_stage() const override;
			void drop_on_equips(EquipSlot::Id slot) const override;
			bool drop_on_items(InventoryType::Id tab, EquipSlot::Id eqslot, int16_t slot, bool equip) const override;
			void drop_on_bindings(Point<int16_t>, bool) const override {}
			void set_count(int16_t) override {}
			Icon::IconType get_type() override;

		private:
			EquipSlot::Id source;
			bool cash;  // 2026-11-30：现金装卸载需发镜像 wire -(BP+100)
		};

		// 宠物装备图标：卸下走 UnequipPetItemPacket（原始负槽）。
		class PetEquipIcon : public Icon::Type
		{
		public:
			explicit PetEquipIcon(int16_t bodypart);

			void drop_on_stage() const override;
			void drop_on_equips(EquipSlot::Id) const override {}
			bool drop_on_items(InventoryType::Id tab, EquipSlot::Id eqslot, int16_t slot, bool equip) const override;
			void drop_on_bindings(Point<int16_t>, bool) const override {}
			void set_count(int16_t) override {}
			Icon::IconType get_type() override { return Icon::IconType::EQUIP; }

		private:
			int16_t bodypart;
		};

		enum Buttons : uint16_t
		{
			BT_CLOSE = 0,
			BT_SLOT,
			BT_SHOP,
			BT_PET_SHOW,
			BT_PET_HIDE,
			BT_PET_TAB0,
			BT_PET_TAB1,
			BT_PET_TAB2,
			BT_PET_TABE,
			// 机器人 / 神秘装备栏开合（原生 BtArcEqp / BtAutEqp 资源，底部）。
			BT_ANDROID_SHOW,
			BT_ANDROID_HIDE,
			BT_MYSTIC_SHOW,
			BT_MYSTIC_HIDE
		};

		const Inventory& inventory;

		EnumMap<EquipSlot::Id, Point<int16_t>> iconpositions;
		EnumMap<EquipSlot::Id, std::unique_ptr<Icon>> icons;

		// 骑兽技能：String.nx/Skill.img/0001004 = 「骑兽技能」（evidence §7）。
		static constexpr int32_t TAMING_SKILL = 1004;
		// 本包拿得出运行期判据的槽位；POCKET 等无判据 → 不改色，
		// 判据缺口记在 evidence/r27-b3-equip/README.md §7。
		static constexpr std::array<EquipSlot::Id, 3> TINTABLE_SLOTS = {
			EquipSlot::Id::TAMEDMOB, EquipSlot::Id::SADDLE, EquipSlot::Id::SHIELD };

		// 底图 + 由它裁出的「不可用」改色格（与 TINTABLE_SLOTS 平行）。
		// 原生没有第二张 disabled 美术：不可用槽是同一张 backgrnd 的按格改色。
		Texture backgrnd_tex;
		Point<int16_t> bg_origin;
		std::vector<MemoryTexture> disabled_cells;

		// 宠物面板（Equip/pet）的不可用格：orange-wz 取出的 WZ 底图 5 个目标格全是
		// 蓝底 (187,204,221)，原生截图里对应的粉格 (204,153,170) 是运行期按格逐像素
		// 改色（与主窗 disabled 完全同构，见 tools/_pet_boundary.py / _pet_exact_rects.py）。
		// 坐标是 canvas 局部像素（origin=(0,0)），step 33、格 32x32：
		// 宠物HP(46,11) / 宠物MP(112,11) / 宠物装备(112,77) / 宠物戒指1(79,110) / 宠物戒指2(112,110)。
		static constexpr std::array<TintedRect, 5> PET_TINT_CELLS = {{
			{ 46, 11, 32, 32 }, { 112, 11, 32, 32 }, { 112, 77, 32, 32 },
			{ 79, 110, 32, 32 }, { 112, 110, 32, 32 } }};
		std::vector<MemoryTexture> pet_disabled_cells;
		void build_pet_disabled_cells();
		// 当前宠物页是否召唤了宠物；未召唤 → 该页宠物相关格不可用（原生截图即此态）。
		bool pet_slot_available() const;
		// 2026-12-06 按原生两套判据：每格是否转粉(HP/MP按第1只宠,装备格按当前页该槽空)。
		bool pet_cell_unavailable(size_t index) const;

		EquipSlot::Id selected_eqslot = EquipSlot::Id::NONE;

		// 2026-11-26：机器人 / 神秘装备栏底部展开态（默认收起，点按钮展开）。
		bool android_panel_open = false;
		// 2026-11-28：神秘装备槽恢复默认可见（吸附角色装备栏左侧）。
		// 11-26 改成按钮开合+默认收起后用户报「神秘/机器人槽都不显示了」。
		// 机器人仍由底栏按钮开合（默认收起）；神秘回到常驻，收起逻辑保留给按钮。
		bool mystic_panel_open = true;
		// 侧栏定位缓存：sync_side_panels() 写，宠物绘制/命中读（UIElement::position 为 protected）。
		Point<int16_t> android_panel_pos = Point<int16_t>(0, 0);
		Point<int16_t> mystic_panel_pos = Point<int16_t>(0, 0);

		// 宠物装备面板（Equip/pet）显隐 + 溢出后的命中区
		bool pet_panel_open = false;
		// 实测（evidence/w7-equip §7）：参考截图里三页签全是 disabled 美术（灰底灰数字，mae 0.0），
		// 该帧应为「未召唤宠物」态 → 默认不高亮，点击后才把当前页换成 normal 美术（彩底红数字）。
		uint16_t pet_tab = 0xFFFF;
		Texture pet_backgrnd;
		Point<int16_t> pet_panel_pos;
		Point<int16_t> base_dimension;
		Point<int16_t> expanded_dimension;

		// key = BodyPart 绝对值（21..48）；仅当前页装载。
		std::unordered_map<int16_t, std::unique_ptr<Icon>> pet_icons;
		int16_t selected_pet_bodypart = 0;
	};
}