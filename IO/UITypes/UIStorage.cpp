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
#include "UIDelivery.h"
#include "UISoftKey.h"
#include "UINotice.h"
#include "UIItemInventory.h"
#include "UIStoreBank.h"
#include "../../Data/ItemData.h"
#include "../../Gameplay/Stage.h"
#include "../../Net/Packets/StoragePackets.h"
#include "../../Util/Locale.h"
#include "../../Util/Misc.h"
#include "../../Util/UiAssetResolve.h"

namespace ms
{
	UIStorage::UIStorage() : UIElement(Point<int16_t>(200, 20), Point<int16_t>(348, 360)),
		capacity(0), meso(0),
		mesolabel(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::WHITE, Color::Name::BLACK)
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

		// 按钮坐标：MinMS 正确实现（同源 Journey 客户端，与 083 资源同源 1x WZ 坐标）。
		//   EXIT(155,15) GET(155,35) SORT(189,63) PUT(385,15)
		//   OUT_COIN(12,295) IN_COIN(242,295)
		// 上一轮 IDA COM Invoke 解读 (154,55)/(5,294)/(236,294) 与正确布局有偏差，
		// 以 MinMS 完整自绘实现为准（用户已确认"页签在右侧"+MinMS 参照）。
		struct BtnDef { Buttons id; const char* name; Point<int16_t> pos; };
		const BtnDef defs[] = {
			{ BtClose,   "BtExit",    Point<int16_t>(155, 15) },
			{ BtGet,     "BtGet",     Point<int16_t>(155, 35) },
			{ BtArrange, "BtSort",    Point<int16_t>(189, 63) },
			{ BtPut,     "BtPut",     Point<int16_t>(385, 15) },
			{ BtOutCoin, "BtOutCoin", Point<int16_t>(12, 295) },
			{ BtInCoin,  "BtInCoin",  Point<int16_t>(242, 295) },
		};
		for (const auto& d : defs)
			try_maple_btn(buttons, d.id, storage[d.name], d.pos, "UIStorage");

		// mesolabel 有三个写入点（ctor 初值 + 两条包回调），全都带数据 => 走活文案，
		// 不进绑定表；三处用同一个键，切语言时靠下一次包更新或 ctor 重取自然换新。
		mesolabel.change_text(Locale::format("storage.meso", "0"));
	}

	void UIStorage::draw(float alpha) const
	{
		// 083 原生 CTrunkDlg::OnCreate@0x7C618E 实证（trunk-layout-权威.md）：
		// 背景 backgrnd 已烘焙米色头像框 + 浅蓝行框；原生 6 按钮 + 1 CCtrlTab(5页签) + 2 ScrollBar。
		// 页签/按钮均为自绘贴图（中文烘焙在 IMG 里）。IDA 无页签逐项坐标（CCtrlTab 内部自绘），
		// 本端按原生视觉落位拼装：5 页签横排在右上面板米色框内（见合成预览校验），不再与 id2 按钮撞车。
		UIElement::draw_sprites(alpha);

		// 5 个分类页签：装备/消耗/设置/其它/特殊 —— MinMS 正确布局（用户确认在右侧）。
		// 右列 x=236+i*44, y=93（PUT 按钮下方、列表上方）；底片 Item/New/Tab1(粉选中)/Tab0(灰)，
		// 文字 Trunk/Tab/enabled(选中)/disabled(未选中) 居中叠在底片上。左列仓库无页签。
		for (int i = 0; i < 5; i++)
		{
			const bool sel = (i == active_tab);
			Point<int16_t> tl = position + Point<int16_t>(static_cast<int16_t>(236 + i * 44), 93);
			if (has_tab_plates)
			{
				const Texture& plate = sel ? tab_plate_selected[i] : tab_plate_idle[i];
				plate.draw(tl);
			}
			if (has_tabs)
			{
				const Texture& label = sel ? tab_enabled[i] : tab_disabled[i];
				Point<int16_t> ld = tl + Point<int16_t>((34 - label.get_dimensions().x()) / 2,
				                                       (18 - label.get_dimensions().y()) / 2);
				label.draw(ld);
			}
		}

		// 道具行：原生双列表绘制 sub_7C77EE/sub_7C7C56 实证
		//   存入区 Y=107 起、取出区 Y=147 起，均 +40 步进、<307 终止（各 5 行）。
		//   本端 stored 为仓库物品，落在蓝行框内；图标基准 Y=行Y-20 的 sprite 绘制由
		//   select(162×35)/en(199×35) 行框决定（IDA 无硬编码尺寸）。
		for (const auto& si : stored)
		{
			// 存入区行 Y=107 起 +40 步进；图标/选中框绘制基准 = 行Y-20（权威 §6.3）。
			int16_t row = si.slot % 5;
			int16_t lineY = static_cast<int16_t>(107 + row * 40);
			Point<int16_t> drawpos = position + Point<int16_t>(43, static_cast<int16_t>(lineY - 20));

			if (has_select && si.slot == selected_slot)
				select_tex.draw(drawpos);

			const Texture& icon = ItemData::get_display_icon(si.itemid);
			if (icon)
				icon.draw(drawpos + Point<int16_t>(4, 4));

			// 数量文本：原生存入区 x=9, y=行Y+14（权威 §6.3）
			if (si.quantity > 1)
			{
				OutlinedText qty(Text::Font::A12M, Text::Alignment::RIGHT,
					Color::Name::WHITE, Color::Name::BLACK);
				qty.change_text(std::to_string(si.quantity));
				qty.draw(position + Point<int16_t>(9, static_cast<int16_t>(lineY + 14)));
			}
		}

		mesolabel.draw(position + Point<int16_t>(16, 300));

		UIElement::draw_buttons(alpha);
	}

	void UIStorage::update()
	{
	}

	void UIStorage::doubleclick(Point<int16_t> cursorpos)
	{
		int16_t slot = slot_by_position(cursorpos - position);
		selected_slot = slot;
		for (const auto& si : stored)
		{
			if (si.slot == slot)
			{
				StorageTakePacket(si.type, slot).dispatch();
				break;
			}
		}
	}

	Cursor::State UIStorage::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		Point<int16_t> off = cursorpos - position;
		// 右列分类页签命中：x=236+i*44, y=93, 34×18（MinMS 权威布局）
		if (clicked && active)
		{
			for (int i = 0; i < TAB_COUNT; i++)
			{
				int16_t tx = static_cast<int16_t>(236 + i * 44);
				if (off.x() >= tx && off.x() < tx + 34 && off.y() >= 93 && off.y() < 111)
				{
					change_tab(static_cast<int16_t>(i));
					return UIElement::send_cursor(clicked, cursorpos);
				}
			}
		}
		Cursor::State st = UIElement::send_cursor(clicked, cursorpos);
		if (!clicked || !active)
			return st;
		int16_t slot = slot_by_position(cursorpos - position);
		if (slot < 0)
			return st;
		for (const auto& si : stored)
		{
			if (si.slot == slot)
			{
				selected_slot = slot;
				LOG(LOG_DEBUG, "UIStorage: select slot=" << slot << " type=" << static_cast<int>(si.type));
				break;
			}
		}
		return st;
	}

	const StoredItem* UIStorage::selected_item() const
	{
		for (const auto& si : stored)
			if (si.slot == selected_slot)
				return &si;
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
			case BtPut:    // id1001 道具保管 — 存选中背包物（ida-trunk.md case1001→mode5）
			{
				int16_t inv_slot = 0;
				InventoryType::Id inv_tab = InventoryType::Id::NONE;
				int32_t itemid = 0;
				if (auto inv = UI::get().get_element<UIItemInventory>())
				{
					inv_slot = inv->get_selected_slot();
					inv_tab = inv->get_tab();
					if (inv_slot > 0)
						itemid = Stage::get().get_player().get_inventory().get_item_id(inv_tab, inv_slot);
				}
				if (inv_slot > 0 && itemid > 0)
				{
					int16_t quantity = Stage::get().get_player().get_inventory().get_item_count(inv_tab, inv_slot);
					if (quantity <= 0) quantity = 1;
					StorageStorePacket(inv_slot, itemid, quantity).dispatch();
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
		}
		return Button::State::NORMAL;
	}

	void UIStorage::set_storage(uint8_t slots, int64_t m, std::vector<StoredItem> items)
	{
		capacity = slots;
		meso = m;
		stored_all = std::move(items);
		stored = stored_all;  // 默认显示全量；页签过滤由 change_tab 负责
		mesolabel.change_text(Locale::format("storage.meso", std::to_string(meso)));
	}

	void UIStorage::update_items(uint8_t slots, std::vector<StoredItem> items)
	{
		capacity = slots;
		stored_all = std::move(items);
		stored = stored_all;
	}

	// 页签切换：装备/消耗/设置/其它/特殊 → InventoryType EQUIP/USE/SETUP/ETC/CASH
	// 当前端仓库列表来自服务端全量，按 type 过滤；tabIdx=0 显示全量。
	void UIStorage::change_tab(int16_t idx)
	{
		if (idx < 0 || idx >= TAB_COUNT) return;
		active_tab = idx;
		if (idx == 0) { stored = stored_all; return; }
		uint8_t want = static_cast<uint8_t>(idx + 1);  // EQUIP=1..CASH=5
		stored.clear();
		for (const auto& si : stored_all)
			if (static_cast<uint8_t>(si.type) == want)
				stored.push_back(si);
		selected_slot = -1;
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

	Point<int16_t> UIStorage::slot_pos(int16_t slot) const
	{
		// 与 draw 的双面板行框布局一致
		if (slot < 2) return Point<int16_t>(43, static_cast<int16_t>(87 + slot * 18));
		return Point<int16_t>(274, static_cast<int16_t>(127 + (slot - 2) * 18));
	}

	int16_t UIStorage::slot_by_position(Point<int16_t> pos) const
	{
		// 上面板：x[43,204], y 87 起 2 行；下面板：x[274,435], y127 起 8 行
		if (pos.x() >= 43 && pos.x() <= 205 && pos.y() >= 87 && pos.y() < 87 + 2 * 18)
			return static_cast<int16_t>((pos.y() - 87) / 18);
		if (pos.x() >= 274 && pos.x() <= 436 && pos.y() >= 127 && pos.y() < 127 + 8 * 18)
			return static_cast<int16_t>(2 + (pos.y() - 127) / 18);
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
