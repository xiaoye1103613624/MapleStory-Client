//////////////////////////////////////////////////////////////////////////////////
//	UIAndroidEquip — 192 原生机器人栏（侧栏形态）
//
//	证据：Angel CAndroidTab::InitEquipItem @0x1202630；槽位名 = BodyPart 1200–1206。
//	资源：Equip/backgrnd2（页签色板）+ Equip/Android/backgrnd（人影叠层，非独立窗框）。
//	定位：跟随 UIEquipInventory，顶对齐横排第二位（神秘 | 本窗 | 角色 | 图腾）。
//	心脏 HEART(61)：从 Addon 分流到本窗底栏空格（192 主栏 35 水印贴近 Android 区）。
////////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"

#include "../../Character/Inventory/Inventory.h"
#include "../../Character/Look/EquipSlot.h"
#include "../../Graphics/Texture.h"

#include <array>
#include <memory>

namespace ms
{
	class UIAndroidEquip : public UIElement
	{
	public:
		static constexpr Type TYPE = UIElement::Type::ANDROIDEQUIP;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIAndroidEquip(const Inventory& inventory);

		void draw(float inter) const override;
		void toggle_active() override;
		bool send_icon(const Icon& icon, Point<int16_t> position) override;
		void doubleclick(Point<int16_t> position) override;
		bool is_in_range(Point<int16_t> cursorpos) const override;
		Cursor::State send_cursor(bool pressed, Point<int16_t> position) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		UIElement::Type get_type() const override;

		void modify(int16_t pos, int8_t mode, int16_t arg);

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		// 2026-12-15：机器人可穿戴装备只有 2 类（官方/小册子口径）：
		//   166xxxx 机器人本体 → ANDROID1(1200)；167xxxx 机械心脏 → HEART(61)。
		// 1201..1206 是原生 UI 复用角色装备槽画布的占位（烤着帽子/披风/衣服字），
		// 无任何道具号段映射，玩家穿不进去——收敛掉，只留 2 个真实槽，与号段配套一致。
		static constexpr size_t ANDROID_COUNT = 1;
		static constexpr size_t SLOT_COUNT = 2;
		static constexpr size_t HEART_INDEX = 1;

		static constexpr std::array<EquipSlot::Id, SLOT_COUNT> SLOTS = {
			EquipSlot::Id::ANDROID1,	// 166xxxx 机器人本体
			EquipSlot::Id::HEART		// 167xxxx 机械心脏
		};

		static constexpr int16_t CELL_W = 40;
		static constexpr int16_t CELL_H = 39;
		// 2026-12-13 真机微调：整体装备格上移一格高(39) + 左移半格宽(20)。
		// 统一偏移，底图/图标/命中/兜底四处同源，禁止单点硬编码。
		static constexpr int16_t SLOT_OFFSET_X = -CELL_W / 2;	// -20
		static constexpr int16_t SLOT_OFFSET_Y = -CELL_H;		// -39
		// 2026-12-13：40x39 槽位画布里，顶部 y=0..14 是标签文字，
		// 32x32 图标凹槽局部左上约 (4,15)（orange-wz 导 Equip/Equip/Slots/1 放大实测）。
		// 图标必须落进凹槽，而不是画布左上角。
		static constexpr int16_t ICON_INSET_X = 4;
		static constexpr int16_t ICON_INSET_Y = 15;

		class AndroidIcon : public Icon::Type
		{
		public:
			AndroidIcon(EquipSlot::Id source);

			void drop_on_stage() const override {}
			void drop_on_equips(EquipSlot::Id slot) const override;
			bool drop_on_items(InventoryType::Id tab, EquipSlot::Id eqslot, int16_t slot, bool equip) const override;
			void drop_on_bindings(Point<int16_t>, bool) const override {}
			void set_count(int16_t) override {}
			Icon::IconType get_type() override;

		private:
			EquipSlot::Id source;
		};

		void load_icons();
		void update_slot(EquipSlot::Id slot);
		EquipSlot::Id slot_by_position(Point<int16_t> position) const;
		void show_equip(EquipSlot::Id slot);
		void clear_tooltip();
		void close_with_host();

		const Inventory& inventory;
		Texture shell;			// Equip/backgrnd2
		Texture backgrnd;		// Android/backgrnd 叠层
		Point<int16_t> overlay_off;	// 叠层相对色板 TL
		// 2026-12-13 坐标语义（不再用历史"87,6 局部格点"）：
		// cells[i] = 真画布origin - 锚点origin = co - so，是【贴图 draw_pos 相对面板原点】。
		// draw 期 slot_frames[i].draw(position + cells[i])，视觉左上 = position - so（板内）。
		// icon_cells[i] = cells[i] + (ICON_INSET_X, ICON_INSET_Y)，是 32x32 图标/命中格位（凹槽内）。
		std::array<Point<int16_t>, SLOT_COUNT> cells{};
		std::array<Point<int16_t>, SLOT_COUNT> icon_cells{};
		std::array<Texture, SLOT_COUNT> slot_frames;	// Slots/%d；1×1 锚点 resolve 后为真实 40x39 画布
		// 官方形态（IDA CAndroidTab::InitEquipItem @0x1202cb9 遍历 1200..1206）：
		// 1200..1205 是 1x1 _inlink 锚点，指向 Equip/Equip/Slots/N 的真画布；
		// anchor_origin 保留锚点自身 origin so（视觉落点基准 = position - so）；
		// resolved_frame 标记该槽是否成功 resolve 到真画布。
		std::array<Point<int16_t>, ANDROID_COUNT> anchor_origin{};
		std::array<bool, ANDROID_COUNT> resolved_frame{};
		std::array<std::unique_ptr<Icon>, SLOT_COUNT> icons;
		EquipSlot::Id selected_slot = EquipSlot::Id::NONE;
	};
}
