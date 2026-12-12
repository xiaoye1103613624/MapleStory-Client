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

#include "../../Character/Look/CharLook.h"

namespace ms
{
	class UIShop : public UIDragElement<PosSHOP>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::SHOP;
		static constexpr bool FOCUSED = true;
		static constexpr bool TOGGLED = true;

		UIShop(const CharLook& charlook, const Inventory& inventory);

		void draw(float alpha) const override;
		void update() override;

		void remove_cursor() override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> position) override;
		void send_scroll(double yoffset) override;
		void rightclick(Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;

		UIElement::Type get_type() const override;

		void reset(int32_t npcid);
		void add_item(int32_t id, int32_t price, int32_t pitch, int32_t time, int16_t buyable);
		void add_rechargable(int32_t id, int32_t price, int32_t pitch, int32_t time, int16_t chargeprice, int16_t buyable);
		// 2026-12-01 原生回购：OPEN_NPC_SHOP(0x131) 包尾 repurchase 段逐条写入。
		// position = shop.items.size() + index，BUY 时作为 slot 回传（服务端据此路由回购）。
		void add_repurchase(int32_t id, int16_t qty, int32_t price, int16_t position);

		void modify(InventoryType::Id type);

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		void clear_tooltip();
		void show_item(int16_t slot, bool sale);
		void changeselltab(InventoryType::Id tab);
		// 切换左栏「全部 / 回购」tab；只换数据源与选中态，不重建窗口。
		void change_buytab(bool repurchase);
		int16_t slot_by_position(int16_t y);
		uint16_t tabbyinventory(InventoryType::Id type);
		void exit_shop();

		enum Buttons : int16_t
		{
			BUY_ITEM,
			SELL_ITEM,
			EXIT,
			CHECKBOX,
			OVERALL,
			EQUIP,
			USE,
			ETC,
			SETUP,
			CASH,
			BUY0,
			BUY1,
			BUY2,
			BUY3,
			BUY4,
			BUY5,
			BUY6,
			BUY7,
			BUY8,
			SELL0,
			SELL1,
			SELL2,
			SELL3,
			SELL4,
			SELL5,
			SELL6,
			SELL7,
			SELL8,
			// 2026-12-01 左栏「全部 / 回购」tab（放在 BUY0..SELL8 之后，避开现有
			// send_cursor 里的 BUY_ITEM..CASH / OVERALL..CASH 连续区间判断）。
			TAB_ALL,
			TAB_REPURCHASE,
			NUM_BUTTONS
		};

		const CharLook& charlook;
		const Inventory& inventory;

		Texture npc;
		Texture buy_selection;
		Texture sell_selection;
		Texture meso;
		Text mesolabel;

		Slider buyslider;
		Slider sellslider;

		int16_t buy_x;
		int16_t buy_width;
		int16_t sell_x;
		int16_t sell_width;

		BoolPair<Texture> checkBox;

		// 2026-12-01 原生回购 UI 素材：192 Shop2.img/Shop2/repurchaseInfo（245×77）。
		// resolve() 读独立 img（[] 不拆斜杠）；节点缺失时纹理无效 → 回退文字「回购」，绝不崩。
		Texture repurchase_info;
		// 2026-12-09 083权威：tab 底板用 Basic.img/Tab3 9-slice（参照图粉/灰圆角按钮），
		// 不再用无底板的 TabBuy/enabled 白字贴图。left/mid/right/fill × 未选(0)/选中(1)。
		Texture tab_left[2], tab_mid[2], tab_right[2], tab_fill[2];
		// 9-slice 绘制：左帽6 + 中列1px重复 + 右帽6，贴合参照图圆角按钮。
		void draw_tab3(Point<int16_t> pos, int16_t w, bool selected) const;
		// "回购"无原生精灵，保留 Text（激活 PINK / 未激活 MINESHAFT）。
		Text tab_repurchase_label;
		// 当前左栏数据源：false=原 NPC 货品（全部），true=回购列表。
		bool buy_tab_repurchase;

		bool rightclicksell;

		Point<int16_t> lastcursorpos;

		class BuyItem
		{
		public:
			BuyItem(Texture cur, int32_t i, int32_t p, int32_t pt, int32_t t, int16_t cp, int16_t b);

			void draw(Point<int16_t> position) const;

			int32_t get_id() const;
			int16_t get_buyable() const;

		private:
			Texture icon;
			Texture currency;
			int32_t id;
			int32_t price;
			int32_t pitch;
			int32_t time;
			int16_t chargeprice;
			int16_t buyable;
			Text namelabel;
			Text pricelabel;
		};

		class SellItem
		{
		public:
			SellItem(int32_t item_id, int16_t count, int16_t slot, bool showcount, Texture cur);

			void draw(Point<int16_t> position) const;

			int32_t get_id() const;
			int16_t get_slot() const;
			int16_t get_sellable() const;

		private:
			Texture icon;
			Texture currency; // 2026-12-01：金币图标（构造收 cur 但此前丢弃，导致右栏价格无金币图标）
			int32_t id;
			int16_t slot;
			int16_t sellable;
			bool showcount;
			Text namelabel;
			Text pricelabel;
		};

		struct BuyState
		{
			std::vector<BuyItem> items;
			int16_t offset;
			int16_t lastslot;
			int16_t selection;

			void reset();
			void draw(Point<int16_t> position, const Texture& selected) const;
			void show_item(int16_t slot);
			void add(BuyItem item);
			void buy() const;
			void select(int16_t selected);
		};

		BuyState buystate;

		// 2026-12-01 原生回购条目：复用 BuyItem 的 icon/name/price 渲染，
		// 额外记录服务端下发的 position（= items.size()+index）作为 BUY slot。
		class RepurchaseItem
		{
		public:
			RepurchaseItem(Texture cur, int32_t i, int16_t q, int32_t p, int16_t pos);

			void draw(Point<int16_t> position) const;
			int32_t get_id() const;
			int16_t get_qty() const;
			int16_t get_position() const;

		private:
			Texture icon;
			Texture currency;
			int32_t id;
			int16_t qty;
			int32_t price;   // 服务端下发的回购单价（构造参数 p），用于价格标签与买回校验。
			int16_t position;
			Text namelabel;
			Text pricelabel;
		};

		// 回购列表状态：与 BuyState 同构（offset/lastslot/selection/draw/buy），
		// 但 buy() 用 get_position() 作为 slot，走服务端回购路由。
		struct RepurchaseState
		{
			std::vector<RepurchaseItem> items;
			int16_t offset;
			int16_t lastslot;
			int16_t selection;

			void reset();
			void draw(Point<int16_t> position, const Texture& selected) const;
			void show_item(int16_t slot);
			void add(RepurchaseItem item);
			void buy() const;
			void select(int16_t selected);
		};

		RepurchaseState repurchasestate;

		struct SellState
		{
			std::vector<SellItem> items;
			int16_t offset;
			InventoryType::Id tab;
			int16_t lastslot;
			int16_t selection;

			void reset();
			void change_tab(const Inventory& inventory, InventoryType::Id type, Texture meso);
			void draw(Point<int16_t> position, const Texture& selected) const;
			void show_item(int16_t slot);
			void sell(bool skip_confirmation) const;
			void select(int16_t selected);
		};

		SellState sellstate;
	};
}