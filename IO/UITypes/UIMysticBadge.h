//////////////////////////////////////////////////////////////////////////////////
//	UIMysticBadge — 神秘徽章装备栏（2026-11-22 native-engine-full-parity）
//
//	底板：UIWindow.img/MysticBadge/backgrnd（由 assets/ui/mystic_badge/panel_base.png
//	经 orange-wz set_png 入库，187×340）。
//
//	版式（assets/ui/mystic_badge/README.md）：
//	  槽 0..2 上排 (18,149)/(68,149)/(118,149) 约 48×82
//	  槽 3..5 下排 (18,239)/(68,239)/(118,239)
//
//	wire：MYSTIC1..6 = -70..-75（见 EquipSlot.h）。
//	定位：跟随 UIEquipInventory；顶对齐横排最左（神秘|机器人|角色|辅助）。
//
//	2026-12-02 PLAN-ARCANE 全套接入（官方 ArcEquip 机制借鉴，本端扩展）：
//	  · 200 级门槛入口 + 服务端二次校验（不信任客户端）；
//	  · 锁槽用官方 disablebox(48×84) + 锁图标，解锁槽用 box(48×84)；
//	  · 解锁进度用 guage（逐格填充），升级/解锁按钮用官方 button:enchant 四态；
//	  · 资源复用已入库的 UIArcaneForce.img/ArcEquip 节点，不走通用壳（缺件才 diag_once 降级）。
//	  · 官方 192 无神秘徽章系统，门槛规则按参考图 200 级 + ArcEquip 机制设计（非照搬原生）。
////////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"
#include "../Components/MapleButton.h"

#include "../../Character/Inventory/Inventory.h"
#include "../../Character/Look/EquipSlot.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"

#include <array>
#include <memory>
#include <string>

namespace ms
{
	class UIMysticBadge : public UIElement
	{
	public:
		static constexpr Type TYPE = UIElement::Type::MYSTICBADGE;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIMysticBadge(const Inventory& inventory);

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
		static constexpr size_t SLOT_COUNT = 6;

		static constexpr std::array<EquipSlot::Id, SLOT_COUNT> SLOTS = {
			EquipSlot::Id::MYSTIC1,
			EquipSlot::Id::MYSTIC2,
			EquipSlot::Id::MYSTIC3,
			EquipSlot::Id::MYSTIC4,
			EquipSlot::Id::MYSTIC5,
			EquipSlot::Id::MYSTIC6
		};

		static constexpr std::array<Point<int16_t>, SLOT_COUNT> CELLS = {
			Point<int16_t>(18, 149), Point<int16_t>(68, 149), Point<int16_t>(118, 149),
			Point<int16_t>(18, 239), Point<int16_t>(68, 239), Point<int16_t>(118, 239)
		};

		static constexpr int16_t CELL_W = 48;
		static constexpr int16_t CELL_H = 82;

		class MysticIcon : public Icon::Type
		{
		public:
			MysticIcon(EquipSlot::Id source);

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

		// 2026-12-02 PLAN-ARCANE
		void load_arcaneforce_nodes(nl::node arc);  // 从 ArcEquip 读 box/disablebox/guage/button:enchant
		void refresh_mystic_state();                // 从 UIForceState 同步解锁掩码/门槛/进度
		bool slot_unlocked(size_t index) const;     // 本地等级门 + 服务端解锁掩码
		void show_gate_hint();                      // 等级不足/锁槽提示（聊天栏系统消息）

		// 按钮 id（沿用 UIForce 段位之后，避免与装备栏按钮冲突）
		enum Buttons : uint16_t
		{
			BtEnchant = 1500   // 官方 button:enchant：解锁/升级下一个槽
		};

		const Inventory& inventory;
		Texture backgrnd;
		std::array<std::unique_ptr<Icon>, SLOT_COUNT> icons;
		EquipSlot::Id selected_slot = EquipSlot::Id::NONE;

		// ArcEquip 原生节点（UIArcaneForce.img/ArcEquip；本端 live 已有真像素）
		Texture box;                 // 正常槽框 48×84
		Texture disablebox;          // 锁槽框 48×84
		std::array<Texture, 3> guage; // 解锁进度（逐格填充）
		bool has_box = false;
		bool has_disablebox = false;
		bool has_guage = false;

		// 门槛文案（参考图「200级可解锁」；Text 渲染避免额外资源导入）
		Text gate_text;

		// 解锁状态（来自 UIForceState，服务端权威）
		int32_t unlock_mask = 0;
		int32_t level_gate = 200;
		int32_t progress = 0;
	};
}
