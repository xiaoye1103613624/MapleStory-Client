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
#include "UIShop.h"

#include "UIItemInventory.h"
#include "UINotice.h"
#include "UISoftKey.h"

#include "../UI.h"

#include "../Components/AreaButton.h"
#include "../Components/Charset.h"
#include "../Components/MapleButton.h"

#include "../../Audio/Audio.h"
#include "../../Data/ItemData.h"

#include "../../Net/Packets/NpcInteractionPackets.h"
#include "../../Util/Misc.h"
#include "../../Util/UiAssetResolve.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UIShop::UIShop(const CharLook& in_charlook, const Inventory& in_inventory) : UIDragElement<PosSHOP>(), charlook(in_charlook), inventory(in_inventory)
	{
		nl::node src = UiAssetResolve::shop_root();

		if (!UiAssetResolve::usable(src))
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		nl::node background = src["backgrnd"];
		Texture bg = background;

		auto bg_dimensions = bg.get_dimensions();

		sprites.emplace_back(background);
		// 2026-11-26：live 的 UIWindow.img/Shop 只有 backgrnd 一张（实测 463x499），
		// backgrnd2/3/4 节点不存在（orange-wz query 证实）。空贴图 draw 无害，
		// 但不再把它们当作布局依据——下面所有坐标改按实测底板尺寸排布。
		for (const char* extra : { "backgrnd2", "backgrnd3", "backgrnd4" })
			if (src[extra])
				sprites.emplace_back(src[extra]);

		// 2026-12-01 修复：三主按钮必须显式 position——live 贴图 origin=(0,0)，
		// 单参构造会把 BtBuy/BtSell/BtExit 全钉在窗口(0,0)左上角（用户截图「NPC右侧按钮跑左上角」）。
		// 坐标对齐 Angel v83 CShopDlg::OnCreate 1x：BtBuy(142,35)/BtSell(372,35)/BtExit(142,15)。
		buttons[Buttons::BUY_ITEM] = std::make_unique<MapleButton>(src["BtBuy"], Point<int16_t>(142, 35));
		buttons[Buttons::SELL_ITEM] = std::make_unique<MapleButton>(src["BtSell"], Point<int16_t>(372, 35));
		buttons[Buttons::EXIT] = std::make_unique<MapleButton>(src["BtExit"], Point<int16_t>(142, 15));

		// 2026-12-01 原生回购 tab 素材：独立 img Shop2.img/Shop2/repurchaseInfo。
		// 注意 [] 不拆斜杠，必须 resolve()；节点缺失 → 无效纹理 → draw() 回退文字「回购」，不崩。
		// 本端 UIShop 底板仍是 UIWindow.img/Shop（backgrnd 463×499），回购素材只是叠加的 tab 标签。
		nl::node repurchase_node = nl::nx::UI.resolve("Shop2.img/Shop2/repurchaseInfo");
		if (UiAssetResolve::usable(repurchase_node))
		{
			repurchase_info = Texture(repurchase_node);
			LOG(LOG_INFO, "[SHOP] repurchaseInfo asset loaded dims="
				<< repurchase_info.get_dimensions().x() << "x" << repurchase_info.get_dimensions().y());
		}
		else
		{
			LOG(LOG_INFO, "[SHOP] repurchaseInfo asset missing -> text fallback (tab still functional)");
		}

		tab_all_label = Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::MINESHAFT);
		tab_all_label.change_text("全部");
		tab_repurchase_label = Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::MINESHAFT);
		tab_repurchase_label.change_text("回购");
		buy_tab_repurchase = false;

		Texture cben = src["checkBox"][0];
		Texture cbdis = src["checkBox"][1];

		Point<int16_t> cb_origin = cben.get_origin();
		int16_t cb_x = cb_origin.x();
		int16_t cb_y = cb_origin.y();

		checkBox[0] = cbdis;
		checkBox[1] = cben;

		// 保持按钮对象始终存在：send_cursor / button_pressed 按 buttons[id] 索引，
		// 缺项会 operator[] 默认构造空 unique_ptr 后被 -> 解引用崩溃。
		// live 的 Shop 无 checkBox 节点 → 这里得到 0 尺寸贴图，勾选框不渲染但不崩。
		buttons[Buttons::CHECKBOX] = std::make_unique<AreaButton>(Point<int16_t>(std::abs(cb_x), std::abs(cb_y)), cben.get_dimensions());

		nl::node buyen = src["TabBuy"]["enabled"];
		nl::node buydis = src["TabBuy"]["disabled"];

		// 2026-12-01：分类 tab 补 position（无 position 会堆左上角）。
		buttons[Buttons::OVERALL] = std::make_unique<TwoSpriteButton>(buydis[0], buyen[0], Point<int16_t>(8, 94));

		nl::node sellen = src["TabSell"]["enabled"];
		nl::node selldis = src["TabSell"]["disabled"];

		for (uint16_t i = Buttons::EQUIP; i <= Buttons::CASH; i++)
		{
			std::string tabnum = std::to_string(i - Buttons::EQUIP);
			buttons[i] = std::make_unique<TwoSpriteButton>(selldis[tabnum], sellen[tabnum],
					Point<int16_t>(static_cast<int16_t>(236 + (i - Buttons::EQUIP) * 27), 94));
		}

		// 2026-11-26 商店横向坐标重排（依据 orange-wz 实测 live UIWindow.img/Shop）：
		// 底板 backgrnd = 463×499，两列内容区 x≈8..226 / 236..456，
		// 2026-11-30：行距 42→40。真机截图（23-59-09）逐像素量得底板蓝带行间隔
		// 为 40px（129/169/209…），MinMS 原生 UIShop 亦用 40。旧 42 使文字/图标
		// 相对底板逐行 +2px 下漂（第 8 行累计 +16px）= 用户「列表越往下越偏」。
		// 旧代码买列宽 257、卖列 x=284 宽 200（右缘 484）、滑块 x=488、金币 x=493
		// 全部超出 463 宽底板 → 商品信息偏、滑块脱离白条、金币脱离输入框、
		// 图标/名称/价格叠在一起（用户实拍「药水店道具都一样」的视觉根因）。
		// 本轮只修横向越界，纵向坐标保持原生不动。
		int16_t item_y = 124;
		int16_t item_height = 36;
		int16_t item_step = 40;

		buy_x = 8;
		buy_width = 218;

		for (uint16_t i = Buttons::BUY0; i <= Buttons::BUY8; i++)
		{
			Point<int16_t> pos(buy_x, item_y + item_step * (i - Buttons::BUY0));
			Point<int16_t> dim(buy_width, item_height);
			buttons[i] = std::make_unique<AreaButton>(pos, dim);
		}

		// 2026-12-01 左栏「全部 / 回购」tab 命中区：位于商品行上方（y≈94..118）。
		// 用 AreaButton 隐形命中 + 自绘文字/素材，保证素材缺失时仍能点、能切。
		{
			int16_t tab_y = 94;
			int16_t tab_h = 24;
			buttons[Buttons::TAB_ALL] = std::make_unique<AreaButton>(Point<int16_t>(buy_x, tab_y), Point<int16_t>(60, tab_h));
			buttons[Buttons::TAB_REPURCHASE] = std::make_unique<AreaButton>(Point<int16_t>(buy_x + 64, tab_y), Point<int16_t>(60, tab_h));
		}

		sell_x = 236;
		sell_width = 220;

		for (uint16_t i = Buttons::SELL0; i <= Buttons::SELL8; i++)
		{
			Point<int16_t> pos(sell_x, item_y + item_step * (i - Buttons::SELL0));
			Point<int16_t> dim(sell_width, item_height);
			buttons[i] = std::make_unique<AreaButton>(pos, dim);
		}

		buy_selection = src["select"];
		// live 的 Shop 无 select2 节点；卖出高亮回退用同一张 select，
		// 否则空贴图导致卖出列表选中项无高亮（用户「出售列表道具偏移/无选中反馈」）。
		sell_selection = src["select2"] ? src["select2"] : src["select"];
		meso = src["meso"];

		mesolabel = Text(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::MINESHAFT);

		buyslider = Slider(
			Slider::Type::DEFAULT_SILVER, Range<int16_t>(127, 321), 210, 5, 1, // 2026-12-01 对齐 Angel 1x(210,127,194)
			[&](bool upwards)
			{
				int16_t shift = upwards ? -1 : 1;
				bool above = buystate.offset + shift >= 0;
				bool below = buystate.offset + shift <= buystate.lastslot - 5;

				if (above && below)
					buystate.offset += shift;
			}
		);

		sellslider = Slider(
			Slider::Type::DEFAULT_SILVER, Range<int16_t>(127, 321), 441, 5, 1, // 2026-12-01 对齐 Angel 1x(441,127,194)
			[&](bool upwards)
			{
				int16_t shift = upwards ? -1 : 1;
				bool above = sellstate.offset + shift >= 0;
				bool below = sellstate.offset + shift <= sellstate.lastslot - 5;

				if (above && below)
					sellstate.offset += shift;
			}
		);

		active = false;
		dimension = bg_dimensions;
		dragarea = Point<int16_t>(bg_dimensions.x(), 10);
		center_if_position_unset(dimension);
	}

	void UIShop::draw(float alpha) const
	{
		UIElement::draw(alpha);

		npc.draw(DrawArgument(position + Point<int16_t>(58, 85), true));
		charlook.draw(position + Point<int16_t>(290, 85), false, Stance::Id::STAND1, Expression::Id::DEFAULT);

		// 2026-11-26：金币数值右缘对齐实测白框 x≈452、y≈67..79（旧 (493,51) 的
		// x=493 超出 463 宽底板 30px，是「金币没在白框里」的根因）。RIGHT 对齐。
		// 2026-12-01：金币数字对齐 Angel CShopDlg::DrawMoney@0x755e72（x右缘447/y64），落进 backgrnd 烘焙白框。
		mesolabel.draw(position + Point<int16_t>(447, 64));

		// 2026-12-01 左栏「全部 / 回购」tab：tab 素材缺失时用文字兜底，
		// 当前激活 tab 的标签用 MINESHAFT（深色），未激活用 GRAY（浅色），不重建窗口。
		{
			// 全部为相对窗口坐标（draw 时统一 +position），避免 position 被加两次。
			int16_t tab_y = 94;
			Point<int16_t> all_center(buy_x + 30, tab_y);
			Point<int16_t> rep_center(buy_x + 94, tab_y);

			// 2026-12-01：移除 repurchaseInfo 误用——它是「保存最近10次出售记录」说明文字框，
			// 不是 tab 底图（orange-wz 目视证实）。改为两个 tab 各画一个中性底条，
			// 激活态由 tab_all_label/tab_repurchase_label 的深/浅色区分（change_buytab 管理）。
			{
				ColorBox tabbg(58, 22, Color::Name::GALLERY, 0.9f);
				tabbg.draw(position + Point<int16_t>(buy_x, tab_y - 4));
				tabbg.draw(position + Point<int16_t>(buy_x + 64, tab_y - 4));
			}
			// 颜色在 change_buytab()（非 const）里更新，draw 只读，避免在 const draw() 调非 const 方法。
			tab_all_label.draw(position + all_center);
			tab_repurchase_label.draw(position + rep_center);
		}

		if (buy_tab_repurchase)
			repurchasestate.draw(position, buy_selection);
		else
			buystate.draw(position, buy_selection);
		sellstate.draw(position, sell_selection);

		buyslider.draw(position);
		sellslider.draw(position);

		checkBox[rightclicksell].draw(position);
	}

	void UIShop::update()
	{
		int64_t num_mesos = inventory.get_meso();
		std::string mesostr = std::to_string(num_mesos);
		string_format::split_number(mesostr);
		mesolabel.change_text(mesostr);
	}

	Button::State UIShop::button_pressed(uint16_t buttonid)
	{
		clear_tooltip();

		constexpr Range<uint16_t> buy(Buttons::BUY0, Buttons::BUY8);
		constexpr Range<uint16_t> sell(Buttons::SELL0, Buttons::SELL8);

		if (buy.contains(buttonid))
		{
			int16_t selected = buttonid - Buttons::BUY0;
			// 2026-12-01 回购 tab：左栏行点击改走 repurchasestate，其 buy() 用服务端
			// 下发的 position 作为 slot（>= items.size()），服务端据此路由回购分支。
			if (buy_tab_repurchase)
				repurchasestate.select(selected);
			else
				buystate.select(selected);
			sellstate.selection = -1;

			return Button::State::NORMAL;
		}
		else if (sell.contains(buttonid))
		{
			int16_t selected = buttonid - Buttons::SELL0;
			sellstate.select(selected);
			buystate.selection = -1;

			return Button::State::NORMAL;
		}
		else
		{
			switch (buttonid)
			{
			case Buttons::BUY_ITEM:
				buystate.buy();

				return Button::State::NORMAL;
			case Buttons::SELL_ITEM:
				sellstate.sell(false);

				return Button::State::NORMAL;
			case Buttons::EXIT:
				exit_shop();

				return Button::State::PRESSED;
			case Buttons::CHECKBOX:
				rightclicksell = !rightclicksell;
				Configuration::get().set_rightclicksell(rightclicksell);

				return Button::State::NORMAL;
			case Buttons::EQUIP:
				changeselltab(InventoryType::Id::EQUIP);

				return Button::State::IDENTITY;
			case Buttons::USE:
				changeselltab(InventoryType::Id::USE);

				return Button::State::IDENTITY;
			case Buttons::ETC:
				changeselltab(InventoryType::Id::ETC);

				return Button::State::IDENTITY;
			case Buttons::SETUP:
				changeselltab(InventoryType::Id::SETUP);

				return Button::State::IDENTITY;
			case Buttons::CASH:
				changeselltab(InventoryType::Id::CASH);

				return Button::State::IDENTITY;
			case Buttons::TAB_ALL:
				change_buytab(false);

				return Button::State::PRESSED;
			case Buttons::TAB_REPURCHASE:
				change_buytab(true);

				return Button::State::PRESSED;
			}
		}

		return Button::State::PRESSED;
	}

	void UIShop::remove_cursor()
	{
		UIDragElement::remove_cursor();

		buyslider.remove_cursor();
		sellslider.remove_cursor();
	}

	Cursor::State UIShop::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		Point<int16_t> cursoroffset = cursorpos - position;
		lastcursorpos = cursoroffset;

		if (buyslider.isenabled())
		{
			Cursor::State bstate = buyslider.send_cursor(cursoroffset, clicked);

			if (bstate != Cursor::State::IDLE)
			{
				clear_tooltip();

				return bstate;
			}
		}

		if (sellslider.isenabled())
		{
			Cursor::State sstate = sellslider.send_cursor(cursoroffset, clicked);

			if (sstate != Cursor::State::IDLE)
			{
				clear_tooltip();

				return sstate;
			}
		}

		int16_t xoff = cursoroffset.x();
		int16_t yoff = cursoroffset.y();
		int16_t slot = slot_by_position(yoff);

		if (slot >= 0 && slot <= 8)
		{
			if (xoff >= buy_x && xoff <= buy_width)
				show_item(slot, true);
			else if (xoff >= sell_x && xoff <= sell_x + sell_width)
				show_item(slot, false);
			else
				clear_tooltip();
		}
		else
		{
			clear_tooltip();
		}

		Cursor::State ret = clicked ? Cursor::State::CLICKING : Cursor::State::IDLE;

		for (size_t i = 0; i < Buttons::NUM_BUTTONS; i++)
		{
			if (buttons[i]->is_active() && buttons[i]->bounds(position).contains(cursorpos))
			{
				if (buttons[i]->get_state() == Button::State::NORMAL)
				{
					if (i >= Buttons::BUY_ITEM && i <= Buttons::EXIT)
					{
						Sound(Sound::Name::BUTTONOVER).play();

						buttons[i]->set_state(Button::State::MOUSEOVER);
						ret = Cursor::State::CANCLICK;
					}
					else
					{
						buttons[i]->set_state(Button::State::MOUSEOVER);
						ret = Cursor::State::IDLE;
					}
				}
				else if (buttons[i]->get_state() == Button::State::MOUSEOVER)
				{
					if (clicked)
					{
						if (i >= Buttons::BUY_ITEM && i <= Buttons::CASH)
						{
							if (i >= Buttons::OVERALL && i <= Buttons::CASH)
							{
								Sound(Sound::Name::TAB).play();
							}
							else
							{
								if (i != Buttons::CHECKBOX)
									Sound(Sound::Name::BUTTONCLICK).play();
							}

							buttons[i]->set_state(button_pressed(i));

							ret = Cursor::State::IDLE;
						}
						else
						{
							buttons[i]->set_state(button_pressed(i));

							ret = Cursor::State::IDLE;
						}
					}
					else
					{
						if (i >= Buttons::BUY_ITEM && i <= Buttons::EXIT)
							ret = Cursor::State::CANCLICK;
						else
							ret = Cursor::State::IDLE;
					}
				}
				else if (buttons[i]->get_state() == Button::State::PRESSED)
				{
					if (clicked)
					{
						if (i >= Buttons::OVERALL && i <= Buttons::CASH)
						{
							Sound(Sound::Name::TAB).play();

							ret = Cursor::State::IDLE;
						}
					}
				}
			}
			else if (buttons[i]->get_state() == Button::State::MOUSEOVER)
			{
				buttons[i]->set_state(Button::State::NORMAL);
			}
		}

		return ret;
	}

	void UIShop::send_scroll(double yoffset)
	{
		int16_t xoff = lastcursorpos.x();
		int16_t slider_width = 10;

		if (buyslider.isenabled())
			if (xoff >= buy_x && xoff <= buy_width + slider_width)
				buyslider.send_scroll(yoffset);

		if (sellslider.isenabled())
			if (xoff >= sell_x && xoff <= sell_x + sell_width + slider_width)
				sellslider.send_scroll(yoffset);
	}

	void UIShop::rightclick(Point<int16_t> cursorpos)
	{
		if (rightclicksell)
		{
			Point<int16_t> cursoroffset = cursorpos - position;

			int16_t xoff = cursoroffset.x();
			int16_t yoff = cursoroffset.y();
			int16_t slot = slot_by_position(yoff);

			if (slot >= 0 && slot <= 8)
			{
				if (xoff >= sell_x && xoff <= sell_x + sell_width)
				{
					clear_tooltip();

					sellstate.selection = slot;
					sellstate.sell(true);
					buystate.selection = -1;
				}
			}
		}
	}

	void UIShop::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape)
		{
			exit_shop();
			return;
		}
		if (!pressed) return;
		if (keycode == 'X' || keycode == 'x')
		{
			exit_shop();
			return;
		}
		if (keycode == 'B' || keycode == 'b')
		{
			// 原生商店快捷键 B = 购买当前选中商品：buy() 自带 selection/lastslot
			// 守卫与「数量输入 / 二次确认」两条原生交互路径。
			// 2026-12-01 回购 tab 时走 repurchasestate.buy()（slot=position 回购路由）。
			if (buy_tab_repurchase)
				repurchasestate.buy();
			else
				buystate.buy();
		}
		else if (keycode == 'S' || keycode == 's')
		{
			// S = 出售当前选中物品；sell(false) 走原生确认框。
			sellstate.sell(false);
		}
		else if (keycode == 'R' || keycode == 'r')
		{
			if (auto uii = UI::get().get_element<UIItemInventory>()) {
				int16_t slot = uii->get_selected_slot();
				if (slot > 0) {
					NpcShopActionPacket(slot).dispatch();
					LOG(LOG_DEBUG, "UIShop: SoftKey recharge slot=" << slot);
					return;
				}
			}
			
		}
		else if (keycode == 'T' || keycode == 't')
		{
			InventoryType::Id newtab = InventoryType::Id::EQUIP;
			switch (sellstate.tab)
			{
				case InventoryType::Id::EQUIP: newtab = InventoryType::Id::USE; break;
				case InventoryType::Id::USE: newtab = InventoryType::Id::SETUP; break;
				case InventoryType::Id::SETUP: newtab = InventoryType::Id::ETC; break;
				case InventoryType::Id::ETC: newtab = InventoryType::Id::CASH; break;
				default: newtab = InventoryType::Id::EQUIP; break;
			}
			changeselltab(newtab);
		}
	}

	UIElement::Type UIShop::get_type() const
	{
		return TYPE;
	}

	void UIShop::clear_tooltip()
	{
		UI::get().clear_tooltip(Tooltip::Parent::SHOP);
	}

	void UIShop::show_item(int16_t slot, bool buy)
	{
		if (buy)
		{
			if (buy_tab_repurchase)
				repurchasestate.show_item(slot);
			else
				buystate.show_item(slot);
		}
		else
			sellstate.show_item(slot);
	}

	void UIShop::changeselltab(InventoryType::Id type)
	{
		uint16_t oldtab = tabbyinventory(sellstate.tab);

		if (oldtab > 0)
			buttons[oldtab]->set_state(Button::State::NORMAL);

		uint16_t newtab = tabbyinventory(type);

		if (newtab > 0)
			buttons[newtab]->set_state(Button::State::PRESSED);

		sellstate.change_tab(inventory, type, meso);

		sellslider.setrows(5, sellstate.lastslot);

		for (size_t i = Buttons::SELL0; i < Buttons::SELL8; i++)
		{
			if (i - Buttons::SELL0 < sellstate.lastslot)
				buttons[i]->set_state(Button::State::NORMAL);
			else
				buttons[i]->set_state(Button::State::DISABLED);
		}
	}

	void UIShop::reset(int32_t npcid)
	{
		std::string strid = string_format::extend_id(npcid, 7);
		npc = entity::node("Npc", strid + ".img")["stand"]["0"];

		for (auto& button : buttons)
			button.second->set_state(Button::State::NORMAL);

		buttons[Buttons::OVERALL]->set_state(Button::State::PRESSED);
		buttons[Buttons::EQUIP]->set_state(Button::State::PRESSED);

		buystate.reset();
		sellstate.reset();
		repurchasestate.reset();
		// 每次 OPEN_NPC_SHOP（含回购成功后服务端重发的刷新包）都回到「全部」tab，
		// 与 197/282 原生一致：刷新后默认展示 NPC 货品，回购列表数据已被 add_repurchase 重写。
		change_buytab(false);

		changeselltab(InventoryType::Id::EQUIP);

		makeactive();
		rightclicksell = Configuration::get().get_rightclicksell();
	}

	void UIShop::modify(InventoryType::Id type)
	{
		if (type == sellstate.tab)
			changeselltab(type);
	}

	void UIShop::add_item(int32_t id, int32_t price, int32_t pitch, int32_t time, int16_t buyable)
	{
		add_rechargable(id, price, pitch, time, 0, buyable);
	}

	void UIShop::add_rechargable(int32_t id, int32_t price, int32_t pitch, int32_t time, int16_t chargeprice, int16_t buyable)
	{
		auto buyitem = BuyItem(meso, id, price, pitch, time, chargeprice, buyable);
		buystate.add(buyitem);

		buyslider.setrows(5, buystate.lastslot);
	}

	void UIShop::add_repurchase(int32_t id, int16_t qty, int32_t price, int16_t position)
	{
		// 2026-12-01 原生回购：服务端 OPEN_NPC_SHOP 包尾每条 {itemId,qty,price,position}。
		// 复用 meso 图标与 BuyItem 同款 icon/name/price 渲染（见 RepurchaseItem 构造）。
		repurchasestate.add(RepurchaseItem(meso, id, qty, price, position));
		LOG(LOG_INFO, "[SHOP] repurchase add id=" << id << " qty=" << qty
			<< " price=" << price << " slot=" << position);
	}

	void UIShop::change_buytab(bool repurchase)
	{
		// 只切数据源与选中态，不重建窗口、不动 sellstate / 右栏。幂等，重复切换安全。
		buy_tab_repurchase = repurchase;
		buttons[Buttons::TAB_ALL]->set_state(repurchase ? Button::State::NORMAL : Button::State::PRESSED);
		buttons[Buttons::TAB_REPURCHASE]->set_state(repurchase ? Button::State::PRESSED : Button::State::NORMAL);
		tab_all_label.change_color(repurchase ? Color::Name::GRAY : Color::Name::MINESHAFT);
		tab_repurchase_label.change_color(repurchase ? Color::Name::MINESHAFT : Color::Name::GRAY);
		buystate.selection = -1;
		repurchasestate.selection = -1;
		LOG(LOG_INFO, "[SHOP] buy tab -> " << (repurchase ? "repurchase" : "all")
			<< " rows=" << (repurchase ? repurchasestate.lastslot : buystate.lastslot));
	}

	int16_t UIShop::slot_by_position(int16_t y)
	{
		// 2026-11-30：行距 42→40（与底板蓝带/MinMS 原生一致），命中区公式化，
		// 避免再出现「命中区步进与绘制步进不一致」。每档有效区 (40i+2, 40i+38)。
		const int16_t yoff = y - 123;
		if (yoff <= 0)
			return -1;
		const int16_t slot = static_cast<int16_t>(yoff / 40);
		const int16_t in_row = static_cast<int16_t>(yoff % 40);
		if (slot < 9 && in_row > 2 && in_row < 38)
			return slot;
		return -1;
	}

	uint16_t UIShop::tabbyinventory(InventoryType::Id type)
	{
		switch (type)
		{
		case InventoryType::Id::EQUIP:
			return Buttons::EQUIP;
		case InventoryType::Id::USE:
			return Buttons::USE;
		case InventoryType::Id::ETC:
			return Buttons::ETC;
		case InventoryType::Id::SETUP:
			return Buttons::SETUP;
		case InventoryType::Id::CASH:
			return Buttons::CASH;
		default:
			return 0;
		}
	}

	void UIShop::exit_shop()
	{
		clear_tooltip();

		deactivate();
		NpcShopActionPacket().dispatch();
	}

	UIShop::BuyItem::BuyItem(Texture cur, int32_t i, int32_t p, int32_t pt, int32_t t, int16_t cp, int16_t b) : currency(cur), id(i), price(p), pitch(pt), time(t), chargeprice(cp), buyable(b)
	{
		namelabel = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::MINESHAFT);
		pricelabel = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::MINESHAFT);

		const ItemData& item = ItemData::get(id);

		if (item.is_valid())
		{
			icon = ItemData::get_display_icon(item.get_id());
			std::string bname = item.get_name();
			if (bname.length() >= 28)
				bname = bname.substr(0, 28) + ".."; // 2026-12-01：对齐 SellItem 截断，防长名叠到价格
			namelabel.change_text(bname);
		}

		std::string mesostr = std::to_string(price);
		string_format::split_number(mesostr);
		pricelabel.change_text(mesostr + "meso");
	}

	void UIShop::BuyItem::draw(Point<int16_t> pos) const
	{
		icon.draw(pos + Point<int16_t>(0, 42));
		namelabel.draw(pos + Point<int16_t>(40, 6));
		currency.draw(pos + Point<int16_t>(38, 29));
		pricelabel.draw(pos + Point<int16_t>(55, 24));
	}

	int32_t UIShop::BuyItem::get_id() const
	{
		return id;
	}

	int16_t UIShop::BuyItem::get_buyable() const
	{
		return buyable;
	}

	UIShop::SellItem::SellItem(int32_t item_id, int16_t count, int16_t s, bool sc, Texture cur)
	{
		const ItemData& idata = ItemData::get(item_id);

		icon = ItemData::get_display_icon(idata.get_id());
		id = item_id;
		sellable = count;
		slot = s;
		showcount = sc;
		currency = cur; // 2026-12-01：保存金币图标（此前参数丢弃，右栏价格无金币图标）

		namelabel = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::MINESHAFT);
		pricelabel = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::MINESHAFT);

		std::string name = idata.get_name();

		if (name.length() >= 28)
			name = name.substr(0, 28) + "..";

		namelabel.change_text(name);

		int32_t price = idata.get_price();
		std::string mesostr = std::to_string(price);
		string_format::split_number(mesostr);
		pricelabel.change_text(mesostr + "meso");
	}

	void UIShop::SellItem::draw(Point<int16_t> pos) const
	{
		icon.draw(pos + Point<int16_t>(43, 42));

		if (showcount)
		{
			static const Charset countset = Charset(nl::nx::UI["Basic.img"]["ItemNo"], Charset::Alignment::LEFT);
			countset.draw(std::to_string(sellable), pos + Point<int16_t>(41, 28));
		}

		namelabel.draw(pos + Point<int16_t>(84, 6));
		currency.draw(pos + Point<int16_t>(72, 25)); // 2026-12-01：右栏价格金币图标
		pricelabel.draw(pos + Point<int16_t>(84, 24));
	}

	int32_t UIShop::SellItem::get_id() const
	{
		return id;
	}

	int16_t UIShop::SellItem::get_slot() const
	{
		return slot;
	}

	int16_t UIShop::SellItem::get_sellable() const
	{
		return sellable;
	}

	void UIShop::BuyState::reset()
	{
		items.clear();

		offset = 0;
		lastslot = 0;
		selection = -1;
	}

	void UIShop::BuyState::draw(Point<int16_t> parentpos, const Texture& selected) const
	{
		for (int16_t i = 0; i < 9; i++)
		{
			int16_t slot = i + offset;

			if (slot >= lastslot)
				break;

			auto itempos = Point<int16_t>(12, 116 + 40 * i);

			if (slot == selection)
				selected.draw(parentpos + itempos + Point<int16_t>(35, 8));

			items[slot].draw(parentpos + itempos);
		}
	}

	void UIShop::BuyState::show_item(int16_t slot)
	{
		int16_t absslot = slot + offset;

		if (absslot < 0 || absslot >= lastslot)
			return;

		int32_t itemid = items[absslot].get_id();
		UI::get().show_item(Tooltip::Parent::SHOP, itemid);
	}

	void UIShop::BuyState::add(BuyItem item)
	{
		items.push_back(item);

		lastslot++;
	}

	void UIShop::BuyState::buy() const
	{
		if (selection < 0 || selection >= lastslot)
			return;

		const BuyItem& item = items[selection];
		int16_t buyable = item.get_buyable();
		int16_t slot = selection;
		int32_t itemid = item.get_id();

		if (buyable > 1)
		{
			const std::string question = Locale::text("shop.buy_quantity"); // 2026-12-01 i18n

			auto onenter = [slot, itemid](int32_t qty)
			{
				auto shortqty = static_cast<int16_t>(qty);

				NpcShopActionPacket(slot, itemid, shortqty, true).dispatch();
			};

			UI::get().emplace<UIEnterNumber>(question, onenter, buyable, 1);
		}
		else if (buyable > 0)
		{
			const std::string question = Locale::text("shop.buy_confirm"); // 2026-12-01 i18n

			auto ondecide = [slot, itemid](bool yes)
			{
				if (yes)
					NpcShopActionPacket(slot, itemid, 1, true).dispatch();
			};

			UI::get().emplace<UIYesNo>(question, ondecide);
		}
	}

	void UIShop::BuyState::select(int16_t selected)
	{
		int16_t slot = selected + offset;

		if (slot == selection)
			buy();
		else
			selection = slot;
	}

	// ---------------------------------------------------------------------------
	// 2026-12-01 原生回购 RepurchaseItem / RepurchaseState
	// 渲染与 BuyItem 同构（icon + 名称 + 价格 + meso 图标），但记录服务端下发的
	// position 作为 BUY slot；buy() 复用 NpcShopActionPacket(slot,itemid,qty,true)。
	// ---------------------------------------------------------------------------
	UIShop::RepurchaseItem::RepurchaseItem(Texture cur, int32_t i, int16_t q, int32_t p, int16_t pos)
		: currency(cur), id(i), qty(q), price(p), position(pos)
	{
		namelabel = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::MINESHAFT);
		pricelabel = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::MINESHAFT);

		const ItemData& item = ItemData::get(id);
		if (item.is_valid())
		{
			icon = ItemData::get_display_icon(item.get_id());
			namelabel.change_text(item.get_name());
		}

		std::string mesostr = std::to_string(price);
		string_format::split_number(mesostr);
		pricelabel.change_text(mesostr + "meso");
	}

	void UIShop::RepurchaseItem::draw(Point<int16_t> pos) const
	{
		// 与 BuyItem::draw 完全一致的排布，保证回购行和商品行视觉同构。
		icon.draw(pos + Point<int16_t>(0, 42));
		namelabel.draw(pos + Point<int16_t>(40, 6));
		currency.draw(pos + Point<int16_t>(38, 29));
		pricelabel.draw(pos + Point<int16_t>(55, 24));
	}

	int32_t UIShop::RepurchaseItem::get_id() const { return id; }
	int16_t UIShop::RepurchaseItem::get_qty() const { return qty; }
	int16_t UIShop::RepurchaseItem::get_position() const { return position; }

	void UIShop::RepurchaseState::reset()
	{
		items.clear();
		offset = 0;
		lastslot = 0;
		selection = -1;
	}

	void UIShop::RepurchaseState::add(RepurchaseItem item)
	{
		items.push_back(item);
		lastslot++;
	}

	void UIShop::RepurchaseState::draw(Point<int16_t> parentpos, const Texture& selected) const
	{
		for (int16_t i = 0; i < 9; i++)
		{
			int16_t slot = i + offset;
			if (slot >= lastslot)
				break;

			auto itempos = Point<int16_t>(12, 116 + 40 * i);
			if (slot == selection)
				selected.draw(parentpos + itempos + Point<int16_t>(35, 8));
			items[slot].draw(parentpos + itempos);
		}
	}

	void UIShop::RepurchaseState::show_item(int16_t slot)
	{
		int16_t absslot = slot + offset;
		if (absslot < 0 || absslot >= lastslot)
			return;
		UI::get().show_item(Tooltip::Parent::SHOP, items[absslot].get_id());
	}

	void UIShop::RepurchaseState::buy() const
	{
		if (selection < 0 || selection >= lastslot)
			return;

		const RepurchaseItem& item = items[selection];
		int32_t itemid = item.get_id();
		int16_t buyqty = item.get_qty();
		// 关键：slot 用服务端 position（= shop.items.size()+index），>= items.size()，
		// 服务端 NPCShopHandler 据此走 repurchase 分支（197 MapleShop.java:121 同构）。
		int16_t slot = item.get_position();
		if (buyqty < 1)
			buyqty = 1;

		LOG(LOG_INFO, "[SHOP] repurchase BUY slot=" << slot << " id=" << itemid << " qty=" << buyqty);

		// 复用原生二次确认路径；BUY mode 不变，slot 越界即回购路由。
		const std::string question = Locale::text("shop.rebuy_confirm"); // 2026-12-01 i18n
		auto ondecide = [slot, itemid, buyqty](bool yes)
		{
			if (yes)
				NpcShopActionPacket(slot, itemid, buyqty, true).dispatch();
		};
		UI::get().emplace<UIYesNo>(question, ondecide);
	}

	void UIShop::RepurchaseState::select(int16_t selected)
	{
		int16_t slot = selected + offset;
		if (slot == selection)
			buy();
		else
			selection = slot;
	}

	void UIShop::SellState::reset()
	{
		items.clear();

		offset = 0;
		lastslot = 0;
		selection = -1;
		tab = InventoryType::Id::NONE;
	}

	void UIShop::SellState::change_tab(const Inventory& inventory, InventoryType::Id newtab, Texture meso)
	{
		tab = newtab;

		offset = 0;

		items.clear();

		int16_t slots = inventory.get_slotmax(tab);

		for (int16_t i = 1; i <= slots; i++)
		{
			if (int32_t item_id = inventory.get_item_id(tab, i))
			{
				int16_t count = inventory.get_item_count(tab, i);
				items.emplace_back(item_id, count, i, tab != InventoryType::Id::EQUIP, meso);
			}
		}

		lastslot = static_cast<int16_t>(items.size());
	}

	void UIShop::SellState::draw(Point<int16_t> parentpos, const Texture& selected) const
	{
		for (int16_t i = 0; i <= 8; i++)
		{
			int16_t slot = i + offset;

			if (slot >= lastslot)
				break;

			// 卖列起点 x≈236（原 243 在 220 宽选区内偏右）；纵向 y 沿用原生 116+42i。
			Point<int16_t> itempos(240, 116 + 40 * i);

			if (slot == selection)
				selected.draw(parentpos + itempos + Point<int16_t>(78, 8));

			items[slot].draw(parentpos + itempos);
		}
	}

	void UIShop::SellState::show_item(int16_t slot)
	{
		int16_t absslot = slot + offset;

		if (absslot < 0 || absslot >= lastslot)
			return;

		if (tab == InventoryType::Id::EQUIP)
		{
			int16_t realslot = items[absslot].get_slot();
			UI::get().show_equip(Tooltip::Parent::SHOP, realslot);
		}
		else
		{
			int32_t itemid = items[absslot].get_id();
			UI::get().show_item(Tooltip::Parent::SHOP, itemid);
		}
	}

	void UIShop::SellState::sell(bool skip_confirmation) const
	{
		if (selection < 0 || selection >= lastslot)
			return;

		const SellItem& item = items[selection];
		int32_t itemid = item.get_id();
		int16_t sellable = item.get_sellable();
		int16_t slot = item.get_slot();

		if (sellable > 1)
		{
			const std::string question = Locale::text("shop.sell_quantity"); // 2026-12-01 i18n

			auto onenter = [itemid, slot](int32_t qty)
			{
				auto shortqty = static_cast<int16_t>(qty);

				NpcShopActionPacket(slot, itemid, shortqty, false).dispatch();
			};

			UI::get().emplace<UIEnterNumber>(question, onenter, sellable, 1);
		}
		else if (sellable > 0)
		{
			if (skip_confirmation)
			{
				NpcShopActionPacket(slot, itemid, 1, false).dispatch();
				return;
			}

			const std::string question = Locale::text("shop.sell_confirm"); // 2026-12-01 i18n

			auto ondecide = [itemid, slot](bool yes)
			{
				if (yes)
					NpcShopActionPacket(slot, itemid, 1, false).dispatch();
			};

			UI::get().emplace<UIYesNo>(question, ondecide);
		}
	}

	void UIShop::SellState::select(int16_t selected)
	{
		int16_t slot = selected + offset;

		if (slot == selection)
			sell(false);
		else
			selection = slot;
	}
}