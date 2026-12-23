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
#include "UIStorage.h"

#include <nlnx/nx.hpp>
#include <string>

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../Components/AreaButton.h"
#include "UIDelivery.h"
#include "UISoftKey.h"
#include "UINotice.h"
#include "UIItemInventory.h"
#include "UIStoreBank.h"
#include "../../Data/ItemData.h"
#include "../../Gameplay/Stage.h"
#include "../../Character/Look/CharLook.h"
#include "../../Net/Packets/StoragePackets.h"
#include "../../Util/Locale.h"
#include "../../Util/Misc.h"
#include "../../Util/UiAssetResolve.h"

namespace ms
{
	UIStorage::UIStorage() : UIElement(Point<int16_t>(200, 20), Point<int16_t>(348, 360)),
		capacity(0), meso(0),
		// 金币数字画在背景烘焙的白色金币框上，须用深色字（原 WHITE 字在白框上不可见）
		mesolabel(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK, Color::Name::WHITE)
	{
		// 四源对照 A3 修复：v83 仓库真身是 UIWindow.img/Trunk（orange-wz 实测
		// backgrnd 463×318），本包根下没有 Storage.img。按钮坐标从 Angel v83
		// CTrunkDlg::OnCreate@0x7c618e 逐字取：BtSort(154,55)/BtInCoin(236,294)/
		// BtOutCoin(5,294)。关闭钮仍共用描边 X（原生走系统 X，非 Trunk/BtExit）。
		nl::node storage = nl::nx::UI["UIWindow.img"]["Trunk"];
		if (storage["backgrnd"])
			sprites.emplace_back(Sprite(storage["backgrnd"], Point<int16_t>(0, 0)));

		// 原生 Trunk 控件素材（orange-wz 导出，见 evidence/）。IDEO 取证见 ida-trunk.md。
		// select 162×35 行选中框 / en 199×35 条目框：原生 draw 用它们框住道具行，
		// 我方此前完全没用 → 只剩浅蓝底板观感，即用户反馈的"样式错误"。
		if (storage["select"]) { select_tex = Texture(storage["select"]); has_select = true; }
		if (storage["en"]) { entry_tex = Texture(storage["en"]); has_entry = true; }
		// 空格 X：Trunk/disabled 缺则回退 Item/disabled（MinMS .cpp:143-151）
		nl::node dis = storage["disabled"];
		if (!dis) dis = nl::nx::UI["UIWindow.img"]["Item"]["disabled"];
		if (dis) { disabled_slot = Texture(dis); has_disabled = true; }
		if (storage["Tab"] && storage["Tab"]["enabled"] && storage["Tab"]["disabled"])
		{
			bool all = true;
			for (int i = 0; i < 5; i++)
			{
				nl::node en = storage["Tab"]["enabled"][i];
				nl::node dis = storage["Tab"]["disabled"][i];
				if (en) tab_enabled[i] = Texture(en); else all = false;
				if (dis) tab_disabled[i] = Texture(dis); else all = false;
			}
			has_tabs = all;
		}
		// 页签底片用 Item/New/Tab0(灰)/Tab1(粉 plate)，与 MinMS 正确实现一致。
		nl::node item_new = nl::nx::UI["UIWindow.img"]["Item"]["New"];
		if (item_new["Tab0"] && item_new["Tab1"])
		{
			bool all = true;
			for (int i = 0; i < 5; i++)
			{
				nl::node p0 = item_new["Tab0"][i];
				nl::node p1 = item_new["Tab1"][i];
				if (p0) tab_plate_idle[i] = Texture(p0); else all = false;
				if (p1) tab_plate_selected[i] = Texture(p1); else all = false;
			}
			has_tab_plates = all;
		}

		// 按钮坐标：083 IDA OnCreate@0x7C618E 权威（COM Invoke a4=x/a5=y，见第七轮取证）。
		//   id2 退出(154,15) / id1000 掏出(154,35) / id1001 保管(384,15)
		//   id1002 排列(154,55) / id1003 取钱(5,294) / id1004 存钱(236,294)
		// 上一轮误用 MinMS 1.3× 坐标 (189,63)/(12,295)/(242,295) 导致按钮偏位，已更正。
		struct BtnDef { Buttons id; const char* name; Point<int16_t> pos; };
		const BtnDef defs[] = {
			{ BtClose,   "BtExit",    Point<int16_t>(154, 15) },
			{ BtGet,     "BtGet",     Point<int16_t>(154, 35) },
			{ BtArrange, "BtSort",    Point<int16_t>(154, 55) },
			{ BtPut,     "BtPut",     Point<int16_t>(384, 15) },
			{ BtOutCoin, "BtOutCoin", Point<int16_t>(5, 294) },
			{ BtInCoin,  "BtInCoin",  Point<int16_t>(236, 294) },
		};
		for (const auto& d : defs)
			try_maple_btn(buttons, d.id, storage[d.name], d.pos, "UIStorage");

		// 5 个分类页签命中区（装备/消耗/设置/其它/特殊），与 draw 的绘制坐标一致：
		// x=236+i*44, y=93, 34×18。用 AreaButton 走统一按钮命中，确保点击一定生效
		//（此前仅 send_cursor 手动判定，遇 "分类下无物品" 时表现得像点不动）。
		for (int i = 0; i < TAB_COUNT; i++)
			buttons[static_cast<uint16_t>(BtTab0 + i)] = std::make_unique<AreaButton>(
				Point<int16_t>(static_cast<int16_t>(236 + i * 44), 93),
				Point<int16_t>(44, 23));

		// P1 窗口位置：原生仓库在屏幕居中。此前写死 (200,20) 且默认 SavedPosClamped
		// 策略不居中 → 固定在左上角。改为 Center 策略 + 立即居中（同 UINotice/MinMS）。
		set_layout_policy(LayoutPolicy::Center);
		center_on_screen();

		// mesolabel 有三个写入点（ctor 初值 + 两条包回调），全都带数据 => 走活文案，
		// 不进绑定表；三处用同一个键，切语言时靠下一次包更新或 ctor 重取自然换新。
		mesolabel.change_text(Locale::format("storage.meso", "0"));
	}

	// 单格行卡片：按 083 IDA 绝对坐标绘制（非 MinMS、非背景猜测）。
	void UIStorage::draw_row_card(int16_t bgX, int16_t iconX, int16_t nameX, int16_t lineY,
	                              int32_t itemid, int16_t count, bool show_count, bool selected) const
	{
		// 底图/选中框：IDA sprite draw (bgX, lineY-20)，选中 select / 普通 en
		if (selected && has_select)
			select_tex.draw(position + Point<int16_t>(bgX, static_cast<int16_t>(lineY - 20)));
		if (itemid == 0)
		{
			if (has_disabled)
				disabled_slot.draw(position + Point<int16_t>(bgX, static_cast<int16_t>(lineY - 20)));
			return;
		}
		const ItemData& data = ItemData::get(itemid);
		// 图标：IDA (iconX, lineY+14)
		const Texture& icon = data.get_icon(false);
		if (icon)
			icon.draw(position + Point<int16_t>(iconX, static_cast<int16_t>(lineY + 14)));
		// 名称：IDA (nameX, lineY-19)
		Text name(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, data.get_name());
		name.draw(position + Point<int16_t>(nameX, static_cast<int16_t>(lineY - 19)));
		// 数量：IDA sub_988345 Charset，位于名称右侧
		if (show_count && count > 1)
		{
			Text qty(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::BLACK);
			qty.change_text(std::to_string(count));
			qty.draw(position + Point<int16_t>(static_cast<int16_t>(nameX + 100), static_cast<int16_t>(lineY - 19)));
		}
	}

	void UIStorage::draw(float alpha) const
	{
		// 083 原生 CTrunkDlg::OnCreate@0x7C618E 实证（trunk-layout-权威.md）：
		// 背景 backgrnd 已烘焙米色头像框 + 浅蓝行框；原生 6 按钮 + 1 CCtrlTab(5页签) + 2 ScrollBar。
		// 页签/按钮均为自绘贴图（中文烘焙在 IMG 里）。IDA 无页签逐项坐标（CCtrlTab 内部自绘），
		// 本端按原生视觉落位拼装：5 页签横排在右上面板米色框内（见合成预览校验），不再与 id2 按钮撞车。
		UIElement::draw_sprites(alpha);

		// 运行时人偶：左上 NPC + 右上角色 CharLook。脚底对齐背景烘焙的阴影中心
		//（orange-wz 背景 PNG 像素实测：左 (20,75) / 右 (247,74)，见第七轮取证）。
		// 上一轮画在 y=60 导致人物悬空在阴影上方，已按阴影中心校正。
		if (has_npc)
			npc.draw(DrawArgument(position + Point<int16_t>(20, 75)));
		const CharLook& look = Stage::get().get_player().get_look();
		look.draw(position + Point<int16_t>(247, 74), false, Stance::Id::STAND1, Expression::Id::DEFAULT);

		// 5 个分类页签：装备/消耗/设置/其它/特殊 —— MinMS 正确布局（用户确认在右侧）。
		// 右列 x=236+i*44, y=93（PUT 按钮下方、列表上方）；底片 Item/New/Tab1(粉选中)/Tab0(灰)，
		// 文字 Trunk/Tab/enabled(选中)/disabled(未选中) 居中叠在底片上。左列仓库无页签。
		// 参考端页签是圆角立体底片（原生 Item/New/Tab0|Tab1 34×18 带渐变边框）；
		// 按参考端观感放大到 44×23 绘制，文字居中叠上，5 个紧密排列。
		constexpr int16_t TAB_W = 44;
		constexpr int16_t TAB_H = 23;
		for (int i = 0; i < 5; i++)
		{
			const bool sel = (i == active_tab);
			Point<int16_t> tl = position + Point<int16_t>(static_cast<int16_t>(236 + i * TAB_W), 93);
			if (has_tab_plates)
			{
				const Texture& plate = sel ? tab_plate_selected[i] : tab_plate_idle[i];
				plate.draw(DrawArgument(tl, Point<int16_t>(TAB_W, TAB_H)));
			}
			if (has_tabs)
			{
				const Texture& label = sel ? tab_enabled[i] : tab_disabled[i];
				Point<int16_t> ld = tl + Point<int16_t>((TAB_W - label.get_dimensions().x()) / 2,
				                                       (TAB_H - label.get_dimensions().y()) / 2);
				label.draw(ld);
			}
		}

		// 083 IDA 权威：左列存入 5 行（Y=107 起）、右列取出 4 行（Y=147 起），step40。
		// 绝对 x：左 底图/图标/名称 = 44/9/50，右 = 273/238/279。
		for (int i = 0; i < LEFT_ROWS; i++)
		{
			int16_t lineY = static_cast<int16_t>(LEFT_Y0 + i * ROW_STEP);
			int idx = storage_offset + i;
			if (idx >= 0 && idx < static_cast<int>(stored.size()))
			{
				const StoredItem& si = stored[idx];
				draw_row_card(LEFT_BG_X, LEFT_ICON_X, LEFT_NAME_X, lineY,
				              si.itemid, si.quantity, si.type != InventoryType::Id::EQUIP,
				              idx == selected_slot);
			}
			else
				draw_row_card(LEFT_BG_X, LEFT_ICON_X, LEFT_NAME_X, lineY, 0, 0, false, false);
		}
		for (int i = 0; i < RIGHT_ROWS; i++)
		{
			int16_t lineY = static_cast<int16_t>(RIGHT_Y0 + i * ROW_STEP);
			int ridx = inventory_offset + i;
			if (ridx >= 0 && ridx < static_cast<int>(inventory_items.size()))
			{
				const InvItem& iv = inventory_items[ridx];
				draw_row_card(RIGHT_BG_X, RIGHT_ICON_X, RIGHT_NAME_X, lineY,
				              iv.itemid, iv.count, active_tab != 0, ridx == inventory_selection);
			}
			else
				draw_row_card(RIGHT_BG_X, RIGHT_ICON_X, RIGHT_NAME_X, lineY, 0, 0, false, false);
		}

		mesolabel.draw(position + Point<int16_t>(16, 300));

		UIElement::draw_buttons(alpha);
	}

	void UIStorage::update()
	{
	}

	void UIStorage::doubleclick(Point<int16_t> cursorpos)
	{
		Point<int16_t> off = cursorpos - position;
		// 左列双击 = 取出仓库物品
		int16_t slot = slot_by_position(off);
		if (slot >= 0)
		{
			int idx = storage_offset + slot;
			if (idx >= 0 && idx < static_cast<int>(stored.size()))
			{
				const StoredItem& si = stored[idx];
				selected_slot = idx;
				StorageTakePacket(si.type, si.slot).dispatch();
			}
			return;
		}
		// 右列双击 = 存入背包物品
		if (off.x() >= RIGHT_ICON_X && off.x() <= RIGHT_ICON_X + 170 &&
		    off.y() >= RIGHT_Y0 - 20 && off.y() < RIGHT_Y0 - 20 + RIGHT_ROWS * ROW_STEP)
		{
			int16_t row = static_cast<int16_t>((off.y() - (RIGHT_Y0 - 20)) / ROW_STEP);
			int idx = inventory_offset + row;
			if (idx >= 0 && idx < static_cast<int>(inventory_items.size()))
			{
				const InvItem& iv = inventory_items[idx];
				inventory_selection = idx;
				StorageStorePacket(iv.slot, iv.itemid, iv.count).dispatch();
			}
		}
	}

	Cursor::State UIStorage::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 页签命中已改为 AreaButton，走 UIElement::send_cursor 统一按钮分派。
		Cursor::State st = UIElement::send_cursor(clicked, cursorpos);
		if (!clicked || !active)
			return st;
		Point<int16_t> off = cursorpos - position;
		// 左列仓库行命中
		int16_t slot = slot_by_position(off);
		if (slot >= 0)
		{
			selected_slot = storage_offset + slot;
			inventory_selection = -1;
			LOG(LOG_DEBUG, "UIStorage: select storage row=" << selected_slot);
			return st;
		}
		// 右列玩家背包行命中
		if (off.x() >= RIGHT_ICON_X && off.x() <= RIGHT_ICON_X + 170 &&
		    off.y() >= RIGHT_Y0 - 20 && off.y() < RIGHT_Y0 - 20 + RIGHT_ROWS * ROW_STEP)
		{
			int16_t row = static_cast<int16_t>((off.y() - (RIGHT_Y0 - 20)) / ROW_STEP);
			inventory_selection = inventory_offset + row;
			selected_slot = -1;
			LOG(LOG_DEBUG, "UIStorage: select inventory row=" << inventory_selection);
		}
		return st;
	}

	const StoredItem* UIStorage::selected_item() const
	{
		if (selected_slot >= 0 && selected_slot < static_cast<int>(stored.size()))
			return &stored[selected_slot];
		return nullptr;
	}

	UIElement::Type UIStorage::get_type() const
	{
		return TYPE;
	}

	Button::State UIStorage::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
			case BtGet:    // id1000 掏出道具 — 取选中槽（同双击语义，ida-trunk.md case1000→mode4）
			{
				if (const StoredItem* si = selected_item())
					StorageTakePacket(si->type, si->slot).dispatch();
				break;
			}
			case BtPut:    // id1001 道具保管 — 存右列选中背包物
			{
				if (inventory_selection >= 0 && inventory_selection < static_cast<int>(inventory_items.size()))
				{
					const InvItem& iv = inventory_items[inventory_selection];
					StorageStorePacket(iv.slot, iv.itemid, iv.count).dispatch();
				}
				break;
			}
			case BtArrange:  // id1002 道具排列/整理
				StorageArrangePacket().dispatch();
				break;
			case BtOutCoin:  // id1003 取钱（正）
				prompt_meso(false);
				break;
			case BtInCoin:   // id1004 存钱（负）
				prompt_meso(true);
				break;
			case BtClose:
				StorageClosePacket().dispatch();
				deactivate();
				break;
			case BtTab0:
			case BtTab1:
			case BtTab2:
			case BtTab3:
			case BtTab4:
				change_tab(static_cast<int16_t>(buttonid - BtTab0));
				return Button::State::PRESSED;
		}
		return Button::State::NORMAL;
	}

	void UIStorage::set_storage(uint8_t slots, int64_t m, std::vector<StoredItem> items)
	{
		capacity = slots;
		meso = m;
		stored_all = std::move(items);
		stored = stored_all;
		active_tab = 0;
		refresh_inventory_items();  // 开窗即刷右列玩家背包
		mesolabel.change_text(Locale::format("storage.meso", std::to_string(meso)));
	}

	void UIStorage::update_items(uint8_t slots, std::vector<StoredItem> items)
	{
		capacity = slots;
		stored_all = std::move(items);
		stored = stored_all;
		refresh_inventory_items();  // 存取后背包也变了，同步右列
	}

	// 右列玩家背包：按当前页签从本地 Inventory 逐格读（照搬 MinMS refresh_inventory_tab）
	// 页签 0=装备/1=消耗/2=设置/3=其它/4=特殊 → InventoryType EQUIP/USE/SETUP/ETC/CASH
	void UIStorage::refresh_inventory_items()
	{
		inventory_items.clear();
		InventoryType::Id tab = static_cast<InventoryType::Id>(active_tab + 1); // EQUIP=1..CASH=5
		const Inventory& inv = Stage::get().get_player().get_inventory();
		uint8_t slots = inv.get_slotmax(tab);
		for (int16_t s = 1; s <= slots; s++)
		{
			int32_t iid = inv.get_item_id(tab, s);
			if (iid == 0) continue;
			int16_t cnt = (tab == InventoryType::Id::EQUIP) ? 1 : inv.get_item_count(tab, s);
			inventory_items.push_back({ iid, cnt, s });
		}
		inventory_offset = 0;
		inventory_selection = -1;
	}

	// 页签切换只影响右列玩家背包（MinMS 语义）；左列仓库保持服务端全量。
	void UIStorage::change_tab(int16_t idx)
	{
		if (idx < 0 || idx >= TAB_COUNT) return;
		active_tab = idx;
		refresh_inventory_items();
	}

	void UIStorage::set_meso(uint8_t slots, int64_t m)
	{
		capacity = slots;
		meso = m;
		mesolabel.change_text(Locale::format("storage.meso", std::to_string(meso)));
	}

	void UIStorage::show_error(uint8_t code)
	{
		// s9 仓库错误码：0x0A 满 / 0x0B 已满 / 0x0C 未开启 / 0x11 交易中 / 0x10 其它
		LOG(LOG_WARNING, "Storage error code: 0x" << std::hex << static_cast<int>(code));
	}

	// 照搬 UIShop::reset (UIShop.cpp:718-719)：Npc/<7位id>.img/stand/0
	void UIStorage::set_npc(int32_t npcid)
	{
		std::string strid = string_format::extend_id(npcid, 7);
		npc = Texture(entity::node("Npc", strid + ".img")["stand"]["0"]);
		has_npc = static_cast<bool>(npc);
	}

	Point<int16_t> UIStorage::slot_pos(int16_t slot) const
	{
		// 左列仓库 8 行
		return Point<int16_t>(LEFT_ICON_X, static_cast<int16_t>(LEFT_Y0 + slot * ROW_STEP));
	}

	int16_t UIStorage::slot_by_position(Point<int16_t> pos) const
	{
		// 左列仓库：x≈8..170, y=87 起 8 行 step20；返回行索引（与 draw 共用常量）
		if (pos.x() >= LEFT_ICON_X && pos.x() <= LEFT_ICON_X + 170 &&
		    pos.y() >= LEFT_Y0 - 20 && pos.y() < LEFT_Y0 - 20 + LEFT_ROWS * ROW_STEP)
			return static_cast<int16_t>((pos.y() - (LEFT_Y0 - 20)) / ROW_STEP);
		return -1;
	}

	void UIStorage::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape) {
			StorageClosePacket().dispatch();
			deactivate();
			return;
		}
		if (!pressed) return;
		if (keycode == 'X' || keycode == 'x') {
			StorageClosePacket().dispatch();
			deactivate();
			return;
		}
		if (keycode == 'A' || keycode == 'a')
			StorageArrangePacket().dispatch();
		else if (keycode == 'I' || keycode == 'i')
			prompt_meso(true);
		else if (keycode == 'O' || keycode == 'o')
			prompt_meso(false);
		else if (keycode == 'T' || keycode == 't') {
			if (const StoredItem* si = selected_item()) {
				StorageTakePacket(si->type, si->slot).dispatch();
				LOG(LOG_DEBUG, "UIStorage: Take selected slot=" << si->slot);
			} else {
				
			}
		} else if (keycode == 'P' || keycode == 'p') {
			int16_t inv_slot = 0;
			InventoryType::Id inv_tab = InventoryType::Id::NONE;
			int32_t itemid = 0;
			if (auto inv = UI::get().get_element<UIItemInventory>()) {
				inv_slot = inv->get_selected_slot();
				inv_tab = inv->get_tab();
				if (inv_slot > 0)
					itemid = Stage::get().get_player().get_inventory().get_item_id(inv_tab, inv_slot);
			}
			if (inv_slot > 0 && itemid > 0) {
				int16_t quantity = Stage::get().get_player().get_inventory().get_item_count(inv_tab, inv_slot);
				if (quantity <= 0)
					quantity = 1;
				StorageStorePacket(inv_slot, itemid, quantity).dispatch();
				LOG(LOG_DEBUG, "UIStorage: store slot=" << inv_slot << " id=" << itemid);
			}
		} else if (keycode == 'D' || keycode == 'd') {
			auto ui = UI::get().get_element<UIDelivery>();
			if (!ui) ui = UI::get().emplace<UIDelivery>();
			else if (!ui->is_active()) ui->makeactive();
		} else if (keycode == 'F' || keycode == 'f') {
			auto ui = UI::get().get_element<UIStoreBank>();
			if (!ui) ui = UI::get().emplace<UIStoreBank>();
			else if (!ui->is_active()) ui->makeactive();
		}
	}

	void UIStorage::prompt_meso(bool deposit)
	{
		// s9 StorageProcessor case 7: writeLong(meso)，正数=取出、负数=存入。
		// 输入上限取当前持有金币/仓库金币的较大者，避免本地输入超过持有量。
		int64_t limit = deposit
			? Stage::get().get_player().get_inventory().get_meso()
			: meso;
		if (limit <= 0)
			limit = 1;
		UI::get().emplace<UIEnterNumber>(
			Locale::text(deposit ? "storage.deposit_qty" : "storage.withdraw_qty"),
			[deposit](int32_t n) {
				if (n <= 0)
					return;
				StorageMesoPacket(deposit ? -static_cast<int64_t>(n) : static_cast<int64_t>(n)).dispatch();
				LOG(LOG_DEBUG, "UIStorage: meso " << (deposit ? "deposit " : "withdraw ") << n);
			},
			limit > 2147483647LL ? 2147483647 : static_cast<int32_t>(limit),
			1
		);
	}
}
