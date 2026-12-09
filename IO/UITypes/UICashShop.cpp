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
#include "UICashShop.h"

#include "UICashGachapon.h"
#include "UICharInfo.h"
#include "UIItemInventory.h"
#include "UIMiscShells.h" // 2026-12-04 含 UICashNameChange/UICashTransferWorld
#include "UIRemoteGachapon.h"
#include "UISoftKey.h"
#include "UINotice.h"
#include "UICashBuyConfirm.h"

#include "../UI.h"
#include "../Window.h"
#include "../KeyAction.h"

#include "../Components/MapleButton.h"

#include "../../Gameplay/Stage.h"
#include "../../Character/Player.h"
#include "../../Character/CharStats.h"
#include "../../Constants.h"
#include "../../Data/EquipData.h"
#include "../../Graphics/DrawArgument.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/UiWindowOpen.h"

#include "../../Net/Packets/GameplayPackets.h"
#include "../../Net/Packets/LoginPackets.h"
#include "../../Net/Packets/CashShopPackets.h"
#include "../../Net/Packets/MiscOutPackets.h"
#include "../../Configuration.h"
#include "../../Util/Misc.h"
#include "../../Util/Locale.h"

#include "../UIStateCashShop.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UICashShop::UICashShop() : preview_index(0), menu_index(0), category_sub(0), promotion_index(0), mvp_grade(1), mvp_exp(0.07f), list_offset(0)
	{
		nl::node CashShop = nl::nx::UI["CashShop.img"];
		// 2026-12-04：商城外围全屏背景（参考端同款，两端原始资源一致）。
		nl::node Ezorsia = nl::nx::UI["MapleEzorsiaV2wzfiles.img"];
		if (Ezorsia && Ezorsia["Base"]["backgrnd"])
			fullbg_sprite = Ezorsia["Base"]["backgrnd"];
		nl::node Base = CashShop["Base"];
		nl::node backgrnd = Base["backgrnd"];
		nl::node BestNew = Base["BestNew"];
		nl::node Preview = Base["Preview"];
		// 2026-12-03：原生 PreviewOnOff 开关资源（IDA OnCreate SP_3133/3134 + GetObjectA 实证）。
		nl::node POnOff = Base["PreviewOnOff"];
		if (POnOff) { preview_onoff_on = POnOff["On"]["0"]; preview_onoff_off = POnOff["Off"]["0"]; }
		nl::node CSTab = CashShop["CSTab"];
		// 本包无 CSGLChargeNX；充值/查询走 CSStatus（Angel CCSWnd_Status）。
		nl::node CSGLChargeNX = CashShop["CSGLChargeNX"];
		if (!CSGLChargeNX)
			CSGLChargeNX = CSTab["CSGLChargeNX"];
		nl::node CSStatus = CashShop["CSStatus"];
		nl::node CSPromotionBanner = CashShop["CSPromotionBanner"];
		nl::node CSMVPBanner = CashShop["CSMVPBanner"];
		nl::node CSItemSearch = CashShop["CSItemSearch"];
		nl::node CSChar = CashShop["CSChar"];
		nl::node CSList = CashShop["CSList"];
		nl::node CSEffect = CashShop["CSEffect"];

		sprites.emplace_back(backgrnd);
		// [R6] BestNew 可选；热销榜槽位由 backgrnd 烘焙 + GetBestRect 命中，不依赖 BestNew 贴图。
		if (BestNew)
			BestNew_dim = Texture(BestNew).get_dimensions();

		for (size_t i = 0; i < 3; i++)
			preview_sprites[i] = Preview[i];

		// CCSWnd_Char：PreviewOnOff Tab @ (141,11) 起；预览层 CreateLayer(24,40,212,165)。
		for (size_t i = 0; i < 3; i++)
		{
			nl::node dis = Base["Tab"]["Disable"][i];
			nl::node en = Base["Tab"]["Enable"][i];
			if (dis && en)
				buttons[Buttons::BtPreview1 + i] = std::make_unique<TwoSpriteButton>(
					dis, en, Point<int16_t>(
						// 2026-12-03：图宽25，旧间距17重叠8px→改26留1px间隙。
					static_cast<int16_t>(WND_CHAR_X + 141 + static_cast<int16_t>(i * 26)),
						static_cast<int16_t>(WND_CHAR_Y + 11)));
		}
		if (auto it = buttons.find(Buttons::BtPreview1); it != buttons.end() && it->second)
			it->second->set_state(Button::State::PRESSED);

		// CCSWnd_Status @ (254,530)：BtCharge/Check/Coupon/Exit 相对 Status 的 Angel 立即数。
		try_maple_btn(buttons, Buttons::BtChargeNX, CSStatus["BtCharge"],
			Point<int16_t>(WND_STATUS_X + 248, WND_STATUS_Y + 13), "UICashShop");
		try_maple_btn(buttons, Buttons::BtChargeRefresh, CSStatus["BtCheck"],
			Point<int16_t>(WND_STATUS_X + 289, WND_STATUS_Y + 13), "UICashShop");
		try_maple_btn(buttons, Buttons::BtCoupon, CSStatus["BtCoupon"],
			Point<int16_t>(WND_STATUS_X + 330, WND_STATUS_Y + 13), "UICashShop");
		try_maple_btn(buttons, Buttons::BtExit, CSStatus["BtExit"],
			Point<int16_t>(WND_STATUS_X + 378, WND_STATUS_Y + 15), "UICashShop");
		// 可选扩展钮（本包常缺）：缺失则 SoftKey 兜底。
		try_maple_btn(buttons, Buttons::BtWish, CSStatus["BtWish"],
			Point<int16_t>(WND_STATUS_X + 10, WND_STATUS_Y + 6), "UICashShop");
		try_maple_btn(buttons, Buttons::BtMileage, CSStatus["BtMileage"],
			Point<int16_t>(WND_STATUS_X + 60, WND_STATUS_Y + 6), "UICashShop");
		try_maple_btn(buttons, Buttons::BtHelp, CSStatus["BtHelp"],
			Point<int16_t>(WND_STATUS_X + 110, WND_STATUS_Y + 6), "UICashShop");
		// 2026-12-04 顶层购物车钮（原生 Base/BtCart 76x18）→本地购物车容器。
		try_maple_btn(buttons, Buttons::BtCartPanel, Base["BtCart"],
			Point<int16_t>(WND_STATUS_X + 155, WND_STATUS_Y + 6), "UICashShop");

		// CSTab/Tab 子键为 "1".."9"；Tab 子窗 @ (272,17)。
		for (size_t i = 0; i < 9; i++)
			menu_tabs[i] = CSTab["Tab"][i + 1];

		// 背包类型切换页签：Base/Tab2/Enable|Disable/0..4（2026-11-18 IMG 实测存在）。
		// 旧实现完全没读取这组节点 → 左侧背包只有烘焙格子、没有可切换的类型 tab。
		// 2026-12-04 补背包分类tab背板（MinMS draw_backpack_tabs 复刻）：
		// Tab2只是文字标签层，底下还有 UIWindow.img/Item/New/Tab0(灰)/Tab1(粉) 厚背板。
		nl::node bag_plates = nl::nx::UI["UIWindow.img"]["Item"]["New"];
		for (size_t i = 0; i < 5; i++)
		{
			bag_tab_enable[i] = Base["Tab2"]["Enable"][i];
			bag_tab_disable[i] = Base["Tab2"]["Disable"][i];
			bag_tab_plate_idle[i] = Texture(bag_plates["Tab0"][i]);
			bag_tab_plate_selected[i] = Texture(bag_plates["Tab1"][i]);
		}

		// 右侧热销榜图标初值；榜单数据异步到达后由 refresh_best_icons 重建。
		refresh_best_icons();

		// 2026-12-03 真机收口：参考端角色ID/账号ID为黑色字、无黄色字。
		// 2026-12-03：角色ID/账号ID 右对齐于白框右缘(x243)。
		job_label = Text(Text::Font::A11B, Text::Alignment::RIGHT, Color::Name::BLACK, "");
		name_label = Text(Text::Font::A11B, Text::Alignment::RIGHT, Color::Name::BLACK, "");
		cs_meta_label = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::DARKGREY, "");
		item_empty_notice = Text(Text::Font::A11B, Text::Alignment::CENTER, Color::Name::MINESHAFT, Locale::text("cashshop.empty_notice"));
		cart_notice = Text(Text::Font::A11B, Text::Alignment::LEFT, Color::Name::YELLOW, "", 320);
		refresh_identity();
		refresh_cs_meta();

		// [R6] 推广/MVP 条本包常缺；有则贴在 List 上方空白，不越 800 高。
		if (CSPromotionBanner)
		{
			has_promotion = true;
			promotion_pos = Point<int16_t>(WND_LIST_X, 40);
			if (CSPromotionBanner["shadow"])
				sprites.emplace_back(CSPromotionBanner["shadow"], promotion_pos);
			if (CSPromotionBanner["basic"])
				promotion_sprites.emplace_back(CSPromotionBanner["basic"]);
			if (CSPromotionBanner["BtNext"])
				buttons[Buttons::BtNext] = std::make_unique<MapleButton>(CSPromotionBanner["BtNext"], promotion_pos);
			if (CSPromotionBanner["BtPrev"])
				buttons[Buttons::BtPrev] = std::make_unique<MapleButton>(CSPromotionBanner["BtPrev"], promotion_pos);
		}

		if (CSMVPBanner)
		{
			has_mvp = true;
			for (size_t i = 0; i < 7; i++)
				mvp_sprites[i] = CSMVPBanner["grade"][i];
			mvp_pos = Point<int16_t>(10, 560);
			if (CSMVPBanner["BtDetailPackage"])
				buttons[Buttons::BtDetailPackage] = std::make_unique<MapleButton>(CSMVPBanner["BtDetailPackage"], mvp_pos);
			if (CSMVPBanner["BtNonGrade"])
				buttons[Buttons::BtNonGrade] = std::make_unique<MapleButton>(CSMVPBanner["BtNonGrade"], mvp_pos);
			if (buttons.count(Buttons::BtDetailPackage) && buttons[Buttons::BtDetailPackage])
				buttons[Buttons::BtDetailPackage]->set_active(mvp_grade);
			if (buttons.count(Buttons::BtNonGrade) && buttons[Buttons::BtNonGrade])
				buttons[Buttons::BtNonGrade]->set_active(!mvp_grade);
			if (CSMVPBanner["gage"][0] && CSMVPBanner["gage"][1] && CSMVPBanner["gage"][2])
				mvp_gauge = Gauge(
					Gauge::Type::CASHSHOP,
					CSMVPBanner["gage"][0],
					CSMVPBanner["gage"][2],
					CSMVPBanner["gage"][1],
					84,
					0.0f
				);
		}

		Point<int16_t> search_pos = Point<int16_t>(WND_SEARCH_X, WND_SEARCH_Y);
		if (CSItemSearch["backgrnd"])
			sprites.emplace_back(CSItemSearch["backgrnd"], search_pos);
		if (CSItemSearch["search"])
			sprites.emplace_back(CSItemSearch["search"], search_pos + Point<int16_t>(0, 0));
		// F 搜索钮：CSItemSearch/BtSearch（live WZ 实测存在），点击弹 UISoftKey 本地输入。
		try_maple_btn(buttons, Buttons::BtSearch, CSItemSearch["BtSearch"],
			search_pos + Point<int16_t>(0, 0), "UICashShop");

		// CCSWnd_Char OnCreate：BtBuyAvatar(16,237) / Default(101,237) / Takeoff(187,237)。
		try_maple_btn(buttons, Buttons::BtBuyAvatar, CSChar["BtBuyAvatar"],
			Point<int16_t>(WND_CHAR_X + 16, WND_CHAR_Y + 237), "UICashShop");
		try_maple_btn(buttons, Buttons::BtDefaultAvatar, CSChar["BtDefaultAvatar"],
			Point<int16_t>(WND_CHAR_X + 101, WND_CHAR_Y + 237), "UICashShop");
		try_maple_btn(buttons, Buttons::BtTakeoffAvatar, CSChar["BtTakeoffAvatar"],
			Point<int16_t>(WND_CHAR_X + 187, WND_CHAR_Y + 237), "UICashShop");
		try_maple_btn(buttons, Buttons::BtSaveAvatar, CSChar["BtSaveAvatar"],
			Point<int16_t>(WND_CHAR_X + 16, WND_CHAR_Y + 260), "UICashShop");
		try_maple_btn(buttons, Buttons::BtInventory, CSChar["BtInventory"],
			Point<int16_t>(WND_CHAR_X + 101, WND_CHAR_Y + 260), "UICashShop");

		// E 扩栏五钮：CSInventory/BtEx*（live WZ 实测存在），竖排在背包格右侧。
		// 2026-12-03：点击弹确认框→发 0x06/0x07（cash=4 抵用券钱包，服务端钉死）。
		{
			nl::node CSInventory = CashShop["CSInventory"];
			const nl::node ext_nodes[5] = {
				CSInventory["BtExEquip"], CSInventory["BtExConsume"], CSInventory["BtExInstall"],
				CSInventory["BtExEtc"], CSInventory["BtExTrunk"]
			};
			for (uint8_t i = 0; i < 5; i++)
			{
				try_maple_btn(buttons, Buttons::BtExtEquip + i, ext_nodes[i],
					Point<int16_t>(EXT_BTN_X, static_cast<int16_t>(EXT_BTN_Y0 + EXT_BTN_DY * i)),
					"UICashShop");
				// 2026-12-03：显式加载 normal/disabled 帧，draw() 按可用性直接绘。
				if (UiAssetResolve::usable(ext_nodes[i]["normal"]["0"]))
					ext_slot_icons[i] = Texture(ext_nodes[i]["normal"]["0"]);
				if (UiAssetResolve::usable(ext_nodes[i]["disabled"]["0"]))
					ext_slot_disabled[i] = Texture(ext_nodes[i]["disabled"]["0"]);
			}
		}

		if (CSStatus["Number"])
			charge_charset = Charset(CSStatus["Number"], Charset::Alignment::RIGHT);
		else if (CSGLChargeNX && CSGLChargeNX["Number"])
			charge_charset = Charset(CSGLChargeNX["Number"], Charset::Alignment::RIGHT);

		item_base = CSList["Base"];
		item_line = Base["line"];
		// PicturePlate/NoItem =「正在准备商品」大弹层；仅商品目录为空时居中画在 List 区。
		if (CashShop["PicturePlate"]["NoItem"])
			item_none = CashShop["PicturePlate"]["NoItem"];
		else if (Base["noItem"])
			item_none = Base["noItem"];

		// A4 083 原生角标：CSEffect 6 语义子组各是一段多帧动画（节点带 delay）。
		// 旧实现把 82 个扁平子节点塞进 item_labels[] 再按 Label+1 索引——
		// Label 枚举 NEW=14/HOT=5/SALE=17 全越界，角标从不显示。改为按子组名
		// 建立 Animation，播放原生 new/sale/hot/event/time/effect 角标。
		{
			static const char* const FX_NAMES[6] = {
				"new", "sale", "hot", "event", "time", "effect"
			};
			for (uint8_t k = 0; k < 6; k++)
			{
				nl::node grp = CSEffect[FX_NAMES[k]];
				if (!grp)
					continue;
				// Sprite(node) 内部按子节点序 + delay 组装多帧动画。
				effect_labels[k] = Sprite(grp);
			}
		}

		// A6 折扣数字：CSDiscount 数字贴图族与现有 Text（A13B + split_number
		// + (N%)）语义等价；为免坐标回归，保留 Text 呈现，不加载贴图死代码。

		// A1/A2 PicturePlate 原生说明图（帮助/赠礼/空态）。
		{
			nl::node plate = CashShop["PicturePlate"];
			if (plate["HowTo"]) howto_sheet = Sprite(plate["HowTo"]);
			if (plate["HowToGift"]) howto_gift_sheet = Sprite(plate["HowToGift"]);
			if (plate["ShortcutHelp"]) shortcut_help_sheet = Sprite(plate["ShortcutHelp"]);
		}

		rebuild_items();

		// GetPlateRect + SetPlateNo：Buy @ plate+(80,53)，Gift @ +(119,53)。
		for (size_t i = 0; i < MAX_ITEMS; i++)
		{
			const int col = static_cast<int>(i % 2);
			const int row = static_cast<int>(i / 2);
			const int16_t plate_x = static_cast<int16_t>(WND_LIST_X + PLATE_DX * col);
			const int16_t plate_y = static_cast<int16_t>(WND_LIST_Y + 2 + PLATE_DY * row);
			try_maple_btn(buttons, Buttons::BtBuy + static_cast<uint16_t>(i), CSList["BtBuy"],
				Point<int16_t>(static_cast<int16_t>(plate_x + 80), static_cast<int16_t>(plate_y + 53)), "UICashShop");
			try_maple_btn(buttons, Buttons::BtGift + static_cast<uint16_t>(i), CSList["BtGift"],
				Point<int16_t>(static_cast<int16_t>(plate_x + 119), static_cast<int16_t>(plate_y + 53)), "UICashShop");
			// 2026-12-04 购物车钮：CSList/BtReserve(37x19)。原+148与Gift@119(占119..156)
			// 重叠8px→改+158(占158..195)，与Buy/Gift同2px间隙、不超plate宽200。
			try_maple_btn(buttons, Buttons::BtCart + static_cast<uint16_t>(i), CSList["BtReserve"],
				Point<int16_t>(static_cast<int16_t>(plate_x + 158), static_cast<int16_t>(plate_y + 53)), "UICashShop");

			// Align with MinMS: A13B/BLACK, LEFT-aligned = dark ink on the light card bg.
			// 2026-11-18：与 MinMS 对齐，商品名/价/折扣统一 A13B（旧折扣行降级 A11M
			// 造成"商品信息字体不对"）。四行都是黑字落在 CSList/Base 浅色文字面板。
			item_name[i] = Text(Text::Font::A13B, Text::Alignment::LEFT, Color::Name::BLACK);
			item_price[i] = Text(Text::Font::A13B, Text::Alignment::LEFT, Color::Name::BLACK);
			item_discount[i] = Text(Text::Font::A13B, Text::Alignment::LEFT, Color::Name::BLACK);
			item_percent[i] = Text(Text::Font::A13B, Text::Alignment::LEFT, Color::Name::TORCHRED);
		}

		// 2026-11-30 对齐 083：分页改为可点数字条，移除旧的 MonsterBook 箭头按钮
		// （参考端分页是 1|2|3|4|5 数字、无箭头）。page_hits 命中见 send_cursor。
		// 2026-11-30：可点数字分页条，LEFT 对齐（命中区按 page_hits 逐格算）。
		page_label = Text(Text::Font::A13B, Text::Alignment::LEFT, Color::Name::WHITE, ""); // 2026-12-03 分页白字
		sync_page_chrome();

		// 4 模式 tab 文字（locale 新键，zh/en 双语）；选中态用 ColorBox 底层着色。
		for (uint8_t i = 0; i < 4; i++)
			mode_labels[i] = Text(Text::Font::A11B, Text::Alignment::CENTER, Color::Name::YELLOW,
			                      Locale::text("cashshop.mode" + std::to_string(i)));

		// 2026-12-04 背包滑动条：范围 backpack_view Y≈480..582，x≈160；回调改起始行。
		// 2026-12-06 P0: 两个slider轨道收缩buttonheight，避免下箭头溢出所属区域。
		const int16_t SLIDER_BTN_H = 25; // VScr系列下箭头估值，真机可微调
		backpack_slider = Slider(4, Range<int16_t>(480, 582 - SLIDER_BTN_H), 160, 1, 1,
			[this](bool upwards) {
				backpack_scroll_row = std::clamp<int16_t>(
					static_cast<int16_t>(backpack_scroll_row) + (upwards ? -1 : 1), 0, backpack_rowmax);
			});

		// 2026-12-05 已购区可见滑动块：右缘x=231, y=349..419(2行70px)，拖动统一改purch_offset。
		purch_slider = Slider(4, Range<int16_t>(349, 419 - SLIDER_BTN_H), 231, 1, 2,
			[this](bool upwards) {
				change_purch_page(upwards ? -1 : 1);
			});
		update_items();
		dimension = Texture(backgrnd).get_dimensions();
		// 2026-12-04：不改分辨率后商城窗须居中于当前视口（原靠锁800x600使(0,0)恰好居中）。
		center_on_screen();

		// CUIAvatar：拷贝进店角色外观；update 跟帧 + 货板点击试穿。
		try
		{
			avatar_look = Stage::get().get_player().get_look();
			avatar_look.set_direction(false);
			avatar_look.set_stance(Stance::Id::STAND1);
			avatar_baseline = avatar_look;
		}
		catch (...)
		{
			// 商城可在无角色上下文打开（调试预览）；留默认 look 不绘制异常体。
		}

		// 2026-12-03：预览角色发言输入框（Angel CCSWnd_Char ID=1003 @(50,214,182x15)）。
		// Enter 文本非空→预览角色头顶冒 5000ms 气泡（CChatBalloon::MakeBalloon 1000玩家分支）。
		preview_chat_field = Textfield(
			Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
			Rectangle<int16_t>(
				Point<int16_t>(WND_CHAR_X + 50, WND_CHAR_Y + 214),
				Point<int16_t>(WND_CHAR_X + 50 + 182, WND_CHAR_Y + 214 + 15)),
			60, 11);
		preview_chat_field.set_accept_unicode(true);
		preview_chat_field.set_text_shift(Point<int16_t>(0, -9));
		preview_chat_field.set_enter_callback([this](std::string text) {
			// 去首尾空格；空则不发言。
			while (!text.empty() && text.front() == ' ') text.erase(text.begin());
			while (!text.empty() && text.back() == ' ') text.pop_back();
			if (text.empty()) return;
			preview_balloon.change_text(text); // duration=4000，draw()每帧画，update()计时
			LOG(LOG_DEBUG, "UICashShop: preview chat balloon len=" << text.size());
			preview_chat_field.change_text("");
		});

		init_preview_sandbox();
		CheckCashPacket().dispatch();
	}

	void UICashShop::draw_cash_badge(Point<int16_t> slot_tl, int16_t slot_size) const
{
	// 2026-12-05：083原生现金角标 CashShop.img/CashItem/0（13x13 ARGB8888，orange-wz实证）。
	// MinMS draw_side_cash_badge@2397-2422 复刻：角标落在格子右下角。
	static const Texture mark = nl::nx::UI["CashShop.img"]["CashItem"]["0"];
	if (!mark.is_valid())
		return;
	const Point<int16_t> badge_pos = position + slot_tl + Point<int16_t>(slot_size, slot_size);
	mark.draw(badge_pos);
}

void UICashShop::draw_icon_in_slot(const Texture& icon, Point<int16_t> slot_pos,
	                                  int16_t slot_size)
	{
		if (!icon.is_valid())
			return;
		const Point<int16_t> dim = icon.get_dimensions();
		const int16_t maxdim = std::max(dim.x(), dim.y()) > 0 ? std::max(dim.x(), dim.y()) : 1;
		const float fit_scale = std::min(2.0f, static_cast<float>(slot_size) / maxdim);
		const int16_t scaled_w = static_cast<int16_t>(dim.x() * fit_scale + 0.5f);
		const int16_t scaled_h = static_cast<int16_t>(dim.y() * fit_scale + 0.5f);
		const Point<int16_t> inset(
			static_cast<int16_t>((slot_size - scaled_w) / 2),
			static_cast<int16_t>((slot_size - scaled_h) / 2));
		// 2026-11-28 真机反馈修复「商品图标整体偏上、不在格子中心」：
		// DrawArgument::get_rectangle:134 是 `rlt = pos - center - origin`，
		// 即绘制左上角 = pos - origin*scale（get_rectangle 内按 xscale/yscale 缩放）。
		// 想让图标左上角落在 槽位左上角+inset，必须传 pos = 槽位+inset+origin*scale。
		// 上一轮误把 origin 补偿当"二次偏移"删掉，导致 pos-origin 后整体上移 origin，
		// 图标偏上偏左。这里按缩放后的 origin 精确补偿（与 UISkillBook/UIMapInfoPanel
		// 等 `cell + icon.get_origin()` 同口径），使图标真正居中于白格。
		const Point<int16_t> origin = icon.get_origin();
		const Point<int16_t> anchor = slot_pos + inset + Point<int16_t>(
			static_cast<int16_t>(origin.x() * fit_scale),
			static_cast<int16_t>(origin.y() * fit_scale));
		icon.draw(DrawArgument(anchor, fit_scale, fit_scale));
	}

	UICashShop::EffectKind UICashShop::effect_kind_for(const Item& item)
	{
		// 083 原生角标优先级：折扣 > 热卖 > 新品/事件/限时（按 Label 语义）。
		// item.discount_price 来自 Commodity 覆盖表（BONUS/PRICE 位），
		// priority>=8 是热卖（与 rebuild_items 的 HOT 判定同源）。
		if (item.discount_price > 0)
			return FX_SALE;
		switch (item.label)
		{
		case Item::Label::NEW:      return FX_NEW;
		case Item::Label::EVENT:    return FX_EVENT;
		case Item::Label::TIME:     return FX_TIME;
		case Item::Label::HOT:      return FX_HOT;
		case Item::Label::SALE:     return FX_SALE;
		case Item::Label::BONUS:
		case Item::Label::SPECIAL_PRICE: return FX_EFFECT;
		default: break;
		}
		// rebuild_items 在 priority>=8 时已把 label 置 HOT，故此处
		// 无需再查 catalog 兜底，仅靠 label 已覆盖热卖角标。
		return FX_NONE;
	}

	void UICashShop::draw(float inter) const
	{
		// 2026-12-04：先铺商城外围全屏背景（参考端蓝色云朵蘑菇），再画800x600商城窗。
		if (fullbg_sprite.width() > 0)
		{
			const int16_t vw = Constants::Constants::get().get_viewwidth();
			const int16_t vh = Constants::Constants::get().get_viewheight();
			fullbg_sprite.draw(Point<int16_t>(
				static_cast<int16_t>((vw - fullbg_sprite.width()) / 2),
				static_cast<int16_t>((vh - fullbg_sprite.height()) / 2)), inter);
		}
		UIElement::draw_sprites(inter);

		// CCSWnd_Char CreateLayer 预览区 (24,40) 212×165。
		if (preview_index < 3)
			preview_sprites[preview_index].draw(
				position + Point<int16_t>(WND_CHAR_X + PREVIEW_WELL_X, WND_CHAR_Y + PREVIEW_WELL_Y), inter);

		// 2026-12-03 PreviewOnOff：开态画 ON 黄框(井左上)、关态画 OFF 标签(井内122,18)，
		// 画在立绘前（原生 On/Off 层追加层尾、在角色名之前）。坐标真机校准。
		if (preview_control_enabled)
		{
			if (preview_onoff_on.width() > 0)
				// 2026-12-03：ON帧内嵌标签在帧内(x76..108,y1..21)，原点设(19,4)使标签落点击区(95..127,5..25)。
				preview_onoff_on.draw(position + Point<int16_t>(WND_CHAR_X + 19, WND_CHAR_Y + 4), inter);
		}
		else
		{
			if (preview_onoff_off.width() > 0)
				// 2026-12-03：OFF标签(35x21)移到点击区左侧(x=95,y=5)对齐点击位置。
				preview_onoff_off.draw(position + Point<int16_t>(WND_CHAR_X + 95, WND_CHAR_Y + 5), inter);
		}

		// 预览沙盒：CharLook 画在井内脚底（跟 preview_actor）。
		// Cash effect behind the character (z < 0).
		if (preview_effect_item_id > 0 && preview_effect_below)
			preview_effect.draw(DrawArgument(position + Point<int16_t>(WND_CHAR_X, WND_CHAR_Y) + preview_feet_art()), 0.0f);

		avatar_look.draw(
			DrawArgument(position + Point<int16_t>(WND_CHAR_X, WND_CHAR_Y) + preview_feet_art()),
			inter);

		// 2026-12-03：预览发言输入框 + 角色头顶气泡。
		preview_chat_field.draw(Point<int16_t>(0, 0));
		// 2026-12-03 真机修复：气泡锚定角色脚底上方85px（对齐正常聊天气泡 Char.cpp:138
		// chatballoon.draw(absp-Point(0,85))），旧写死(130,18)比头顶高约63px。
		preview_balloon.draw(position + Point<int16_t>(WND_CHAR_X, WND_CHAR_Y) + preview_feet_art() - Point<int16_t>(0, 85));

		// Preview pet lives in the same well-local coordinate space as the actor.
		if (preview_pet.get_itemid() > 0)
			preview_pet.draw(
				position.x() + WND_CHAR_X + PREVIEW_WELL_X,
				position.y() + WND_CHAR_Y + PREVIEW_WELL_Y,
				inter);

		// Cash effect in front of the character (z >= 0).
		if (preview_effect_item_id > 0 && !preview_effect_below)
			preview_effect.draw(DrawArgument(position + Point<int16_t>(WND_CHAR_X, WND_CHAR_Y) + preview_feet_art()), 0.0f);

		// 2026-12-03 真机修复：删除运行时 mode_labels 黄字层——它画在 MODE_TAB_Y=214，
		// 与预览发言输入框(WND_CHAR_Y+214)完全撞车，且三按钮已有 CSChar 贴图文字(y237)，
		// 这层是自创重复层（违反"文字图片不补字"）。保留 hit_mode_tab 命中(:1201)不影响切换。
		// draw_mode_tabs();

		// CSTab 子窗 @ (272,17)；Tab 贴图 508×78。
		if (menu_index < 9)
			menu_tabs[menu_index].draw(position + Point<int16_t>(WND_TAB_X, WND_TAB_Y), inter);

		// 二级分类栏（MinMS draw_category_sub_tabs）
		draw_category_sub_tabs();

		// 2026-12-03 真机修复：WZ Base/backgrnd 烘焙"角色ID/账号ID"蓝字标签在 x≈29、
		// y≈273/294，后面留白框 x≈73..245。旧值画在(8,4)预览标题区→标签后空白。
		// 值改画进留白框，两行对齐（若真机显示职业名/角色名而非数字，再换ID数据源）。
		// 2026-12-03 真机修复：值偏下/贴右——按墨迹API居中于两行虚线框(y272..284/y291..303)，
		// 右对齐于白框右缘x243。cs_meta_label(仓库/礼物/心愿计数)原生标题栏没有，不再绘制。
		{
			const int16_t ink_h1 = static_cast<int16_t>(job_label.height() - job_label.ink_offset());
			job_label.draw(position + Point<int16_t>(243,
				job_label.y_for_ink_top(static_cast<int16_t>(272 + (13 - ink_h1) / 2))));
			const int16_t ink_h2 = static_cast<int16_t>(name_label.height() - name_label.ink_offset());
			name_label.draw(position + Point<int16_t>(243,
				name_label.y_for_ink_top(static_cast<int16_t>(291 + (13 - ink_h2) / 2))));
		}

		if (has_promotion && !promotion_sprites.empty())
			promotion_sprites[promotion_index].draw(position + promotion_pos, inter);

		if (has_mvp)
		{
			mvp_sprites[mvp_grade].draw(position + mvp_pos, inter);
			mvp_gauge.draw(position + mvp_pos);
		}

		// 余额数字右对齐到 Status 输入框右段；蓝字标签(点券余额/信用点数/抵用券)
		// 是 CSStatus 贴图自绘在框左侧(x~280-320)，数字必须靠右(x~470)才不重叠。
		// MinMS BALANCE_VALUE_X=462 同思路：标签在左、数值在右。
		int32_t nx = 0;
		int32_t maple = 0;
		int32_t prepaid = 0;
		if (UIStateCashShop::cash_balances_ready)
		{
			nx = UIStateCashShop::cash_nx_credit;
			maple = UIStateCashShop::cash_maple_point;
			prepaid = UIStateCashShop::cash_nx_prepaid;
		}
		else
		{
			maple = static_cast<int32_t>(Setting<MaplePointsLocal>::get().load());
		}
		// CSStatus["Number"] 在本包常为空节点（Charset 空则 draw 无输出），
		// 改用 Text 右对齐自绘三币种。2026-11-18 按 backgrnd.png 实测校正：
		// 白色输入框 x≈280..485、三行虚线 y≈548/564/580；旧值 charge_pos=(470,538)
		// 偏右且整体偏上，数字压在蓝字标签行。现对齐到框右侧 x=485、y=546 起。
		// A5 083 原生余额图标：数字右对齐到 x=484，图标贴在数字左缘。
		// 2026-12-03：原生余额行无图标，cash_icons 参数不再使用（保留签名）。
		// 2026-12-03 真机修复：三行金额偏下出屏——改用墨迹API垂直居中于 backgrnd 白底框
		// （orange-wz 实测白框 y=542..553/555..567/569..581），字体无关精确定位。
		auto draw_balance = [&](int32_t value, int16_t band_top, int16_t band_h, const Texture& icon)
		{
			std::string balance_text = std::to_string(value);
			string_format::split_number(balance_text);
			Text label(Text::Font::A13B, Text::Alignment::RIGHT, Color::Name::BLACK, balance_text);
			const int16_t ink_h = static_cast<int16_t>(label.height() - label.ink_offset());
			const int16_t ink_top = static_cast<int16_t>(band_top + (band_h - ink_h) / 2);
			const int16_t draw_y = label.y_for_ink_top(ink_top);
			label.draw(position + Point<int16_t>(484, draw_y));
			// 2026-12-03：原生 CCSWnd_Status::Draw@0x4bc713 三行余额只画数字、无图标——删图标。
			(void)icon;
		};
		draw_balance(nx, 542, 12, cash_icons[0]);
		draw_balance(maple, 555, 13, cash_icons[1]);
		draw_balance(prepaid, 569, 13, cash_icons[2]);

		if (items.empty())
		{
			// A1 083 原生空态：优先画 PicturePlate/HowTo（406×404 原生说明图），
			// 贴图缺失才退回纯文字「正在准备商品」。居中于 List 子窗。
			Point<int16_t> list_center = position + Point<int16_t>(
				static_cast<int16_t>(WND_LIST_X + 206),
				static_cast<int16_t>(WND_LIST_Y + 200));
			// A1 083 原生空态说明图：购物车/赠礼页签(menu_index==8)用 HowToGift，
			// 其它页签用 HowTo；贴图尺寸 406×404 / 406×291 居中于 List 子窗。
			const Sprite& sheet = (menu_index == 8 && howto_gift_sheet.width() > 0)
				? howto_gift_sheet : howto_sheet;
			if (sheet.width() > 0)
				sheet.draw(list_center - sheet.get_dimensions() / 2, inter);
			else
				item_empty_notice.draw(list_center - item_empty_notice.dimensions() / 2);
		}
		else
		{
			item_line.draw(position + Point<int16_t>(WND_LIST_X, static_cast<int16_t>(WND_LIST_Y + 410)), inter);
		}

		for (size_t i = 0; i < MAX_ITEMS; i++)
		{
			int16_t index = static_cast<int16_t>(i + list_offset);
			if (index < 0 || index >= static_cast<int16_t>(items.size()))
				continue;

			const int col = static_cast<int>(i % 2);
			const int row = static_cast<int>(i / 2);
			const Point<int16_t> plate = position + Point<int16_t>(
				static_cast<int16_t>(WND_LIST_X + PLATE_DX * col),
				static_cast<int16_t>(WND_LIST_Y + 2 + PLATE_DY * row));
			Item item = items[static_cast<size_t>(index)];

			item_base.draw(plate, inter);
			// CSList/Base 白色 icon well (5,5)..(68,68)，图标居中填入 64x64 槽。
			draw_icon_in_slot(item.get_icon(), plate + Point<int16_t>(5, 5), 64);
			// 2026-12-05：现金道具右下角标识（CashShop.img/CashItem/0）。
			draw_cash_badge(plate + Point<int16_t>(5, 5), 64);

			// 2026-11-28 真机纠正：CSEffect/hot 等是 46~60px 的「HOT」大字动画，
			// 直接画会盖住整个商品格（真机截图 HOT 压在图标上方、严重破坏观感）；
			// 而 083 参考视频的商品卡**没有**这种大角标（小星星是道具图标自带）。
			// 故关闭角标叠加，恢复 083 原版观感。effect_labels/effect_kind_for
			// 保留（资源已解析），将来若确认原生角标正确用法可再启用。

			// 文字落在 CSList/Base 右侧浅色面板：图标井 x=5..68、分隔线 y≈24。
			// 2026-11-18 按贴图像素实测：名称行 y1..19、价格行 y25..71；
			// Text 位置是基线（GraphicsGL::drawtext line.position.y()），
			// A13B 13px 字高，基线放 y≈17 / y≈38 才能使字墨居中于两条浅色带。
			// 旧 y=12/32 使名称贴顶、售价偏上；这里下移到带中心。
			// 2026-12-03 真机：文字在有颜色背景矩形里垂直居中——商品名/价格用墨迹API
			// 精确居中于 CSList/Base 右侧白色信息面板，不再写死基线（字体切换后 bt 变化）。
			constexpr int16_t NAME_X = 74;
			auto ink_center_y = [](const Text& t, int16_t band_top, int16_t band_h) -> int16_t {
				const int16_t ink_h = static_cast<int16_t>(t.height() - t.ink_offset());
				return t.y_for_ink_top(static_cast<int16_t>(band_top + (band_h - ink_h) / 2));
			};
			item_name[i].draw(plate + Point<int16_t>(NAME_X, ink_center_y(item_name[i], 5, 15)));
			if (item_discount[i].get_text().empty())
				item_price[i].draw(plate + Point<int16_t>(NAME_X, ink_center_y(item_price[i], 30, 22)));
			else
			{
				item_discount[i].draw(plate + Point<int16_t>(NAME_X, ink_center_y(item_discount[i], 28, 12)));
				item_percent[i].draw(plate + Point<int16_t>(static_cast<int16_t>(NAME_X + 58), ink_center_y(item_percent[i], 28, 12)));
				item_price[i].draw(plate + Point<int16_t>(NAME_X, ink_center_y(item_price[i], 40, 12)));
			}
		}

		// 2026-11-18：移除 THIN_MINESHAFT 滑条——它和分页箭头/页码是两套并存的分页
		// 控件，观感就是"分页和分页切换 UI 错误"。本端统一走箭头 + 页码分页。
		// page_label 落在列表底边下方空白条 (x≈603, y≈503)。
		// 2026-11-28 真机纠正：分页原 y=+408(基线503)使字墨(≈494-503)压在
		// 最后一个商品卡底边/蓝条上沿；下移 10px 到 +418(基线513)，字墨落在
		// 商品区下方 y≈505-535 的空白蓝灰条内（与 083 参考一致）。
		// 数字条起点：原中心 x=WND_LIST_X+328，5 格×20 宽居中 → 起点减半宽。
		// 2026-12-03：分页数字垂直居中于蓝带(绝对 y505..523，相对WND_LIST_Y=95 → 410..428)。
		// 用墨迹API字体无关精确居中，替代写死的 +418。
		{
			const int16_t band_top = 505, band_h = 19;
			const int16_t ink_h = static_cast<int16_t>(page_label.height() - page_label.ink_offset());
			const int16_t ink_top = static_cast<int16_t>(band_top + (band_h - ink_h) / 2);
			// 2026-12-03 真机修复：分页页码偏右——改为居中于商品区(275..687,中心481)。
			const int16_t page_x = static_cast<int16_t>(WND_LIST_X + 206 - page_label.width() / 2);
			page_label.draw(position + Point<int16_t>(page_x, page_label.y_for_ink_top(ink_top)));
		}

		// ---- 右侧热销榜：数字/底纹烘焙在 backgrnd，服务端榜单道具图标+名称+价格。
		// 2026-12-04 按原生 CCSWnd_Best::Draw@0x4bbc6b：每行画 icon + GetItemName + 价格(带NX字样)。 ----
		{
			const auto& catalog = UIStateCashShop::cashshop_commodities;
			const auto& best = UIStateCashShop::cash_best_sellers;
			for (uint8_t i = 0; i < BEST_ROWS; i++)
			{
				const int16_t row_y = static_cast<int16_t>(BEST_ITEM_Y0 + BEST_ITEM_DY * i);
				if (best_icons[i].is_valid())
					draw_icon_in_slot(best_icons[i],
						position + Point<int16_t>(BEST_ITEM_X, row_y), BEST_ITEM_SLOT);
				// 回查 commodity 取 name/price（与 refresh_best_icons 同源）。
				if (i >= best.size()) continue;
				for (const CashCommodity& c : catalog)
				{
					if (c.sn != best[i]) continue;
					const int16_t name_y = static_cast<int16_t>(row_y + 36);
					const int16_t price_y = static_cast<int16_t>(row_y + 53);
					Text name_text(Text::Font::A11B, Text::Alignment::LEFT, Color::Name::BLACK,
					              c.name.empty() ? ItemData::get(c.itemid).get_name() : c.name, 84);
					name_text.draw(position + Point<int16_t>(WND_BEST_X + 8,
						name_text.y_for_ink_top(static_cast<int16_t>(name_y)))); // 2026-12-04 墨迹对齐 // 2026-12-04 原生nLeft=8
					std::string price_str = std::to_string(c.price);
					string_format::split_number(price_str);
					// 2026-12-04：WZ价格带深蓝RGB(17,0,85)，黑字对比度34不可见→SILVER(204,204,204)。
					// 2026-12-04：后缀走locale(cashshop.currency=点券/NX)，不再写死NX。
					Text price_text(Text::Font::A11B, Text::Alignment::LEFT, Color::Name::SILVER,
					                price_str + " " + Locale::text("cashshop.currency"), 84);
					price_text.draw(position + Point<int16_t>(WND_BEST_X + 8,
						price_text.y_for_ink_top(static_cast<int16_t>(price_y))));
					break;
				}
			}
		}

		// ---- 左侧「已购道具」2x6 格（2026-11-18 补齐）：数据取自服务端权威
		// cash_inventory（0x4B/0x57/0x89），格子是 backgrnd 烘焙的白槽。 ----
		{
			const auto& inv = UIStateCashShop::cash_inventory;
			// 2026-12-04：已购区滚动，用purch_visible_inv_index统一可见项序号（跳空+偏移）。
			const int16_t perpage = static_cast<int16_t>(PURCH_ROWS * PURCH_COLS);
			for (uint8_t slot = 0; slot < perpage; ++slot)
			{
				const int16_t idx = purch_visible_inv_index(static_cast<size_t>(purch_offset) + slot);
				if (idx < 0) break;
				const CashInvEntry& e = inv[static_cast<size_t>(idx)];
				const int16_t px = static_cast<int16_t>(PURCH_X0 + (slot % PURCH_COLS) * PURCH_DX);
				const int16_t py = static_cast<int16_t>(PURCH_Y0 + (slot / PURCH_COLS) * PURCH_DY);
				draw_icon_in_slot(ItemData::get(e.itemid).get_icon(false),
					position + Point<int16_t>(px, py), 31);
				const ItemData& locker_idata = ItemData::get(e.itemid);
				if (locker_idata && locker_idata.is_cashitem())
					draw_cash_badge(Point<int16_t>(px, py), 31); // 2026-12-05 现金角标
			}
		}

		// ---- 左侧「背包」4x3 格 + 类型切换页签（2026-11-18 补齐）：
		// 背包当前装的是 cash_inventory 的余项（与已购同源于服务端权威数据），
		// 类型 tab 用 IMG 实测存在的 Base/Tab2/Enable|Disable/0..4。 ----
		{
			// 2026-11-30 对齐 083：5 个背包类型 tab 横排在背包格上方（原竖排 x=176 错误）。
			// 2026-12-03 真机修复：WZ Enable(27x16有背景框)/Disable(26x14无框)两帧尺寸样式不一致，
			// 旧写法选中用Enable未选中用Disable→"部分有背景、位置参差"。统一取Enable组保证5个都有背景框，
			// 选中态另叠18%白底高亮（不换帧，避免尺寸跳变）。
			// 2026-12-03 对齐原生 CCtrlTab::Draw@0x4dd903 换帧机制：选中 Enable(有框)、
			// 未选中 Disable(无框)，不再叠18%白（真机色差不可见）。两帧尺寸27×16/26×14不同，
			// 按 BAG_TAB_DX 居中落位避免跳动。
			for (size_t t = 0; t < 5; t++)
			{
				// 2026-12-04 先画厚背板（选中粉/未选灰），再叠 Tab2 文字标签。
				const Texture& plate = (backpack_tab == t) ? bag_tab_plate_selected[t] : bag_tab_plate_idle[t];
				const int16_t plate_x = static_cast<int16_t>(BAG_TAB_X + BAG_TAB_DX * t
					+ (BAG_TAB_PLATE_W - plate.width()) / 2);
				if (plate.is_valid())
					plate.draw(position + Point<int16_t>(plate_x, BAG_TAB_PLATE_Y0));
				const Sprite& tab = (backpack_tab == t) ? bag_tab_enable[t] : bag_tab_disable[t];
				if (tab.width() <= 0) continue;
				const int16_t tx = static_cast<int16_t>(BAG_TAB_X + BAG_TAB_DX * t
					+ (BAG_TAB_W - tab.width()) / 2);
				tab.draw(position + Point<int16_t>(tx, BAG_TAB_Y0), inter);
			}
			// 2026-11-30：删除旧黄字标签叠加——扩栏五钮本就是 CSInventory/BtEx* +号贴图
			// （构造期 :209-220 已建 MapleButton），再叠文字会变成"文字按钮"，与原生的
			// 纯 +号贴图按钮不符。MapleButton 由 UIElement::draw_buttons 统一绘制。
			// 2026-12-04 按原生 CCSWnd_Inventory::Draw：背包格取角色真实 Inventory，
			// 不是 cash_inventory 后12项（那是"已购未取"，常空→背包无图标）。
			{
				static const InventoryType::Id TAB2TYPE[5] = {
					InventoryType::Id::EQUIP, InventoryType::Id::USE, InventoryType::Id::SETUP,
					InventoryType::Id::ETC, InventoryType::Id::CASH };
				const Inventory& pinv = Stage::get().get_player().get_inventory();
				const auto type = TAB2TYPE[backpack_tab < 5 ? backpack_tab : 0];
				const int16_t slotmax = pinv.get_slotmax(type);
				uint8_t shown = 0;
				for (int16_t slot = 1 + backpack_scroll_row * 4; slot <= slotmax && shown < BACKPACK_ROWS * BACKPACK_COLS; ++slot)
				{
					const int32_t itemid = pinv.get_item_id(type, slot);
					if (itemid <= 0) continue;
					const int16_t px = static_cast<int16_t>(BACKPACK_X0 + (shown % BACKPACK_COLS) * 35);
					const int16_t py = static_cast<int16_t>(BACKPACK_Y0 + (shown / BACKPACK_COLS) * 35);
					draw_icon_in_slot(ItemData::get(itemid).get_icon(false),
						position + Point<int16_t>(px, py), 31);
					// 2026-12-04 原生Draw@0x4b1be7：非cash道具叠45%深灰罩（图标照常画不隐藏）。
					const ItemData& bag_idata = ItemData::get(itemid);
					if (bag_idata && !bag_idata.is_cashitem())
						ColorBox(31, 31, Color::Name::BLACK, 0.45f).draw(position + Point<int16_t>(px, py));
					else if (bag_idata && bag_idata.is_cashitem())
						draw_cash_badge(Point<int16_t>(px, py), 31); // 2026-12-05 现金角标
					++shown;
				}
			}
		}

		// A2 帮助覆盖层：BtHelp 切换原生 ShortcutHelp 说明图，居中于 800×600 画布。
		if (show_help_sheet && shortcut_help_sheet.width() > 0)
			shortcut_help_sheet.draw(position + Point<int16_t>(
				static_cast<int16_t>(400 - shortcut_help_sheet.width() / 2),
				static_cast<int16_t>(300 - shortcut_help_sheet.height() / 2)), inter);

		// 2026-12-03：扩栏五钮显式贴图（真机 buttons map 未渲染），按可用性选帧/置灰。
		for (uint8_t i = 0; i < 5; ++i)
		{
			const bool ok = ext_available(i);
			const Texture& tex = ok ? ext_slot_icons[i] : ext_slot_disabled[i];
			if (tex.is_valid())
				tex.draw(DrawArgument(position + Point<int16_t>(
					EXT_BTN_X, static_cast<int16_t>(EXT_BTN_Y0 + EXT_BTN_DY * i))));
		}

		// 2026-12-04 购物车列表浮层：顶层BtCart钮toggle显示。
		if (cart_panel_open)
		{
			auto& cart = UIStateCashShop::local_cart_sns;
			std::string list = Locale::text("cashshop.cart_title") + "\n";
			for (size_t i = 0; i < cart.size(); ++i)
			{
				for (const auto& c : UIStateCashShop::cashshop_commodities)
					if (c.sn == cart[i]) { list += std::to_string(i + 1) + ". " + (c.name.empty() ? std::to_string(c.itemid) : c.name); break; }
				list += "\n";
			}
			list += Locale::text("cashshop.cart_checkout_hint");
			cart_notice.change_text(list);
			cart_notice.draw(position + Point<int16_t>(WND_LIST_X, WND_LIST_Y + 20));
		}

		// 2026-12-04 背包滑动条（true=visible，按slotmax动态范围）。
		{
			const Inventory& pinv_s = Stage::get().get_player().get_inventory();
			// 2026-12-06: rowmax按当前backpack_tab类型算(与取格子同源),消除切tab错位。
			static const InventoryType::Id CS_TAB2TYPE[5] = {
				InventoryType::Id::EQUIP, InventoryType::Id::USE, InventoryType::Id::SETUP,
				InventoryType::Id::ETC, InventoryType::Id::CASH };
			const int16_t sm = pinv_s.get_slotmax(CS_TAB2TYPE[backpack_tab < 5 ? backpack_tab : 0]);
			const int16_t rowmax = static_cast<int16_t>(std::max<int32_t>(0, (sm - 10) / 4));
			backpack_rowmax = rowmax; // 2026-12-06 P0 同步上界给回调
			backpack_scroll_row = std::clamp<int16_t>(backpack_scroll_row, 0, rowmax);
			backpack_slider.setrows(backpack_scroll_row, 1, static_cast<int16_t>(rowmax + 1));
			if (rowmax > 0) backpack_slider.draw(position);
		}
		// 2026-12-05 已购区滑动块：总行数=ceil(可见项/6)，可见2行。
		{
			const int16_t total = purch_visible_count();
			// 2026-12-06: rowmax与change_purch_page的maxoff同源(maxoff/6+2)，避免差1错位。
			const int16_t maxoff = static_cast<int16_t>(std::max<int32_t>(0, total - PURCH_ROWS * PURCH_COLS) / PURCH_COLS * PURCH_COLS);
			purch_slider.setrows(static_cast<int16_t>(purch_offset / PURCH_COLS), 2,
				static_cast<int16_t>(maxoff / PURCH_COLS + 2));
			if (maxoff > 0) purch_slider.draw(position);
		}
		UIElement::draw_buttons(inter);
	}

	void UICashShop::update()
	{
		UIElement::update();
		// 2026-12-03：预览发言输入框绝对bounds同步 + 气泡计时
		preview_chat_field.update(position + Point<int16_t>(WND_CHAR_X + 50, WND_CHAR_Y + 214), Point<int16_t>(182, 15));
		preview_balloon.update();
		sync_page_chrome();

		mvp_gauge.update(mvp_exp);
		apply_preview_controls();
		avatar_look.set_expression(Expression::Id::DEFAULT);
		avatar_look.update(Constants::TIMESTEP);

		// A4 推进 CSEffect 角标动画帧（new/sale/hot/... 各带 delay）。
		for (uint8_t k = 0; k < 6; k++)
			effect_labels[k].update();

		if (preview_effect_item_id > 0)
			preview_effect.update(Constants::TIMESTEP);
		if (preview_pet.get_itemid() > 0)
		{
			if (preview_actor.is_climbing())
				preview_pet.set_stance(PetLook::HANG);
			else if (preview_pet.get_stance() == PetLook::HANG)
				preview_pet.set_stance(PetLook::STAND);
			preview_pet.update(preview_physics, preview_actor.get_position());
		}
	}

	Button::State UICashShop::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
		case Buttons::BtPreview1:
		case Buttons::BtPreview2:
		case Buttons::BtPreview3:
			buttons[preview_index]->set_state(Button::State::NORMAL);

			preview_index = buttonid;
			return Button::State::PRESSED;
		case Buttons::BtExit:
		{
			uint16_t width = Setting<Width>::get().load();
			uint16_t height = Setting<Height>::get().load();

			Constants::Constants::get().set_viewwidth(width);
			Constants::Constants::get().set_viewheight(height);

			// 与 SetField/CashShopHandlers 同批提速：0.025→0.04（200ms/侧）。
			float fadestep = 0.04f;

			Window::get().fadeout(
				fadestep,
				[]()
				{
					GraphicsGL::get().clear();
					ChangeMapPacket().dispatch();

					// [商城黑屏根治] 旧实现只切 GAME state + unlock，画面恢复全押在
					// 服务端 SET_FIELD 回包上：回包迟到/丢失时 Stage 仍是商城预览
					// (Stage::clear 后 INACTIVE)，draw 全跳过 => 永久黑屏但进程还活着。
					// 对齐 ESC 路径 exit_cashshop()：本地即时 load 真实地图 + transfer，
					// 服务端回包随后权威刷新一次（同 mapid 幂等），两路状态一致。
					// load 抛错也被捕获，不阻断后面的 enable/unlock（见下）。
					UI::get().change_state(UI::State::GAME);

					try
					{
						Stage& stage = Stage::get();
						Player& player = stage.get_player();
						int32_t mapid = player.get_stats().get_mapid();
						uint8_t portalid = player.get_stats().get_portal();
						stage.load(mapid, portalid);
						stage.transfer_player();
					}
					catch (const std::exception& ex)
					{
						LOG(LOG_ERROR, "UICashShop BtExit local restore failed: " << ex.what());
					}
					catch (...)
					{
						LOG(LOG_ERROR, "UICashShop BtExit local restore failed: unknown");
					}

					UI::get().enable();
					Timer::get().start();
					GraphicsGL::get().unlock();
				}
			);

			GraphicsGL::get().lock();
			// 退出商城回游戏：保留天气，避免闪白天/路灯重暖（服务端会补 0x373D）。
			Stage::get().clear(true);
			Timer::get().start();

			return Button::State::NORMAL;
		}
		case Buttons::BtPagePrev:
			change_list_page(-1);
			return Button::State::NORMAL;
		case Buttons::BtPageNext:
			change_list_page(1);
			return Button::State::NORMAL;
		case Buttons::BtNext:
		{
			if (!has_promotion || promotion_sprites.empty())
				return Button::State::NORMAL;

			size_t size = promotion_sprites.size() - 1;

			promotion_index++;

			if (promotion_index > size)
				promotion_index = 0;

			return Button::State::NORMAL;
		}
		case Buttons::BtPrev:
		{
			if (!has_promotion || promotion_sprites.empty())
				return Button::State::NORMAL;

			size_t size = promotion_sprites.size() - 1;

			promotion_index--;

			if (promotion_index < 0)
				promotion_index = size;

			return Button::State::NORMAL;
		}
		case Buttons::BtChargeNX:
		{
			std::string url = Configuration::get().get_chargenx();

			SDL_OpenURL(url.c_str());

			return Button::State::NORMAL;
		}
		case Buttons::BtCoupon:
		{
			// 2026-11-23 全量补齐：空 → UICoupon；bday,sn[,msg] 或 bday,sn,name,msg → GiftPacket(0x04)。
			// 包体 CashShopPackets.h 现成、服务端 CashOperationHandler.java:195 已支持，无新 opcode。
			std::string pre;
			if (auto ci = UI::get().get_element<UICharInfo>())
				pre = ci->get_target_name();
			UI::get().emplace<UISoftKey>([pre](const std::string& tip) {
				if (tip.empty()) {
					auto coupon = UI::get().get_element<UICoupon>();
					if (!coupon) coupon = UI::get().emplace<UICoupon>();
					else if (!coupon->is_active()) coupon->makeactive();
					return;
				}
				size_t c1 = tip.find(',');
				if (c1 == std::string::npos) return;
				size_t c2 = tip.find(',', c1 + 1);
				size_t c3 = (c2 == std::string::npos) ? std::string::npos : tip.find(',', c2 + 1);
				try {
					int32_t birthday = std::stoi(tip.substr(0, c1));
					int32_t sn = 0; std::string name = pre, msg;
					if (c2 == std::string::npos) {
						sn = std::stoi(tip.substr(c1 + 1));
					} else if (c3 == std::string::npos) {
						sn = std::stoi(tip.substr(c1 + 1, c2 - c1 - 1));
						msg = tip.substr(c2 + 1);
					} else {
						sn = std::stoi(tip.substr(c1 + 1, c2 - c1 - 1));
						name = tip.substr(c2 + 1, c3 - c2 - 1);
						msg = tip.substr(c3 + 1);
					}
					if (sn > 0 && !name.empty())
						CashShopGiftPacket::gift_for_sn(birthday, sn, name, msg).dispatch(); // 2026-12-04 三档
				} catch (...) {}
			}, []() {}, pre.empty() ? "bday,sn,name,msg|empty=Coupon" : "bday,sn[,msg]");
			return Button::State::NORMAL;
		}
		case Buttons::BtHelp:
		{
			// A2 083 原生帮助：画 PicturePlate/ShortcutHelp（322×359 快捷键说明图），
			// 再点 BtHelp 或按 ESC 关闭。此前误接 ENTER_MTS（跳拍卖）/本地文字提示，
			// 与 Angel CCSWnd_List 的 ShortcutHelp 语义不符。
			if (shortcut_help_sheet.width() > 0)
			{
				show_help_sheet = !show_help_sheet;
				LOG(LOG_INFO, "UICashShop: BtHelp -> ShortcutHelp sheet " << show_help_sheet);
			}
			else
			{
				cs_meta_label.change_text(Locale::text("cashshop.help_hint"));
			}
			return Button::State::NORMAL;
		}
		case Buttons::BtInventory:
		{
			// 2026-11-23 全量补齐：空 → 背包；t,cashId → Take(0x0D)；p,cashId[,inv] → Put(0x0E)。
			UI::get().emplace<UISoftKey>([](const std::string& tip) {
				if (tip.empty()) {
					auto inv = UI::get().get_element<UIItemInventory>();
					if (!inv)
						inv = UI::get().emplace<UIItemInventory>(Stage::get().get_player().get_inventory());
					else if (!inv->is_active()) inv->makeactive();
					return;
				}
				std::string t = tip;
				for (auto& ch : t) if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
				try {
					if (t.size() >= 2 && t[0] == 't' && (t[1] == ',' || t[1] == ':')) {
						int32_t cashId = std::stoi(tip.substr(2));
						if (cashId > 0) CashShopTakePacket(cashId).dispatch();
						return;
					}
					if (t.size() >= 2 && t[0] == 'p' && (t[1] == ',' || t[1] == ':')) {
						std::string rest = tip.substr(2);
						size_t c = rest.find(',');
						int32_t cashId = 0; int8_t invt = 1;
						if (c == std::string::npos) cashId = std::stoi(rest);
						else { cashId = std::stoi(rest.substr(0, c)); invt = static_cast<int8_t>(std::stoi(rest.substr(c + 1))); }
						if (cashId > 0) CashShopPutPacket(cashId, invt).dispatch();
					}
				} catch (...) {}
			}, []() {}, "t,cashId|p,cashId[,inv]");
			return Button::State::NORMAL;
		}
		case Buttons::BtChargeRefresh:
		{
			list_offset = 0;
			update_items();
			// s9 TouchingCashShopHandler：CHECK_CASH → showCash(QUERY_CASH_RESULT)
			CheckCashPacket().dispatch();
			LOG(LOG_DEBUG, "UICashShop: BtChargeRefresh CHECK_CASH items=" << items.size());
			return Button::State::NORMAL;
		}
		case Buttons::BtSearch:
		{
			// 2026-11-23 全量补齐：弹 UISoftKey 输入 → 本地商品名子串过滤（不发明服务端搜索包）。
			// 输入为空清过滤；提交后 rebuild_items 用 search_query 过滤并回列表第一页。
			UI::get().emplace<UISoftKey>(
				[this](const std::string& entered) {
					search_query = entered;
					list_offset = 0;
					rebuild_items();
					LOG(LOG_INFO, "UICashShop: local search filter len=" << entered.size());
				},
				[]() {},
				Locale::text("cashshop.search_hint"),
				UISoftKey::Mode::TextNoPanel);
			return Button::State::NORMAL;
		}
		case Buttons::BtWish:
		{
			// 2026-11-23 全量补齐：逗号分隔 SN（最多10个）→ WishPacket(0x05)。
			UI::get().emplace<UISoftKey>([](const std::string& tip) {
				std::array<int32_t, 10> sns{}; size_t n = 0; size_t start = 0;
				while (n < sns.size()) {
					size_t c = tip.find(',', start);
					std::string part = (c == std::string::npos) ? tip.substr(start) : tip.substr(start, c - start);
					try { int32_t sn = std::stoi(part); if (sn > 0) sns[n++] = sn; } catch (...) {}
					if (c == std::string::npos) break;
					start = c + 1;
				}
				if (n) CashShopWishPacket(sns).dispatch();
			}, []() {}, "SN[,SN...] (max 10)");
			return Button::State::NORMAL;
		}
		case Buttons::BtMileage:
		{
			// 2026-11-23 全量补齐：Mileage = useNX=2（MAPLE_POINT）买 SN。
			UI::get().emplace<UISoftKey>([](const std::string& tip) {
				try { int32_t sn = std::stoi(tip); if (sn > 0) CashShopBuyPacket(2, sn).dispatch(); } catch (...) {}
			}, []() {}, "Mileage SN");
			return Button::State::NORMAL;
		}
		case Buttons::BtDetailPackage:
		{
			// 2026-11-23 全量补齐：礼包购买 PackagePacket(0x1E)，输入 useNX,sn 或 sn。
			UI::get().emplace<UISoftKey>([](const std::string& s) {
				try {
					size_t comma = s.find(','); int32_t useNX = 1, sn = 0;
					if (comma == std::string::npos) sn = std::stoi(s);
					else { useNX = std::stoi(s.substr(0, comma)); sn = std::stoi(s.substr(comma + 1)); }
					if (sn > 0) CashShopPackagePacket(useNX, sn).dispatch();
				} catch (...) {}
			}, []() {}, "useNX,sn");
			return Button::State::NORMAL;
		}
		case Buttons::BtNonGrade:
		{
			mvp_grade = !mvp_grade;
			if (auto it = buttons.find(Buttons::BtDetailPackage); it != buttons.end() && it->second)
				it->second->set_active(mvp_grade);
			if (auto it = buttons.find(Buttons::BtNonGrade); it != buttons.end() && it->second)
				it->second->set_active(!mvp_grade);
			return Button::State::NORMAL;
		}
		case Buttons::BtBuyAvatar:
		{
			// 2026-12-04 购买试穿（原生 OnBuyAvatar@0x4696b1）：把当前试穿项整套购买。
			// s9 无整套case，靠逐件 E5/0x03（CashShopBuyPacket）+showCash回包驱动。
			if (preview_try_on_items.empty())
			{
				// 2026-12-04：文案区分"未试穿"（双击商品卡试穿后再购买）。
				UI::get().emplace<UIOk>(Locale::text("cashshop.buy_avatar_no_tryon"), [](bool) {});
				return Button::State::NORMAL;
			}
			std::vector<int32_t> sns;
			int32_t total = 0;
			for (int32_t iid : preview_try_on_items)
			{
				auto it = preview_try_on_sns.find(iid);
				if (it == preview_try_on_sns.end() || it->second <= 0) continue;
				sns.push_back(it->second);
				const ItemData& d = ItemData::get(iid);
				(void)d;
				for (const auto& c : UIStateCashShop::cashshop_commodities)
					if (c.sn == it->second) { total += c.price; break; }
			}
			if (sns.empty())
			{
				UI::get().emplace<UIOk>(Locale::text("cashshop.buy_avatar_no_sn"), [](bool) {});
				return Button::State::NORMAL;
			}
			const int32_t nx = UIStateCashShop::cash_balances_ready ? UIStateCashShop::cash_nx_credit : 0;
			const int32_t maple = UIStateCashShop::cash_balances_ready ? UIStateCashShop::cash_maple_point : 0;
			const int32_t prepaid = UIStateCashShop::cash_balances_ready ? UIStateCashShop::cash_nx_prepaid : 0;
			// 复用原生确认框（YesNo支付掩码→本端单选useNX），确认后逐件发购买包。
			std::vector<int32_t> buy_sns = sns;
			UI::get().emplace<UICashBuyConfirm>(0, total, sns[0], nx, maple, prepaid,
				[buy_sns](int32_t useNX) {
					for (int32_t sn : buy_sns)
						CashShopBuyPacket(useNX, sn).dispatch();
				});
			LOG(LOG_INFO, "UICashShop: BuyAvatar total=" << total << " items=" << sns.size());
			return Button::State::NORMAL;
		}
		case Buttons::BtDefaultAvatar:
		{
			// 「我的现状」：还原进店快照（MinMS reset_preview_to_baseline）。
			if (auto it = buttons.find(preview_index); it != buttons.end() && it->second)
				it->second->set_state(Button::State::NORMAL);
			preview_index = Buttons::BtPreview1;
			if (auto it = buttons.find(Buttons::BtPreview1); it != buttons.end() && it->second)
				it->second->set_state(Button::State::PRESSED);
			reset_preview_to_baseline();
			LOG(LOG_DEBUG, "UICashShop: DefaultAvatar reset try-on");
			return Button::State::NORMAL;
		}
		case Buttons::BtTakeoffAvatar:
		{
			// 2026-12-04「原型」：还原角色初始裸装（不是进店baseline）。
			reset_preview_to_prototype();
			LOG(LOG_DEBUG, "UICashShop: TakeoffAvatar -> prototype");
			return Button::State::NORMAL;
		}
		case Buttons::BtSaveAvatar:
		{
			// Save 无 s9 CashOperation：切本地预览背景页 0..2（保留既有降级语义，给可见反馈）。
			preview_background = (preview_background + 1) % 3;
			LOG(LOG_INFO, "UICashShop: SaveAvatar local preview bg=" << preview_background);
			UI::get().emplace<UIOk>(Locale::text("cashshop.save_preview_hint"), [](bool) {});
			return Button::State::NORMAL;
		}
		default:
			break;
		}

		// 2026-12-03 按原生 CCSWnd_Inventory::OnChildNotify@0x4b1173：点扩栏钮弹确认框，
		// 确认后固定扣抵用券(cash=4=NX_PREPAID,服务端 CashOperationHandler:196/261 判>=4000)
		// 加4格。原生文案 SP_578/579: "Add 4 slots / 当前N/最大48"。不再让用户手输 cash。
		// 2026-12-04 顶层购物车钮：打开/关闭购物车列表（商品由第3钮加入）；列表开着时点=结算。
		if (buttonid == Buttons::BtCartPanel)
		{
			auto& cart = UIStateCashShop::local_cart_sns;
			if (!cart_panel_open)
			{
				cart_panel_open = true; // 打开列表
				if (cart.empty())
					UI::get().emplace<UIOk>(Locale::text("cashshop.cart_empty"), [](bool) {});
			}
			else
			{
				cart_panel_open = false;
				if (cart.empty()) return Button::State::NORMAL;
				const int32_t nx = UIStateCashShop::cash_balances_ready ? UIStateCashShop::cash_nx_credit : 0;
				const int32_t maple = UIStateCashShop::cash_balances_ready ? UIStateCashShop::cash_maple_point : 0;
				const int32_t prepaid = UIStateCashShop::cash_balances_ready ? UIStateCashShop::cash_nx_prepaid : 0;
				std::vector<int32_t> buy_sns = cart;
				UI::get().emplace<UICashBuyConfirm>(0, 0, cart[0], nx, maple, prepaid,
					[buy_sns](int32_t useNX) {
						for (int32_t sn : buy_sns) CashShopBuyPacket(useNX, sn).dispatch();
						UIStateCashShop::local_cart_sns.clear();
					});
			}
			return Button::State::NORMAL;
		}

		if (buttonid >= Buttons::BtExtEquip && buttonid < Buttons::BtExtEquip + 5)
		{
			const uint16_t ext_idx = static_cast<uint16_t>(buttonid - Buttons::BtExtEquip);
			// 2026-12-04：不再用 ext_available 前置 return 拦截——服务端才是容量/余额权威
			// （CashOperationHandler 0x06/0x07 有 canGainSlots/checkBirthday，失败回0xC4等）。
			// 前几轮就是这道守卫让扩容包永远发不出去=真机"点了没反应"。改为直接弹确认→发包，
			// 服务端拒绝自然给反馈；视觉置灰仍由 ext_available 在 draw 里控制。
			const std::string confirm = Locale::format_all("cashshop.ext_confirm", {
				ext_idx < 4 ? std::to_string(static_cast<int>(ext_idx + 1)) : std::string("Trunk") });
			UI::get().emplace<UIYesNo>(confirm, [ext_idx](bool yes) {
				if (!yes) return;
				if (ext_idx < 4)
					CashShopInvSlotPacket(4, static_cast<int8_t>(ext_idx)).dispatch();
				else
					CashShopStorageSlotPacket(4).dispatch();
			});
			return Button::State::NORMAL;
		}

		// 2026-11-23 全量补齐：购物车钮改为 toggle（再加=移除），给可见计数反馈。
		// 2026-12-03 按原生还原：商品格第3钮=加入/移除心愿（CCSWnd_List OnSetWish/OnRemoveWish
		// @0x470d7d，发0x05+10×SN）。购物车保留在顶部"购物车"tab(menu_index=8)，不再占此钮。
		if (buttonid >= Buttons::BtCart && buttonid < Buttons::BtCart + MAX_ITEMS)
		{
			const int16_t index = static_cast<int16_t>(buttonid - Buttons::BtCart) + list_offset;
			if (index < 0 || index >= static_cast<int16_t>(items.size()))
				return Button::State::NORMAL;
			const int32_t sn = items[static_cast<size_t>(index)].get_sn();
			if (sn <= 0)
				return Button::State::NORMAL;
			// 2026-12-04 第3钮=BtReserve，WZ贴图实证是【购物车图标】——
			// 前一版照IDA函数名OnSetWish改成心愿是错的（望文生义）。改回本地购物车。
			// 心愿由顶部BtWish钮承担（:997）。MinMS request_cart 同构：纯本地容器、不发包。
			auto& cart = UIStateCashShop::local_cart_sns;
			auto it = std::find(cart.begin(), cart.end(), sn);
			const bool added = (it == cart.end());
			if (added) cart.push_back(sn); else cart.erase(it);
			LOG(LOG_INFO, "UICashShop: cart toggle sn=" << sn << (added ? " add" : " remove"));
			UI::get().emplace<UIOk>(Locale::format(added ? "cashshop.cart_item_added" : "cashshop.cart_item_removed",
			                                       std::to_string(cart.size())), [](bool) {});
			return Button::State::NORMAL;
		}

		if (buttonid >= Buttons::BtGift && buttonid < Buttons::BtGift + MAX_ITEMS)
		{
			int16_t index = static_cast<int16_t>(buttonid - Buttons::BtGift) + list_offset;
			if (index < 0 || index >= static_cast<int16_t>(items.size()))
				return Button::State::NORMAL;
			const Item& gift_it = items[index];
			int32_t sn = gift_it.get_sn();
			int32_t price = gift_it.get_price();
			std::string iname = gift_it.get_name();
			// MinMS purchase_blocked：无效 SN/价目禁止礼物。
			if (sn <= 0 || price <= 0)
			{
				LOG(LOG_DEBUG, "UICashShop: BtGift blocked sn=" << sn << " price=" << price);
				return Button::State::NORMAL;
			}
			std::string pre;
			if (auto ci = UI::get().get_element<UICharInfo>())
				pre = ci->get_target_name();
			std::string confirm = Locale::format_all("cashshop.gift_confirm", {
				iname, std::to_string(price), std::to_string(sn) });
			UI::get().emplace<UIYesNo>(confirm, [sn, pre, iname](bool yes) {
				if (!yes) return;
				// s9 CashOperationHandler action 0x04：gift(birthday, sn, name, msg)。
				// 2026-12-03 P0修复：服务端 message.isEmpty()→静默丢弃(:201)，旧写死 msg="" 使
				// 所有礼物被拒。改为输入收件人后再输入留言(msg非空<=73字)，birthday保持0。
				// 2026-12-04：修复"只有一个提示、送不出去"——
				// ① 总是弹收件人输入（去掉 pre 静默跳过分支），pre 仅作提示文案；
				// ② 空名字/空留言给 UIOk 反馈，不再静默 return。
				auto dispatch_gift = [sn](const std::string& name, const std::string& msg) {
					if (name.empty() || msg.empty())
					{
						UI::get().emplace<UIOk>(Locale::text("cashshop.gift_input_empty"), [](bool) {});
						return;
					}
					CashShopGiftPacket::gift_for_sn(0, sn, name, msg).dispatch();
					UI::get().emplace<UIOk>(Locale::format("cashshop.gift_sent", name), [](bool) {});
					LOG(LOG_INFO, "UICashShop: gift sn=" << sn << " name=" << name);
				};
				auto ask_msg = [sn, dispatch_gift](const std::string& name) {
					UI::get().emplace<UISoftKey>([name, dispatch_gift](const std::string& msg) {
						dispatch_gift(name, msg);
					}, []() {}, Locale::text("cashshop.gift_msg_hint"));
				};
				std::string name_hint = pre.empty()
					? Locale::text("cashshop.gift_name_hint")
					: Locale::format("cashshop.gift_name_prefill", pre);
				UI::get().emplace<UISoftKey>([ask_msg](const std::string& name) {
					ask_msg(name);
				}, []() {}, name_hint);
			});
			return Button::State::NORMAL;
		}

		if (buttonid >= Buttons::BtBuy && buttonid < Buttons::BtBuy + MAX_ITEMS)
		{
			int16_t index = static_cast<int16_t>(buttonid - Buttons::BtBuy) + list_offset;

			if (index < 0 || index >= static_cast<int16_t>(items.size()))
				return Button::State::NORMAL;

			const Item& it = items[index];
			int32_t sn = it.get_sn();
			int32_t price = it.get_price();
			int32_t item_id = it.get_item_id();
			if (sn <= 0 || price <= 0)
			{
				LOG(LOG_DEBUG, "UICashShop: BtBuy blocked sn=" << sn << " price=" << price);
				return Button::State::NORMAL;
			}

			// CashShop.img/CSNotice/4（MinMS UICashBuyConfirm）：支付勾选 + OK/Cancel。
			const int32_t nx = UIStateCashShop::cash_balances_ready
				? UIStateCashShop::cash_nx_credit : 0;
			const int32_t maple = UIStateCashShop::cash_balances_ready
				? UIStateCashShop::cash_maple_point : 0;
			const int32_t prepaid = UIStateCashShop::cash_balances_ready
				? UIStateCashShop::cash_nx_prepaid : 0;
			UI::get().emplace<UICashBuyConfirm>(
				item_id, price, sn, nx, maple, prepaid,
				[sn](int32_t useNX) {
					UICashShop::set_pending_buy(sn);
					CashShopBuyPacket(useNX, sn).dispatch();
					LOG(LOG_DEBUG, "UICashShop: BtBuy CSNotice useNX=" << useNX << " sn=" << sn);
				});

			return Button::State::NORMAL;
		}

		return Button::State::DISABLED;
	}

	Cursor::State UICashShop::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 2026-12-03：点击沿检测（clicked 在 CLICKING 期间逐帧为 true，须取按下沿才算一次点击）。
		const bool click_edge = clicked && !dbl_prev_clicked;
		dbl_prev_clicked = clicked;
		// 2026-12-03 PreviewOnOff：原生 RECT[95,5,125,30]（背景Tab左边的小区域）切换开关，
		// 而非整个预览井——避免与 mode==1 默认试穿点击(点井换装)冲突。
		// 真机纠偏：mode_tab 默认=1，旧"点井+mode!=1守卫"使默认场景永不切换。
		if (click_edge)
		{
			const Point<int16_t> sw_lt(position.x() + WND_CHAR_X + 95, position.y() + WND_CHAR_Y + 5);
			const Point<int16_t> sw_rb(position.x() + WND_CHAR_X + 125, position.y() + WND_CHAR_Y + 30);
			if (Rectangle<int16_t>(sw_lt, sw_rb).contains(cursorpos))
				preview_control_enabled = !preview_control_enabled;
		}
		// 2026-12-04 背包滑动条命中优先。
		if (Point<int16_t> rel = cursorpos - position; backpack_slider.isenabled() && backpack_rowmax > 0)
		{
			Cursor::State ss = backpack_slider.send_cursor(rel, clicked);
			if (ss != Cursor::State::IDLE) return ss;
		}
		// 2026-12-05 已购区滑动块命中优先。
		if (Point<int16_t> rel = cursorpos - position; purch_slider.isenabled())
		{
			Cursor::State ss = purch_slider.send_cursor(rel, clicked);
			if (ss != Cursor::State::IDLE) return ss;
		}
		// 2026-12-03：预览发言输入框优先命中（Textfield 用绝对bounds自命中）。
		if (Cursor::State fs = preview_chat_field.send_cursor(cursorpos, clicked))
			return fs;
		Point<int16_t> cursor_relative = cursorpos - position;

		// 页签条命中：CSTab @ (272,17)，贴图 508×78，亮块边界实测见 TAB_HIT_X。
		const int16_t tab_x = cursor_relative.x() - WND_TAB_X;
		const int16_t tab_y = cursor_relative.y() - WND_TAB_Y;
		if (tab_x >= 1 && tab_x < 503 && tab_y >= 0 && tab_y < 40)
		{
			static const int16_t TAB_HIT_X[10] = { 1, 51, 104, 157, 210, 264, 315, 366, 432, 503 };
			for (int8_t i = 0; i < 9; i++)
			{
				if (tab_x >= TAB_HIT_X[i] && tab_x < TAB_HIT_X[i + 1])
				{
					// 2026-12-03 对齐原生 CCSWnd_Tab::OnMouseButton@0x4b65aa(仅 WM_LBUTTONDOWN=513)：
					// 一级分类点击切换，非 hover 滑入。
					if (!clicked) return Cursor::State::IDLE;
					if (menu_index != i)
					{
						menu_index = i;
						category_sub = 0;
						list_offset = 0;
						rebuild_items();
						update_items();
					}
					return Cursor::State::IDLE;
				}
			}
		}

		// 二级分类栏命中（与主页签区不重叠）
		{
			const int8_t sub = hit_category_sub_tab(cursor_relative);
			if (sub >= 0)
			{
				// 2026-12-03：二级分类同样点击切换（原生走子控件通知，非 hover）。
				if (!clicked) return Cursor::State::IDLE;
				if (category_sub != sub)
				{
					category_sub = static_cast<uint8_t>(sub);
					list_offset = 0;
					rebuild_items();
					update_items();
				}
				return Cursor::State::IDLE;
			}
		}

		// 背包类型切换页签命中（2026-11-18 补齐）
		{
			const int8_t bt = hit_bag_tab(cursor_relative);
			if (bt >= 0)
			{
				if (clicked && backpack_tab != static_cast<uint8_t>(bt))
				{
					backpack_tab = static_cast<uint8_t>(bt);
					// 2026-12-06: 切tab重置滚动行,避免沿用上一tab的行数越界/空页。
					backpack_scroll_row = 0;
				}
				return Cursor::State::IDLE;
			}
		}

		// 2026-11-30：可点数字分页条命中（083 参考端 1|2|3|4|5）。
		{
			const int16_t px = cursor_relative.x();
			const int16_t py = cursor_relative.y();
			// 2026-12-03：命中区跟随绘制居中（商品区中心481）。
			const int16_t bar_x = static_cast<int16_t>(WND_LIST_X + 206 - page_label.width() / 2);
			// 2026-12-04：命中区对齐draw的墨迹区（原写死WND_LIST_Y+418比墨迹顶低~5px→难点中）。
			const int16_t pband_top = 505, pband_h = 19;
			const int16_t p_ink_h = static_cast<int16_t>(page_label.height() - page_label.ink_offset());
			const int16_t p_ink_top = static_cast<int16_t>(pband_top + (pband_h - p_ink_h) / 2);
			const int16_t bar_y = static_cast<int16_t>(p_ink_top - 2);
			const int16_t bar_h = static_cast<int16_t>(p_ink_h + 4);
			if (py >= bar_y && py < bar_y + bar_h && page_hit_count > 0)
			{
				for (uint8_t k = 0; k < page_hit_count; k++)
				{
					const int16_t hx = static_cast<int16_t>(bar_x + page_hits[k].x);
					if (px >= hx && px < hx + page_hits[k].w)
					{
						if (clicked)
						{
							const int16_t cur = static_cast<int16_t>(list_offset / MAX_ITEMS);
							change_list_page(static_cast<int16_t>(page_hits[k].page - cur));
						}
						return Cursor::State::IDLE;
					}
				}
			}
		}

		// D 3 模式 tab 命中（点击切 mode）：1 购买试穿 / 2 我的现状 / 3 原型。
		// Tooltip::Parent 无 CASHSHOP 枚举，按"照抄 UIStateGame"口径用 SHOP。
		{
			const int8_t mt = hit_mode_tab(cursor_relative);
			if (mt >= 0)
			{
				if (clicked && mode_tab != static_cast<uint8_t>(mt))
				{
					mode_tab = static_cast<uint8_t>(mt);
					if (mode_tab == 1)
					{
						// 购买试穿：进入 try-on 模式，无需额外状态（货板点击即试穿）。
						LOG(LOG_INFO, "UICashShop: mode=try-on");
					}
					else if (mode_tab == 2)
					{
						reset_preview_to_baseline();
						LOG(LOG_INFO, "UICashShop: mode=my-look reset baseline");
					}
					else if (mode_tab == 3)
					{
						// 2026-12-04 原型：角色初始裸装。
						reset_preview_to_prototype();
						LOG(LOG_INFO, "UICashShop: mode=prototype fallback baseline");
					}
					else
					{
						LOG(LOG_INFO, "UICashShop: mode=hot-recs");
					}
					clear_tooltip_shop();
				}
				return Cursor::State::IDLE;
			}
		}

		// list_slider 已移除（2026-11-18），分页统一由箭头按钮 + change_list_page 处理。

		// 货板左区（图标）点击试穿；购买/礼物钮仍走 MapleButton。
		if (try_on_plate_at(cursor_relative, clicked))
		{
			// G 装备 tooltip：悬停商品卡显示 item tooltip（装备号段自动走 EquipTooltip）。
			show_item_at_plate(cursor_relative);
			return clicked ? Cursor::State::CLICKING : Cursor::State::IDLE;
		}

		// 2026-12-03 对齐原生 CCSWnd_Best::OnMouseButton@0x4bb884：热销榜点击即购买。
		// 用榜单 SN 回查商品目录取 sn/price，复用商品格的 UICashBuyConfirm 付费确认链。
		// 第5格(i==4)原生是打包购买，本端先显式预留（无打包协议），不误触发单件买。
		if (click_edge)
		{
			const auto& best = UIStateCashShop::cash_best_sellers;
			for (uint8_t i = 0; i < BEST_ROWS && i < best.size(); ++i)
			{
				const int16_t bx = BEST_ITEM_X;
				const int16_t by = static_cast<int16_t>(BEST_ITEM_Y0 + BEST_ITEM_DY * i);
				Rectangle<int16_t> slot_hit(Point<int16_t>(bx, by),
					Point<int16_t>(bx + BEST_ITEM_SLOT, by + BEST_ITEM_SLOT));
				if (!slot_hit.contains(cursor_relative)) continue;
				if (i == 4) break; // 打包购买预留
				for (const CashCommodity& c : UIStateCashShop::cashshop_commodities)
				{
					if (c.sn != best[i] || c.price <= 0) continue;
					const int32_t nx = UIStateCashShop::cash_balances_ready ? UIStateCashShop::cash_nx_credit : 0;
					const int32_t maple = UIStateCashShop::cash_balances_ready ? UIStateCashShop::cash_maple_point : 0;
					const int32_t prepaid = UIStateCashShop::cash_balances_ready ? UIStateCashShop::cash_nx_prepaid : 0;
					UI::get().emplace<UICashBuyConfirm>(c.itemid, c.price, c.sn, nx, maple, prepaid,
						[c_sn = c.sn](int32_t useNX) {
							UICashShop::set_pending_buy(c_sn);
							CashShopBuyPacket(useNX, c_sn).dispatch();
						});
					return UIElement::send_cursor(clicked, cursorpos);
				}
				break;
			}
		}
		// G 热销榜图标悬停：按榜单 SN 回查目录 itemid 显示 tooltip。
		show_best_tooltip(cursor_relative);
		// 已购道具(2×6)/背包(4×3)格子 tooltip：补齐商城内最后两处无 tooltip 的图标区。
		show_inventory_tooltip(cursor_relative);
		// 2026-12-03：已购↔背包双向双击（原生 Locker 0x4b053b / Inventory 0x4b16f1 msg==515）。
		// 双击已购格→CashShopTakePacket(0x0D 取回背包)；双击背包格→CashShopPutPacket(0x0E 存入已购)。
		if (click_edge)
		{
			const auto& inv = UIStateCashShop::cash_inventory;
			const int16_t cell = 31;
			int16_t cellid = -1; // >=0 已购格；<0 背包格=-(idx+1)
			const CashInvEntry* hit_entry = nullptr;
			for (uint8_t slot = 0; slot < PURCH_ROWS * PURCH_COLS; ++slot)
			{
				const int16_t idx = purch_visible_inv_index(static_cast<size_t>(purch_offset) + slot);
				if (idx < 0) break;
				const int16_t px = static_cast<int16_t>(PURCH_X0 + (slot % PURCH_COLS) * PURCH_DX);
				const int16_t py = static_cast<int16_t>(PURCH_Y0 + (slot / PURCH_COLS) * PURCH_DY);
				if (Rectangle<int16_t>(Point<int16_t>(px, py),
					Point<int16_t>(px + cell, py + cell)).contains(cursor_relative))
				{ cellid = static_cast<int16_t>(slot); hit_entry = &inv[static_cast<size_t>(idx)]; break; }
			}
			if (!hit_entry)
			{
				// 2026-12-04 C1：背包格命中改从角色真实Inventory（与draw同映射），
				// 不再用cash_inventory后12项（那是locker，常空→双击触发不到）。
				static const InventoryType::Id BAGTYPE[5] = {
					InventoryType::Id::EQUIP, InventoryType::Id::USE, InventoryType::Id::SETUP,
					InventoryType::Id::ETC, InventoryType::Id::CASH };
				const Inventory& pinv = Stage::get().get_player().get_inventory();
				const auto btype = BAGTYPE[backpack_tab < 5 ? backpack_tab : 0];
				const int16_t sm = pinv.get_slotmax(btype);
				uint8_t shown = 0;
				for (int16_t sl = 1 + backpack_scroll_row * 4; sl <= sm && shown < BACKPACK_ROWS * BACKPACK_COLS; ++sl)
				{
					const int32_t iid = pinv.get_item_id(btype, sl);
					if (iid <= 0) continue;
					const int16_t px = static_cast<int16_t>(BACKPACK_X0 + (shown % BACKPACK_COLS) * 35);
					const int16_t py = static_cast<int16_t>(BACKPACK_Y0 + (shown / BACKPACK_COLS) * 35);
					if (Rectangle<int16_t>(Point<int16_t>(px, py),
						Point<int16_t>(px + cell, py + cell)).contains(cursor_relative))
					{
						const size_t skip = PURCH_ROWS * PURCH_COLS;
						cellid = -static_cast<int16_t>(skip + shown + 1);
						static CashInvEntry bag_entry; // 真实背包格的伪entry（仅取itemid/cash_id）
						bag_entry.itemid = iid;
						bag_entry.cash_id = static_cast<int64_t>(pinv.get_cash_id(btype, sl));
						hit_entry = &bag_entry;
						break;
					}
					++shown;
				}
			}
			if (hit_entry && hit_entry->cash_id == 0 && cellid < 0)
			{
				// 2026-12-04 原生sub_472820：非cash道具无cash slot，双击被吞。
				// 本端补提示，避免"静默不可选"；图标已叠灰罩表示不可选。
				UI::get().emplace<UIOk>(Locale::text("cashshop.only_cash_selectable"), [](bool) {});
			}
			if (hit_entry && hit_entry->cash_id != 0)
			{
				const uint32_t now = SDL_GetTicks();
				if (cellid == last_dbl_cell && now - last_dbl_tick < 500)
				{
					// 2026-12-03 对齐原生双击存取校验（CCSWnd_Locker/Inventory OnMouseButton）。
					// 锁超时兜底：服务端静默拒收(如 findByCashId 未命中)无回执，3s后自动解锁，
					// 杜绝永久卡死导致"取不出"（前版本 bug）。
					if (dbl_req_lock && now - dbl_lock_tick > 800) { dbl_req_lock = false; } // 2026-12-03 缩短静默回执等待
					if (dbl_req_lock) { last_dbl_cell = -1; last_dbl_tick = 0; }
					else if (cellid >= 0)
					{
						// 取出：背包满→切到目标类型tab + SP_5603（原生 0x4b06d9），不发包。
						const InventoryType::Id itype = InventoryType::by_item_id(hit_entry->itemid);
						const Inventory& inv = Stage::get().get_player().get_inventory();
						if (inv.find_free_slot(itype) < 0)
						{
							if (auto w = UI::get().get_element<UIItemInventory>()) w->change_tab(itype);
							UI::get().emplace<UIOk>(Locale::text("cashshop.inv_full"), [](bool) {});
						}
						else
						{
							set_pending_take(hit_entry->cash_id); // 2026-12-03 记locker id供0x68回执删项
							CashShopTakePacket(static_cast<int32_t>(hit_entry->cash_id)).dispatch();
							dbl_req_lock = true; dbl_lock_tick = now; // 收0x0D回执应清（见下）
						}
					}
					else
					{
						// 存入：noMoveToLocker(原生SP_2507)→拒；invType用道具类型(非clamp推算)。
						const ItemData& idata = ItemData::get(hit_entry->itemid);
						if (idata && idata.is_no_move_to_locker())
							UI::get().emplace<UIOk>(Locale::text("cashshop.cannot_store"), [](bool) {});
						else
						{
							const InventoryType::Id itype = InventoryType::by_item_id(hit_entry->itemid);
							CashShopPutPacket(static_cast<int32_t>(hit_entry->cash_id), static_cast<int8_t>(itype)).dispatch();
							dbl_req_lock = true; dbl_lock_tick = now;
						}
					}
					LOG(LOG_DEBUG, "UICashShop: dblclick cashId=" << hit_entry->cash_id << " cell=" << cellid);
					last_dbl_cell = -1; last_dbl_tick = 0;
				}
				else { last_dbl_cell = cellid; last_dbl_tick = now; }
			}
		}

		return UIElement::send_cursor(clicked, cursorpos);
	}

	void UICashShop::send_scroll(double yoffset)
	{
		// 2026-12-04：滚轮分区处理——商品列表区上下翻页，背包区滚滑动条。
		const Point<int16_t> cur = UI::get().get_cursor_position() - position;
		// 2026-12-04 已购区 x∈[21,231) y∈[349,419)：滚轮翻已购列表（每行6格）。
		const bool in_purch = cur.x() >= PURCH_X0 && cur.x() < PURCH_X0 + PURCH_COLS * PURCH_DX
			&& cur.y() >= PURCH_Y0 && cur.y() < PURCH_Y0 + PURCH_ROWS * PURCH_DY;
		if (in_purch)
		{
			// 2026-12-06：走slider自身滚动，滑块位置与purch_offset同步更新（原直接改offset致滑块不滚）。
			purch_slider.send_scroll(yoffset);
			return;
		}
		const bool in_list = cur.x() >= WND_LIST_X && cur.x() < WND_LIST_X + 420
			&& cur.y() >= WND_LIST_Y && cur.y() < WND_LIST_Y + 410;
		if (in_list)
		{
			// 2026-12-04：SDL wheel.y 上滚=+1→上一页(-1)，下滚=-1→下一页(+1)。
			if (yoffset > 0)
				change_list_page(-1);
			else if (yoffset < 0)
				change_list_page(1);
			return;
		}
		// 2026-12-06：只有落在背包区才滚背包，避免已购/列表边界外误触发背包。
		const bool in_backpack = cur.x() >= BACKPACK_X0 && cur.x() < BACKPACK_X0 + BACKPACK_COLS * 35
			&& cur.y() >= BACKPACK_Y0 && cur.y() < BACKPACK_Y0 + BACKPACK_ROWS * 35;
		if (in_backpack)
			backpack_slider.send_scroll(yoffset);
	}
	void UICashShop::remove_cursor()
	{
		backpack_slider.remove_cursor();
		purch_slider.remove_cursor(); // 2026-12-05
	}

	void UICashShop::send_key(int32_t keycode, bool pressed, bool escape)
	{
		// 预览沙盒：方向/跳（含 key-up）；须在 ESC/B/G 之前。
		switch (static_cast<KeyAction::Id>(keycode))
		{
		case KeyAction::Id::LEFT:
			preview_actor.send_action(KeyAction::Id::LEFT, pressed);
			return;
		case KeyAction::Id::RIGHT:
			preview_actor.send_action(KeyAction::Id::RIGHT, pressed);
			return;
		case KeyAction::Id::UP:
			preview_hold_up = pressed;
			preview_actor.send_action(KeyAction::Id::UP, pressed);
			return;
		case KeyAction::Id::DOWN:
			preview_hold_down = pressed;
			preview_actor.send_action(KeyAction::Id::DOWN, pressed);
			return;
		case KeyAction::Id::JUMP:
			preview_actor.send_action(KeyAction::Id::JUMP, pressed);
			return;
		default:
			break;
		}

		if (!pressed)
			return;
		if (escape)
		{
			// A2 帮助图打开时 ESC 先关帮助图，不直接退出商城。
			if (show_help_sheet)
			{
				show_help_sheet = false;
				return;
			}
			exit_cashshop();
			return;
		}
		if (keycode == 'B' || keycode == 'b')
		{
			button_pressed(Buttons::BtBuyAvatar);
		}
		else if (keycode == 'S' || keycode == 's')
		{
			button_pressed(Buttons::BtSearch);
		}
		else if (keycode == 'G' || keycode == 'g')
		{
			// 礼物快捷键：按 SN 送礼（复用 BtGift 的 s9 action 0x04 逻辑）。
			UI::get().emplace<UISoftKey>([](const std::string& tip) {
				try {
					int32_t sn = std::stoi(tip);
					if (sn <= 0) return;
					std::string name;
					if (auto ci = UI::get().get_element<UICharInfo>())
						name = ci->get_target_name();
					// 2026-12-03 P0漏网修复：s9 CashOperationHandler:201 message.isEmpty()静默丢弃，
					// msg不可写死空串——输完名字再输留言(msg非空)。
					auto ask_msg = [sn](const std::string& n) {
						if (n.empty()) return;
						UI::get().emplace<UISoftKey>([sn, n](const std::string& msg) {
							if (!msg.empty()) CashShopGiftPacket::gift_for_sn(0, sn, n, msg).dispatch(); // 2026-12-04 三档
						}, []() {}, Locale::text("cashshop.gift_msg_hint"));
					};
					if (!name.empty()) ask_msg(name);
					else UI::get().emplace<UISoftKey>([ask_msg](const std::string& n) { ask_msg(n); },
						[]() {}, Locale::text("cashshop.gift_name_hint"));
				} catch (...) {}
			}, []() {}, "SN");
		}
		else if (keycode == 'T' || keycode == 't')
		{
			button_pressed(Buttons::BtTakeoffAvatar);
		}
		else if (keycode == 'P' || keycode == 'p')
		{
			button_pressed(Buttons::BtSaveAvatar);
		}
		else if (keycode == 'W' || keycode == 'w')
		{
			button_pressed(Buttons::BtWish);
		}
		else if (keycode == 'M' || keycode == 'm')
		{
			button_pressed(Buttons::BtMileage);
		}
		else if (keycode == 'K' || keycode == 'k')
		{
			// 礼包购买：复用 BtDetailPackage（打开礼包详情），不发明新 opcode。
			button_pressed(Buttons::BtDetailPackage);
		}
		else if (keycode == 'D' || keycode == 'd')
		{
			button_pressed(Buttons::BtDetailPackage);
		}
		else if (keycode == 'I' || keycode == 'i')
		{
			// 背包扩容：s9 无对应 opcode，复用扩展钮的本地提示。
			button_pressed(Buttons::BtExtConsume);
		}
		else if (keycode == 'X' || keycode == 'x')
		{
			// 仓库扩容：同上，本地提示。
			button_pressed(Buttons::BtExtTrunk);
		}
		else if (keycode == 'C' || keycode == 'c')
		{
			// 角色栏扩容：同上，本地提示。
			button_pressed(Buttons::BtExtEquip);
		}
		else if (keycode == 'A' || keycode == 'a')
		{
			open_window_gated<UICashGachapon>("CashGachapon", "CashGachapon");
		}
		else if (keycode == 'R' || keycode == 'r')
		{
			refresh_cs_meta();
			LOG(LOG_DEBUG, "UICashShop: refresh_cs_meta");
		}
		else if (keycode == 'E' || keycode == 'e')
		{
			open_window_gated<UIRemoteGachapon>("RemoteGachapon", "RemoteGachapon");
		}
		else if (keycode == 'N' || keycode == 'n')
		{
			// 2026-12-04：改名窗（改名券商品购买成功后用；规则查询回执0x149会用）
			open_window_gated<UICashNameChange>("CashNameChange", "CashNameChange");
		}
		else if (keycode == 'T' || keycode == 't')
		{
			// 2026-12-04：转服窗（世界列表由回执下发）
			open_window_gated<UICashTransferWorld>("CashTransferWorld", "CashTransferWorld");
		}
	}

	UIElement::Type UICashShop::get_type() const
	{
		return TYPE;
	}

	void UICashShop::refresh_identity()
	{
		// 2026-12-03 用户确认：角色ID=角色名称；账号ID=登录账号中间脱敏（如 admin→ad**n）；黑色字。
		try
		{
			const CharStats& st = Stage::get().get_player().get_stats();
			std::string charname = st.get_name();              // 角色ID = 角色名
			std::string account = Configuration::get().get_auto_acc(); // 账号ID = 登录账号
			if (charname.empty()) charname = Locale::text("cashshop.name_unknown");
			// 脱敏：保留前2后1，中间以 * 代替（admin→ad**n）；长度<=3全显。
			std::string masked;
			if (account.size() <= 3) masked = account;
			else masked = account.substr(0, 2) + std::string(account.size() - 3, '*') + account.substr(account.size() - 1);
			job_label.change_text(charname);
			name_label.change_text(masked.empty() ? Locale::text("cashshop.name_unknown") : masked);
		}
		catch (...)
		{
			job_label.change_text(Locale::text("cashshop.name_unknown"));
			name_label.change_text(Locale::text("cashshop.name_unknown"));
		}
	}

	// 2026-12-03：扩栏按钮可用性（原生 EnableExTrunkButton@0x4b16b5 slots+4<=48）。
	// 槽位数据 CashShopHandlers.cpp:361-372 已 set_slotmax；抵用券 cash_nx_prepaid。
	bool UICashShop::ext_available(uint8_t idx) const
	{
		// 2026-12-04：去掉余额一刀切——之前prepaid<4000把5个钮全置灰（与slotmax无关），
		// 现在只按各栏slotmax判上限；余额不足让服务端拒绝时给反馈，不再客户端全灰。
		if (idx < 4)
		{
			const InventoryType::Id type = static_cast<InventoryType::Id>(idx + 1); // 1..4
			// 2026-12-07: cap改读服务端下发(inventory_slot_limit)，无数据兜底96；不再写死96。
			const uint8_t cap = Stage::get().get_player().get_inventory().get_slot_cap();
			return static_cast<int32_t>(Stage::get().get_player().get_inventory().get_slotmax(type)) + 4 <= static_cast<int32_t>(cap);
		}
		return static_cast<int32_t>(UIStateCashShop::cash_storage_slots) + 4 <= 48; // 2026-12-04 原生EnableExTrunkButton@0x4b16b5上限48
	}

	void UICashShop::refresh_cs_meta()
	{
		refresh_identity();
		int wish_n = 0;
		for (int32_t sn : UIStateCashShop::cash_wishlist)
			if (sn != 0)
				++wish_n;
		std::string tip = Locale::format_all("cashshop.meta",
			{ std::to_string(UIStateCashShop::cash_inventory.size()),
			std::to_string(UIStateCashShop::cash_gifts.size()), std::to_string(wish_n) });
		if (UIStateCashShop::cash_storage_slots > 0)
			tip += " " + Locale::format("cashshop.meta_stor", std::to_string(UIStateCashShop::cash_storage_slots));
		cs_meta_label.change_text(tip);
	}

	void UICashShop::refresh_inventory_view()
	{
		// handler 在 cash_inventory 变化（0x4B/0x57/0x68/0x6A/0x6C 等）后调用。
		// 仅 active 时重建：构造期 refresh_cs_meta 不调本方法，避免 items 未就绪崩溃。
		if (!is_active())
			return;
		// 2026-12-04：背包/已购变化不重置商品列表页（rebuild_items()无参会list_offset=0）。
		rebuild_items(true);
		update_items();
	}

	// ---- 购买回执状态机（MinMS B3 移植；仅客户端状态，不新增 opcode） ----
	// static 定义放在 UICashShop.cpp，供 Net/Handlers 经 UICashShop:: 静态方法访问。
	int32_t UICashShop::pending_buy_sn = 0;

	// 2026-12-03 取出回执状态机（MinMS 移植）：发包时记 locker cash_id，回执用它删 locker 项。
	int64_t UICashShop::pending_take_cash_id = 0;
	void UICashShop::set_pending_take(int64_t cash_id)
	{
		pending_take_cash_id = cash_id;
		LOG(LOG_DEBUG, "UICashShop: pending_take_cash_id=" << cash_id);
	}
	void UICashShop::confirm_take_from_locker()
	{
		if (pending_take_cash_id == 0)
			return;
		auto& inv = UIStateCashShop::cash_inventory;
		const auto before = inv.size();
		inv.erase(std::remove_if(inv.begin(), inv.end(),
			[](const CashInvEntry& x) { return x.cash_id == pending_take_cash_id; }), inv.end());
		if (inv.size() != before)
			LOG(LOG_DEBUG, "UICashShop: removed locker item cashId=" << pending_take_cash_id);
		pending_take_cash_id = 0;
	}

	void UICashShop::set_pending_buy(int32_t sn)
	{
		// 发购买包后置位：记录本次请求的 sn，供成功/失败回执对账。
		pending_buy_sn = sn;
		LOG(LOG_DEBUG, "UICashShop: pending_buy_sn set=" << sn);
	}

	void UICashShop::confirm_purchase_success()
	{
		// s9 服务端 buy 成功后回 0x57 showBoughtCashItem（单件）/0x89（礼包），
		// handler 已把到货项 push 进 cash_inventory。本端"购物车"栏即该服务端权威
		// 容器，无 MinMS 的客户端 cart_items，故这里只清 pending 并刷新 UI：
		// 不按 sn 删除——0x57 的 sn 就是刚到货项，删它会把新买的东西删掉。
		if (pending_buy_sn == 0)
			return;
		const int32_t sn = pending_buy_sn;
		pending_buy_sn = 0;
		// 购物车完整生命周期：购买成功后从待购暂存移除该 sn（不删 cash_inventory！）。
		{
			auto& cart = UIStateCashShop::local_cart_sns;
			auto it = std::find(cart.begin(), cart.end(), sn);
			if (it != cart.end()) cart.erase(it);
		}
		refresh_cs_meta();
		// 2026-11-23 K 项补齐：停在当前 tab 立即重建 items，避免必须切 tab 才见新货。
		// 仅当本 UI 处于 active 时重建，杜绝后台/关闭态的无效重绘。
		if (is_active())
		{
			rebuild_items(true); // 2026-12-04 购买后保持当前页
			update_items();
		}
		LOG(LOG_DEBUG, "UICashShop: purchase confirmed sn=" << sn
			<< " inv=" << UIStateCashShop::cash_inventory.size());
	}

	void UICashShop::clear_pending_buy()
	{
		// 失败回执（0x5C）：清 pending，保留购物车不动（MinMS 同口径）。
		if (pending_buy_sn != 0)
			LOG(LOG_DEBUG, "UICashShop: purchase failed, pending cleared sn=" << pending_buy_sn);
		pending_buy_sn = 0;
	}

	bool UICashShop::can_try_on(int32_t item_id) const
	{
		if (item_id <= 0)
			return false;

		const int32_t type = item_id / 10000;
		const int32_t prefix = item_id / 1000000;

		// 脸/发券 2xxxx / 3xxxx
		if (type == 2 || type == 3)
			return true;

		// Cash effect coupons: Cash img carries an effect node.
		if (has_cash_item_effect(item_id))
			return true;

		// Pets (500xxxx): preview via PetLook.
		if (type == 500)
			return true;

		// 角色装备 1xxxxxx；跳过宠物装 180–183
		if (prefix == 1 && !(type >= 180 && type <= 183))
		{
			// 2026-12-04 性别校验（原生 WearCommodity/GetCommodityGender@0x4bb716）：
			// 商品性别非通用(2)且≠玩家性别→不可试穿。玩家get_female()(CharStats.cpp:421)，
			// 道具get_gender()(ItemData.cpp:306，口径id/1000%10 与原生一致)。
			const int8_t itemg = ItemData::get(item_id).get_gender();
			if (itemg != 2)
			{
				const bool female = Stage::get().get_player().get_stats().get_female();
				const int8_t want = female ? 1 : 0;
				if (itemg != want)
					return false; // 调用点给"性别不符"提示
			}
			return true;
		}

		return false;
	}

	void UICashShop::reset_preview_to_prototype()
{
	// 2026-12-04 原型按钮：角色初始裸装（MinMS UICashShop.cpp:1792-1813）。
	avatar_look = avatar_baseline;
	avatar_look.set_stance(Stance::Id::STAND1);
	avatar_look.set_expression(Expression::Id::DEFAULT);
	for (EquipSlot::Id slot : EquipSlot::values)
	{
		if (slot == EquipSlot::Id::NONE || slot == EquipSlot::Id::LENGTH) continue;
		avatar_look.remove_equip(slot);
	}
	avatar_look.add_equip(Clothing::TOP_DEFAULT_ID);
	avatar_look.add_equip(Clothing::BOTTOM_DEFAULT_ID);
	preview_try_on_items.clear();
	preview_try_on_sns.clear(); // 2026-12-04 SN映射与集合成对清理
	clear_preview_pet();
	clear_preview_effect();
	LOG(LOG_DEBUG, "UICashShop: reset_preview_to_prototype");
}

void UICashShop::reset_preview_to_baseline()
	{
		avatar_look = avatar_baseline;
		avatar_look.set_direction(false);
		avatar_look.set_stance(Stance::Id::STAND1);
		avatar_look.set_expression(Expression::Id::DEFAULT);
		preview_try_on_items.clear();
		preview_try_on_sns.clear(); // 2026-12-04 SN映射与集合成对清理
		clear_preview_pet();
		clear_preview_effect();
		init_preview_sandbox();
	}

	void UICashShop::init_preview_sandbox()
	{
		// 治本：preview_actor 默认构造的 look 其 face/body/hair 裸指针全为
		// nullptr，update() 里 face->get_delay() 会解引用空指针闪退。
		// 灌入进店玩家的外观，让预览沙盒立绘有完整外观（face/body/hair 指向
		// facetypes/hairstyles/bodytypes 静态 map 元素，浅拷贝指针稳定）。
		// 玩家上下文缺失时跳过赋值，由 CharLook::update() 的空守卫兜底不崩。
		try
		{
			const CharLook& playerlook = Stage::get().get_player().get_look();
			if (playerlook.get_face() && playerlook.get_body() && playerlook.get_hair())
				preview_actor.get_look() = playerlook;
		}
		catch (...)
		{
		}

		preview_physics.install_floor(
			0,
			static_cast<int16_t>(PREVIEW_WELL_W - 1),
			PREVIEW_FLOOR_Y);
		preview_ladder = Ladder(
			PREVIEW_LADDER_X,
			PREVIEW_LADDER_Y1,
			PREVIEW_LADDER_Y2,
			true);
		preview_actor.use_sandbox_fht(&preview_physics.get_fht());
		preview_actor.get_stats().set_stat(MapleStat::Id::HP, 100);
		preview_actor.get_stats().set_stat(MapleStat::Id::MAXHP, 100);
		preview_actor.get_stats().init_totalstats();
		preview_actor.set_state(Char::State::STAND);
		preview_actor.set_direction(true);
		preview_actor.respawn(
			Point<int16_t>(PREVIEW_SPAWN_X, static_cast<int16_t>(PREVIEW_FLOOR_Y - 8)),
			false);
		preview_actor.set_direction(true);
		preview_hold_up = false;
		preview_hold_down = false;
	}

	Point<int16_t> UICashShop::preview_feet_art() const
	{
		const Point<int16_t> well = preview_actor.get_position();
		return Point<int16_t>(
			static_cast<int16_t>(PREVIEW_WELL_X + well.x()),
			static_cast<int16_t>(PREVIEW_WELL_Y + well.y()));
	}

	nl::node UICashShop::cash_item_effect_root(int32_t item_id) const
	{
		if (item_id <= 0)
			return {};
		const std::string strprefix = "0" + std::to_string(item_id / 10000);
		const std::string strid = "0" + std::to_string(item_id);
		return nl::nx::Item["Cash"][strprefix + ".img"][strid]["effect"];
	}

	nl::node UICashShop::cash_item_effect_stance(int32_t item_id, Stance::Id stance) const
	{
		nl::node effect = cash_item_effect_root(item_id);
		if (!effect)
			return {};
		// v83 Cash effect nodes are keyed by stance name (stand1) or by frame
		// index ("0","1"...) under effect/ or effect/default/, NOT by this port's
		// Stance::names (whose STAND1 slot is misaligned to "stabTF"). Prefer the
		// stance literal, then frame 0, then default so every on-sale layout resolves.
		const char* stance_literals[] = { "stand1", "stand", "default" };
		for (const char* lit : stance_literals)
		{
			nl::node hit = effect[lit];
			if (hit)
				return hit;
		}
		return effect["0"];
	}

	bool UICashShop::has_cash_item_effect(int32_t item_id) const
	{
		return static_cast<bool>(cash_item_effect_stance(item_id, Stance::Id::STAND1));
	}

	void UICashShop::clear_preview_effect()
	{
		preview_effect_item_id = 0;
		preview_effect = Animation();
		preview_effect_below = false;
	}

	void UICashShop::set_preview_effect(int32_t item_id)
	{
		nl::node src = cash_item_effect_stance(item_id, Stance::Id::STAND1);
		if (!src)
		{
			clear_preview_effect();
			return;
		}
		int32_t z = 0;
		if (src["z"].data_type() == nl::node::type::integer)
			z = src["z"];
		preview_effect_item_id = item_id;
		preview_effect_below = z < 0;
		preview_effect = Animation(src);
	}

	void UICashShop::clear_preview_pet()
	{
		preview_pet = PetLook();
	}

	void UICashShop::set_preview_pet(int32_t item_id)
	{
		if (item_id <= 0)
		{
			clear_preview_pet();
			return;
		}
		const Point<int16_t> feet = preview_actor.get_position();
		const std::string pet_name = ItemData::get(item_id).get_name();
		preview_pet = PetLook(item_id, pet_name, 0,
			Point<int16_t>(static_cast<int16_t>(feet.x() - 40), feet.y()), 2, 0);
	}

	void UICashShop::apply_preview_controls()
	{
		if (!preview_actor.is_climbing())
		{
			const Point<int16_t> pos = preview_actor.get_position();

			if (preview_hold_up && preview_ladder.inrange(pos, true))
				preview_actor.set_ladder(preview_ladder);
			else if (preview_hold_down && preview_ladder.inrange(pos, false))
				preview_actor.set_ladder(preview_ladder);
		}

		preview_actor.update(preview_physics);

		Stance::Id st = Stance::Id::STAND1;

		switch (preview_actor.get_char_state())
		{
		case Char::State::WALK:
			st = Stance::Id::WALK1;
			break;
		case Char::State::FALL:
			st = Stance::Id::JUMP;
			break;
		case Char::State::LADDER:
			st = Stance::Id::LADDER;
			break;
		case Char::State::ROPE:
			st = Stance::Id::ROPE;
			break;
		case Char::State::PRONE:
			st = Stance::Id::PRONE;
			break;
		case Char::State::STAND:
		default:
			st = Stance::Id::STAND1;
			break;
		}

		avatar_look.set_stance(st);
		avatar_look.set_direction(preview_actor.getflip());
	}

	void UICashShop::untry_one_equip_slot(int32_t item_id)
{
	// 2026-12-04 试穿取消：只还原该道具占用的槽到baseline，其它槽不动。
	// 对齐 MinMS untry_on_item:1833-1876 / IDA OnWear@0x4ac405 的单槽操作语义。
	const int32_t type = item_id / 10000;
	// 脸/发：本端Face/Hair无id getter，取消时回baseline整体再重放剩余装备试穿项。
	if (type == 2 || type == 3)
	{
		avatar_look = avatar_baseline;
		avatar_look.set_direction(false);
		clear_preview_pet();
		clear_preview_effect();
		for (int32_t id : preview_try_on_items)
		{
			const int32_t t = id / 10000;
			if (t == 2) avatar_look.set_face(id);
			else if (t == 3) avatar_look.set_hair(id);
			else if (t == 500) set_preview_pet(id);
			else if (has_cash_item_effect(id)) set_preview_effect(id);
			else avatar_look.add_equip(id);
		}
		return;
	}
	if (type == 500) { clear_preview_pet(); return; }
	if (has_cash_item_effect(item_id)) { clear_preview_effect(); return; }
	const EquipData& ed = EquipData::get(item_id);
	if (!ed) return;
	const EquipSlot::Id slot = ed.get_eqslot();
	if (slot == EquipSlot::Id::NONE || slot == EquipSlot::Id::LENGTH) return;
	avatar_look.remove_equip(slot);
	const int32_t base_id = avatar_baseline.get_equips().get_equip(slot);
	if (base_id > 0)
		avatar_look.add_equip(base_id);
}

void UICashShop::clear_conflicting_try_ons(int32_t item_id)
	{
		const int32_t type = item_id / 10000;

		if (type == 2 || type == 3)
		{
			for (auto it = preview_try_on_items.begin(); it != preview_try_on_items.end();)
			{
				if ((*it) / 10000 == type)
				{
					untry_one_equip_slot(*it);
					it = preview_try_on_items.erase(it);
				}
				else
					++it;
			}
			return;
		}

		// Pets: only one preview pet at a time.
		if (type == 500)
		{
			for (auto it = preview_try_on_items.begin(); it != preview_try_on_items.end();)
			{
				if ((*it) / 10000 == 500)
				{
					untry_one_equip_slot(*it);
					it = preview_try_on_items.erase(it);
				}
				else
					++it;
			}
			return;
		}

		// Cash effects: only one preview effect at a time.
		if (has_cash_item_effect(item_id))
		{
			for (auto it = preview_try_on_items.begin(); it != preview_try_on_items.end();)
			{
				if (has_cash_item_effect(*it))
				{
					untry_one_equip_slot(*it);
					it = preview_try_on_items.erase(it);
				}
				else
					++it;
			}
			return;
		}

		const EquipData& ed = EquipData::get(item_id);
		if (!ed)
			return;

		const EquipSlot::Id slot = ed.get_eqslot();
		for (auto it = preview_try_on_items.begin(); it != preview_try_on_items.end();)
		{
			const EquipData& other = EquipData::get(*it);
			if (other && other.get_eqslot() == slot)
			{
				untry_one_equip_slot(*it);
				it = preview_try_on_items.erase(it);
			}
			else
				++it;
		}
	}

	void UICashShop::apply_try_on_item(int32_t item_id)
	{
		if (!can_try_on(item_id))
			return;

		clear_conflicting_try_ons(item_id);
		preview_try_on_items.insert(item_id);

		// 2026-12-04：在当前预览look上叠加试穿（原生OnWear/MinMS apply_try_on_item语义），
		// 不再回baseline——否则原型(裸装)后试穿会变"我的现状+试穿装"。
		// 冲突旧项已由 clear_conflicting_try_ons 逐槽还原，这里只对新item操作。
		avatar_look.set_direction(false);
		{
			const int32_t type = item_id / 10000;
			if (type == 2)
				avatar_look.set_face(item_id);
			else if (type == 3)
				avatar_look.set_hair(item_id);
			else if (type == 500)
				set_preview_pet(item_id);
			else if (has_cash_item_effect(item_id))
				set_preview_effect(item_id);
			else
				avatar_look.add_equip(item_id);
		}

		avatar_look.set_stance(Stance::Id::STAND1);
		avatar_look.set_expression(Expression::Id::DEFAULT);
		LOG(LOG_DEBUG, "UICashShop: try-on item=" << item_id
			<< " stack=" << preview_try_on_items.size());
	}

	void UICashShop::set_try_on_sn(int32_t item_id, int32_t sn)
{
	if (item_id > 0 && sn > 0)
		preview_try_on_sns[item_id] = sn;
}

void UICashShop::toggle_try_on_item(int32_t item_id)
	{
		if (!can_try_on(item_id))
		{
			// 2026-12-04：失败给提示（旧静默return），性别不符最常见。
			const int8_t itemg = item_id > 0 ? ItemData::get(item_id).get_gender() : 2;
			if (itemg != 2)
			{
				const bool female = Stage::get().get_player().get_stats().get_female();
				if (itemg != (female ? 1 : 0))
					UI::get().emplace<UIOk>(Locale::text("cashshop.tryon_gender_mismatch"), [](bool) {});
			}
			return;
		}

		if (preview_try_on_items.count(item_id) > 0)
		{
			preview_try_on_items.erase(item_id);
			// 2026-12-04：取消试穿只还原该槽，不再全量回baseline。
			untry_one_equip_slot(item_id);
			avatar_look.set_direction(false);
			avatar_look.set_stance(Stance::Id::STAND1);
			avatar_look.set_expression(Expression::Id::DEFAULT);
			LOG(LOG_DEBUG, "UICashShop: untry item=" << item_id);
			return;
		}

		apply_try_on_item(item_id);
	}

	bool UICashShop::try_on_plate_at(Point<int16_t> cursor_relative, bool clicked)
	{
		for (size_t i = 0; i < MAX_ITEMS; i++)
		{
			const int16_t index = static_cast<int16_t>(i + list_offset);
			if (index < 0 || index >= static_cast<int16_t>(items.size()))
				continue;

			const int col = static_cast<int>(i % 2);
			const int row = static_cast<int>(i / 2);
			const int16_t plate_x = static_cast<int16_t>(WND_LIST_X + PLATE_DX * col);
			const int16_t plate_y = static_cast<int16_t>(WND_LIST_Y + 2 + PLATE_DY * row);
			// 左图标区，避开 BtBuy/BtGift（约 x+80）。
			Rectangle<int16_t> icon_hit(
				Point<int16_t>(plate_x, plate_y),
				Point<int16_t>(static_cast<int16_t>(plate_x + 78), static_cast<int16_t>(plate_y + PLATE_H)));

			if (!icon_hit.contains(cursor_relative))
				continue;

			// 2026-12-04 按原生 sub_4B70CE@0x4b70ce（msg==515 双击即试穿）：
			// 单击只选中显示 tooltip；双击同格(<500ms)才试穿，且不受 mode 限制。
			if (clicked)
			{
				const uint32_t now = SDL_GetTicks();
				if (static_cast<int16_t>(index) == last_plate_idx && now - last_plate_tick < 500)
				{
					{
						const int32_t tid = items[static_cast<size_t>(index)].get_item_id();
						set_try_on_sn(tid, items[static_cast<size_t>(index)].get_sn());
						toggle_try_on_item(tid);
					}
					last_plate_idx = -1; last_plate_tick = 0;
				}
				else { last_plate_idx = static_cast<int16_t>(index); last_plate_tick = now; }
			}

			return true;
		}

		return false;
	}

	void UICashShop::exit_cashshop(bool request_server_return)
	{
		// 2026-11-28 晚回归修复「退出后 NPC 点不了、商城进不去」：
		// 商城退出走换线：ChangeMapPacket 空包 → 服务端 enterFromCashShop →
		// 发 CHANGE_CHANNEL → 客户端 ChangeChannelHandler/parse_login 重连新频道 →
		// 补发 PlayerLoginPacket → 新频道服 PlayerLoggedinHandler 把玩家加回地图并
		// 下发 SET_FIELD（NPC/Mob/传送门）。
		// 补发的时机必须在「重连后的新连接」上，不能在旧的商城连接上立即发，
		// 故统一由 ChangeChannelHandler 设置 channel_reentry_pending 标记，
		// parse_login 重连成功后补发（与 UIChannel 主动换线同口径）。
		// 上一轮误把 PlayerLoginPacket 从 exit_cashshop 删除且没在换线路径补标记，
		// 导致玩家换线后 logged-out → NPC 点不动、商城进不去。
		if (request_server_return)
			ChangeMapPacket().dispatch();

		// 2026-11-18 退出商城黑屏根治在 Stage::load 侧（见 Stage.cpp:62：
		// mapid 变化即强制 load_map）。进商城时 load_map(-1) 把 Stage::mapid 置 -1，
		// 这里的 load(真实mapid) 因此能真正换图、respawn 按真实地图重播 BGM。
		UI& ui = UI::get();
		ui.change_state(UI::State::GAME);

		Stage& stage = Stage::get();
		Player& player = stage.get_player();

		int32_t mapid = player.get_stats().get_mapid();
		uint8_t portalid = player.get_stats().get_portal();

		stage.load(mapid, portalid);
		stage.transfer_player();

		ui.enable();
		Timer::get().start();
		GraphicsGL::get().unlock();
	}

	void UICashShop::refresh_best_icons()
	{
		// 右侧热销榜：按服务端 cash_best_sellers 顺序回查目录取图标。
		// 名次数字/底色烘焙在 backgrnd，这里只填 x=742..773 的浅色槽。
		for (uint8_t i = 0; i < BEST_ROWS; i++)
			best_icons[i] = Texture();
		const std::vector<CashCommodity>& catalog = UIStateCashShop::cashshop_commodities;
		const std::vector<int32_t>& best = UIStateCashShop::cash_best_sellers;
		for (uint8_t i = 0; i < BEST_ROWS && i < best.size(); i++)
		{
			for (const CashCommodity& c : catalog)
			{
				if (c.sn != best[i] || c.itemid <= 0)
					continue;
				best_icons[i] = ItemData::get(c.itemid).get_icon(false);
				break;
			}
		}
	}

	// A 徽章 label 推导：唯一有据可依的是服务端/Commodity 的 priority>=8（热卖标记，
	// 与 matches_sub 里装备"热销按 priority>=8"同口径）。period/price 无法可靠
	// 判定 NEW/SALE/EVENT 等标签，故其余一律 NONE——不臆测，避免误导玩家。
	// 判定内联在 rebuild_items 成员上下文：Item 是 UICashShop 私有嵌套类，
	// 若抽成命名空间级自由函数，其签名里的 Item::Label 会在类外作用域解析而触发 C2248。
	void UICashShop::rebuild_items(bool keep_page)
	{
		// 2026-12-04：购买回执保页——旧无条件 list_offset=0 使购买后跳回第一页。
		const int16_t old_offset = list_offset;
		refresh_best_icons();
		if (!keep_page)
			list_offset = 0;
		items.clear();
		const int8_t want_cat = TAB_CATEGORY[menu_index < 9 ? menu_index : 0];

		if (want_cat == -1)
		{
			// 2026-12-04 购物车tab（对齐MinMS）：显示本地待购清单 local_cart_sns，
			// 按SN回查 cashshop_commodities 保留真实价格（不再显示 locker 的 x1 持有数）。
			// 已购未取数据不丢——背包区已从真实Inventory取，此处专用于购物车。
			for (int32_t sn : UIStateCashShop::local_cart_sns)
			{
				if (sn <= 0) continue;
				for (const CashCommodity& c : UIStateCashShop::cashshop_commodities)
				{
					if (c.sn != sn) continue;
					items.emplace_back(c.itemid, c.sn, c.price, Item::Label::NONE, 0, 1);
					break;
				}
			}
			return;
		}

		const std::vector<CashCommodity>& catalog = UIStateCashShop::cashshop_commodities;

		if (menu_index == 1)
		{
			// 热卖：服务端 openCashShop 网格给出的榜位序列（cat × gender × 前 5）。
			// 按 SN 回查目录，保持服务端顺序；目录里没有的 SN 跳过。
			for (int32_t sn : UIStateCashShop::cash_best_sellers)
			{
				for (const CashCommodity& c : catalog)
				{
					if (c.sn != sn)
						continue;
					const Item::Label label = c.priority >= 8 ? Item::HOT : Item::NONE;
					items.emplace_back(c.itemid, c.sn, c.price, label, 0, static_cast<uint16_t>(c.count));
					break;
				}
			}
			if (!items.empty())
				return;
			// 榜单为空（新服无购买记录）时回落全目录，避免整页签空白。
		}

		for (const CashCommodity& c : catalog)
		{
			// 首页（MAIN=8）在本服目录仅 4 条，作为落地页会重新造成「商城没商品」
			// 的观感；故首页显示全量（目录已按 Priority 降序 → ItemId 升序）。
			if (want_cat != 8 && c.sn / 10000000 != want_cat)
				continue;
			if (active_sub_count() > 0 && !matches_sub(c))
				continue;
			// 2026-11-23 全量补齐：本地搜索过滤（BtSearch 写 search_query）。大小写不敏感子串匹配。
			if (!search_query.empty())
			{
				std::string lname = c.name, lq = search_query;
				std::transform(lname.begin(), lname.end(), lname.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
				std::transform(lq.begin(), lq.end(), lq.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
				if (lname.find(lq) == std::string::npos)
					continue;
			}
			const Item::Label label = c.priority >= 8 ? Item::HOT : Item::NONE;
			items.emplace_back(c.itemid, c.sn, c.price, label, 0, static_cast<uint16_t>(c.count));
		}
		// 2026-12-04：保页时按新 items.size() 钳制旧页，防止购买后条目增减导致越界空白页。
		if (keep_page)
		{
			const int16_t maxoff = static_cast<int16_t>(std::max<int32_t>(
				0, static_cast<int32_t>(items.size()) - MAX_ITEMS));
			list_offset = static_cast<int16_t>(std::clamp<int16_t>(old_offset, 0, maxoff));
		}
		sync_page_chrome();
	}

	// MinMS list_page_count:720-730 / sync_page_chrome:741-759 / change_list_page:760-780.
	int16_t UICashShop::list_page_count() const
	{
		return static_cast<int16_t>((items.size() + MAX_ITEMS - 1) / MAX_ITEMS);
	}

	void UICashShop::sync_page_chrome()
	{
		const int16_t pages = list_page_count();
		const int16_t cur = static_cast<int16_t>(list_offset / MAX_ITEMS);
		// 2026-11-30 对齐 083：可点数字条 "1|2|3|4|5"（无箭头、无 < > 括号）。
		// 最多当前页附近 5 页，填 page_hits 供 send_cursor 命中跳页。
		{
			std::string label;
			// 2026-12-04 纠错：GraphicsGL里 #b=蓝色(不是加粗!)、#e=加粗、#n=普通。
			// 前几轮误用#b导致页码被染蓝且"加粗"从未生效——改用#e/#n，颜色保持构造WHITE。
			label += "#n";
			const int16_t page_total = pages < 1 ? 1 : pages;
			int16_t from = static_cast<int16_t>(std::max<int16_t>(0, cur - 2));
			int16_t to = static_cast<int16_t>(std::min<int16_t>(page_total - 1, from + 4));
			from = static_cast<int16_t>(std::max<int16_t>(0, std::min<int16_t>(from, to - 4)));
			page_hit_count = 0;
			for (int16_t p = from; p <= to && page_hit_count < 8; p++)
			{
				if (page_hit_count > 0)
					label += "|";
				label += (p == cur ? "#e" : "#n") + std::to_string(p + 1);
				++page_hit_count;
			}
			page_label.change_text(label);
			// 2026-12-04：命中区按实际渲染宽度均分（原固定20px与字体advance不符→难点中）。
			if (page_hit_count > 0)
			{
				const int16_t cell_w = static_cast<int16_t>(page_label.width() / page_hit_count);
				for (int8_t k = 0; k < page_hit_count; ++k)
				{
					const int16_t page_no = static_cast<int16_t>(from + k);
					page_hits[k] = { page_no, static_cast<int16_t>(k * cell_w), cell_w };
				}
			}
		}
		if (auto it = buttons.find(Buttons::BtPagePrev); it != buttons.end() && it->second)
			it->second->set_state(cur <= 0 ? Button::State::DISABLED : Button::State::NORMAL);
		if (auto it = buttons.find(Buttons::BtPageNext); it != buttons.end() && it->second)
			it->second->set_state(pages <= 1 || cur >= pages - 1 ? Button::State::DISABLED : Button::State::NORMAL);
	}

	void UICashShop::change_list_page(int16_t delta)
	{
		const int16_t pages = list_page_count();
		int16_t cur = static_cast<int16_t>(list_offset / MAX_ITEMS);
		cur = static_cast<int16_t>(std::max<int16_t>(0, std::min<int16_t>(cur + delta, pages - 1)));
		const int16_t new_offset = static_cast<int16_t>(cur * MAX_ITEMS);
		if (new_offset == list_offset)
			return;
		list_offset = new_offset;
		update_items();
		sync_page_chrome();
		LOG(LOG_DEBUG, "UICashShop: page=" << (cur + 1) << "/" << pages);
	}

	void UICashShop::update_items()
	{
		for (size_t i = 0; i < MAX_ITEMS; i++)
		{
			int16_t index = i + list_offset;
			bool found_item = index < items.size();

			// 正确截图：购买/礼物钮仅对有效价目商品可点（MinMS purchase_blocked）。
			bool buyable = found_item && items[index].get_sn() > 0 && items[index].get_price() > 0;
			if (auto it = buttons.find(Buttons::BtBuy + static_cast<uint16_t>(i)); it != buttons.end() && it->second)
				it->second->set_active(buyable);
			if (auto it = buttons.find(Buttons::BtGift + static_cast<uint16_t>(i)); it != buttons.end() && it->second)
				it->second->set_active(buyable);
			// B 购物车钮与购买/礼物同启用条件，避免空卡也能点。
			if (auto it = buttons.find(Buttons::BtCart + static_cast<uint16_t>(i)); it != buttons.end() && it->second)
				it->second->set_active(buyable);

			std::string name = "";
			std::string price_text = "";
			std::string discount_text = "";
			std::string percent_text = "";

			if (found_item)
			{
				Item item = items[index];

				name = item.get_name();

				// 已购未取（CSInventory/CSLocker）栏：这些数据来自服务端权威
				// cash_inventory（0x4B/0x57/0x89/0x8D），没有商城售价（rebuild_items
				// 里 price=0），显示持有数量而非误导性的"0 点券"。本端 NX 的
				// CSLocker 只有 BtRebate、CSInventory 只有 BtEx* 扩栏按钮，没有
				// 专用格子贴图（UI.nx 实测），故复用 CSList 商品格渲染——这是有
				// 资源证据的最小实现，不臆造贴图、不碰 s9 包体。
				const bool locker_view = (menu_index == 8);
				if (locker_view)
				{
					// L locker 持有数走 locale 格式 cashshop.hold_count="x{}"，不再硬编码。
					price_text = Locale::format("cashshop.hold_count",
					                            std::to_string(item.count > 0 ? item.count : 1));
				}
				else
				{
					int32_t price = item.get_price();
					price_text = std::to_string(price);

					if (item.discount_price > 0 && price > 0)
					{
						discount_text = price_text;

						uint32_t discount = item.discount_price;
						price_text = std::to_string(discount);

						// C 折扣百分比：0.5 要显示 50% 而不是 substr(2,1) 截出的 5%。
						// 用 std::lround(percent*100) 四舍五入到整数百分比。
						float_t percent = static_cast<float_t>(discount) / static_cast<float_t>(price);
						percent_text = "(" + std::to_string(static_cast<int>(std::lround(percent * 100.0))) + "%)";
					}

					string_format::split_number(price_text);
					string_format::split_number(discount_text);

					price_text += " " + Locale::text("cashshop.currency");
					// 083 商城视频（083商城.mov 逐帧实测）：消耗类多件装显示
					// 「3,000 点券(11个)」，单件装只显示「300 点券」。Count 来自
					// Etc/Commodity.img（CashShopHandlers.cpp:165，缺省 1），这里按
					// count>1 追加数量后缀；装备/热卖（count=1）保持原样无尾巴。
					// 旧注释「无 count 括号尾巴」只依据 R_cashshop.png 的热卖装备页，
					// 与视频的消耗页冲突——以视频为准补齐。
					if (item.count > 1)
						price_text += Locale::format("cashshop.count_suffix",
						                             std::to_string(item.count));

					if (discount_text != "")
						discount_text += " " + Locale::text("cashshop.currency");
				}
			}

			item_name[i].change_text(name);
			item_price[i].change_text(price_text);
			item_discount[i].change_text(discount_text);
			item_percent[i].change_text(percent_text);

			string_format::format_with_ellipsis(item_name[i], 116);
		}
	}
	// ---- 二级分类（移植自 MinMS CommodityData + UICashShop）----
	static const int8_t SUB_COUNTS[9] = { 0, 2, 12, 3, 0, 7, 3, 0, 0 };
	static const char* const SUB_LABELS[9][12] =
	{
		{  },
		{ "\xe6\x96\xb0\xe5\x93\x81", "\xe6\xb4\xbb\xe5\x8a\xa8" },
		{ "\xe5\xb8\xbd\xe5\xad\x90", "\xe8\x84\xb8\xe9\xa5\xb0", "\xe7\x9c\xbc\xe9\xa5\xb0", "\xe9\x95\xbf\xe8\xa2\x8d", "\xe7\x83\xad\xe9\x94\x80", "\xe8\xa3\xa4\xe8\xa3\x99", "\xe9\x9e\x8b\xe5\xad\x90", "\xe6\x89\x8b\xe5\xa5\x97", "\xe6\xad\xa6\xe5\x99\xa8", "\xe6\x88\x92\xe6\x8c\x87", "\xe5\x8b\x8b\xe7\xab\xa0", "\xe6\x8a\xab\xe9\xa3\x8e" },
		{ "\xe5\x8d\xb7\xe8\xbd\xb4", "\xe9\x80\x9a\xe8\xae\xaf\xe7\x89\xa9\xe5\x93\x81", "\xe5\xa4\xa9\xe6\xb0\x94" },
		{  },
		{ "\xe7\xbe\x8e\xe5\xae\xb9\xe7\xbe\x8e\xe5\x8f\x91", "\xe4\xb8\xaa\xe4\xba\xba\xe5\x95\x86\xe5\xba\x97", "\xe6\xb8\xb8\xe6\x88\x8f", "\xe8\xa1\xa8\xe6\x83\x85", "\xe5\xa9\x9a\xe7\xa4\xbc", "\xe6\x95\x88\xe6\x9e\x9c", "\xe4\xba\xba\xe7\x89\xa9" },
		{ "\xe5\xae\xa0\xe7\x89\xa9", "\xe5\xae\xa0\xe7\x89\xa9\xe8\xa3\x85\xe5\xa4\x87", "\xe5\xae\xa0\xe7\x89\xa9\xe6\xb6\x88\xe8\x80\x97" },
		{  },
		{  },
	};

	// D 4 模式 tab（运行时绘制，零资源改动）：C++ 画 ColorBox + Text，
	// 选中态用不同底色。位置在预览井底 y≈214，避开 BtBuyAvatar(237)/Default(260)。
	void UICashShop::draw_mode_tabs() const
	{
		// 2026-11-30 对齐 083：参考端仅 3 按钮（购买试穿/我的现状/原型），
		// 无"热点推荐"。旧实现 4 个是自创；改为 3 个（显示 mode_labels[1..3]）。
		// 3 个按钮均分预览井宽 212（MODE_TAB_W 保持 53，起点与间距不变）。
		for (uint8_t slot = 0; slot < 3; slot++)
		{
			const uint8_t label_idx = slot + 1; // 跳过 mode_labels[0]=热点推荐
			const int16_t tx = static_cast<int16_t>(WND_CHAR_X + MODE_TAB_X + MODE_TAB_W * slot);
			// 选中 = 不透明黄底 + 黑字；未选 = 半透明白底 + 黄字。不是资源贴图而是运行时几何。
			ColorBox bg(MODE_TAB_W - 2, MODE_TAB_H,
				label_idx == mode_tab ? Color::Name::YELLOW : Color::Name::WHITE,
				label_idx == mode_tab ? 0.55f : 0.18f);
			bg.draw(DrawArgument(position + Point<int16_t>(tx, MODE_TAB_Y)));
			mode_labels[label_idx].draw(position + Point<int16_t>(
				static_cast<int16_t>(tx + MODE_TAB_W / 2),
				static_cast<int16_t>(MODE_TAB_Y + MODE_TAB_H / 2 - mode_labels[label_idx].height() / 2)));
		}
	}

	int8_t UICashShop::hit_mode_tab(Point<int16_t> cursor_relative) const
	{
		// 2026-11-30：3 按钮，命中返回 mode_labels 下标 1/2/3（跳过热点推荐 0）。
		const int16_t x = cursor_relative.x();
		const int16_t y = cursor_relative.y();
		if (y < WND_CHAR_Y + MODE_TAB_Y || y >= WND_CHAR_Y + MODE_TAB_Y + MODE_TAB_H)
			return -1;
		const int16_t left = static_cast<int16_t>(WND_CHAR_X + MODE_TAB_X);
		if (x < left || x >= left + MODE_TAB_W * 3)
			return -1;
		return static_cast<int8_t>((x - left) / MODE_TAB_W + 1);
	}

	// G tooltip：商城态用 SHOP 父类型（Tooltip::Parent 无 CASHSHOP 枚举）。
	// UI::show_item 落到 UIStateCashShop::show_item，装备号段自动走 EquipTooltip。
	void UICashShop::clear_tooltip_shop() const
	{
		UI::get().clear_tooltip(Tooltip::Parent::SHOP);
	}

	void UICashShop::show_item_at_plate(Point<int16_t> cursor_relative) const
	{
		for (size_t i = 0; i < MAX_ITEMS; i++)
		{
			const int16_t index = static_cast<int16_t>(i + list_offset);
			if (index < 0 || index >= static_cast<int16_t>(items.size()))
				continue;
			const int col = static_cast<int>(i % 2);
			const int row = static_cast<int>(i / 2);
			const int16_t plate_x = static_cast<int16_t>(WND_LIST_X + PLATE_DX * col);
			const int16_t plate_y = static_cast<int16_t>(WND_LIST_Y + 2 + PLATE_DY * row);
			Rectangle<int16_t> icon_hit(
				Point<int16_t>(plate_x, plate_y),
				Point<int16_t>(static_cast<int16_t>(plate_x + 78), static_cast<int16_t>(plate_y + PLATE_H)));
			if (!icon_hit.contains(cursor_relative))
				continue;
			UI::get().show_item(Tooltip::Parent::SHOP, items[static_cast<size_t>(index)].get_item_id());
			return;
		}
	}

	void UICashShop::show_best_tooltip(Point<int16_t> cursor_relative) const
	{
		for (uint8_t i = 0; i < BEST_ROWS; i++)
		{
			const int16_t bx = BEST_ITEM_X;
			const int16_t by = static_cast<int16_t>(BEST_ITEM_Y0 + BEST_ITEM_DY * i);
			Rectangle<int16_t> slot_hit(Point<int16_t>(bx, by),
			                            Point<int16_t>(static_cast<int16_t>(bx + BEST_ITEM_SLOT),
			                                           static_cast<int16_t>(by + BEST_ITEM_SLOT)));
			if (!slot_hit.contains(cursor_relative))
				continue;
			// 由榜单 SN 回查目录取 itemid（与 refresh_best_icons 同源口径）。
			const std::vector<int32_t>& best = UIStateCashShop::cash_best_sellers;
			if (i >= best.size())
				return;
			for (const CashCommodity& c : UIStateCashShop::cashshop_commodities)
			{
				if (c.sn == best[i] && c.itemid > 0)
				{
					UI::get().show_item(Tooltip::Parent::SHOP, c.itemid);
					return;
				}
			}
			return;
		}
	}

	// 2026-12-04 已购区滚动helper：可见项序号→inv下标（与原生GetLockerRect的index-6*scrollPos同源）。
int16_t UICashShop::purch_visible_inv_index(size_t visible_index) const
{
	const auto& inv = UIStateCashShop::cash_inventory;
	size_t shown = 0;
	for (size_t i = 0; i < inv.size(); ++i)
	{
		if (inv[i].itemid <= 0) continue;
		if (shown == visible_index) return static_cast<int16_t>(i);
		++shown;
	}
	return -1;
}
int16_t UICashShop::purch_visible_count() const
{
	const auto& inv = UIStateCashShop::cash_inventory;
	int16_t n = 0;
	for (const auto& e : inv) if (e.itemid > 0) ++n;
	return n;
}
void UICashShop::change_purch_page(int16_t delta_rows)
{
	const int16_t total = purch_visible_count();
	const int16_t perpage = static_cast<int16_t>(PURCH_ROWS * PURCH_COLS); // 12
	// 2026-12-06: maxoff按行(6)对齐，避免offset卡在非行对齐值致滑块回弹/滚不动。
	const int16_t maxoff = static_cast<int16_t>(std::max<int32_t>(0, total - perpage) / PURCH_COLS * PURCH_COLS);
	purch_offset = static_cast<int16_t>(std::clamp<int16_t>(
		static_cast<int16_t>(purch_offset + delta_rows * PURCH_COLS), 0, maxoff)); // 每行6格，对齐原生
}

void UICashShop::show_inventory_tooltip(Point<int16_t> cursor_relative) const
	{
		// 与 draw() 的两区渲染同源：已购 2×6 = inv[0..11]，背包 4×3 = inv[12..]。
		// 命中白格（31×31）即按该条目的 itemid 挂 tooltip（装备号段自动走 EquipTooltip）。
		const auto& inv = UIStateCashShop::cash_inventory;
		const int16_t cell = 31;
		// 已购道具区
		for (uint8_t slot = 0; slot < PURCH_ROWS * PURCH_COLS; slot++)
		{
			const int16_t idx = purch_visible_inv_index(static_cast<size_t>(purch_offset) + slot);
			if (idx < 0) break;
			const int16_t px = static_cast<int16_t>(PURCH_X0 + (slot % PURCH_COLS) * PURCH_DX);
			const int16_t py = static_cast<int16_t>(PURCH_Y0 + (slot / PURCH_COLS) * PURCH_DY);
			Rectangle<int16_t> hit(Point<int16_t>(px, py),
			                       Point<int16_t>(static_cast<int16_t>(px + cell),
			                                      static_cast<int16_t>(py + cell)));
			if (hit.contains(cursor_relative))
			{
				if (idx >= 0 && inv[static_cast<size_t>(idx)].itemid > 0)
					UI::get().show_item(Tooltip::Parent::SHOP, inv[static_cast<size_t>(idx)].itemid);
				return;
			}
		}
		// 2026-12-04 背包区 tooltip 同步 draw()：取角色真实 Inventory（不是 cash_inventory 后12项）。
		{
			static const InventoryType::Id TAB2TYPE[5] = {
				InventoryType::Id::EQUIP, InventoryType::Id::USE, InventoryType::Id::SETUP,
				InventoryType::Id::ETC, InventoryType::Id::CASH };
			const Inventory& pinv = Stage::get().get_player().get_inventory();
			const auto type = TAB2TYPE[backpack_tab < 5 ? backpack_tab : 0];
			const int16_t slotmax = pinv.get_slotmax(type);
			uint8_t shown = 0;
			// 2026-12-04：tooltip起点与draw/双击同偏移，修滚页后错位。
			for (int16_t slot = 1 + backpack_scroll_row * 4; slot <= slotmax && shown < BACKPACK_ROWS * BACKPACK_COLS; ++slot)
			{
				const int32_t itemid = pinv.get_item_id(type, slot);
				if (itemid <= 0) continue;
				const int16_t px = static_cast<int16_t>(BACKPACK_X0 + (shown % BACKPACK_COLS) * 35);
				const int16_t py = static_cast<int16_t>(BACKPACK_Y0 + (shown / BACKPACK_COLS) * 35);
				Rectangle<int16_t> hit(Point<int16_t>(px, py),
				                       Point<int16_t>(px + cell, py + cell));
				if (hit.contains(cursor_relative))
				{
					UI::get().show_item(Tooltip::Parent::SHOP, itemid);
					return;
				}
				++shown;
			}
		}
	}

	int8_t UICashShop::active_sub_count() const
	{
		return menu_index < 9 ? SUB_COUNTS[menu_index] : 0;
	}

	void UICashShop::draw_category_sub_tabs() const
	{
		const int8_t count = active_sub_count();
		if (count <= 0)
			return;
		// 2026-11-18：二级分类必须落在 CSTab/Tab/N 贴图下半部烘焙的彩色带上。
		// 贴图 @ (WND_TAB_X, WND_TAB_Y)=(272,17)，色带局部 y=42..65、宽 508。
		// 旧实现用 strip_x=WND_LIST_X=275/y=62/w=412 导致标签偏下、窄、脱背景。
		// 现与 MinMS 同口径：局部 y=42、h=24、w=508（贴图像素实测 + MinMS .h:213-222）。
		const int16_t strip_x = WND_TAB_X;
		const int16_t strip_w = SUB_STRIP_W;
		const int16_t strip_abs_y = WND_TAB_Y + SUB_ROW_Y; // 59 局部
		ColorBox select_bg(1, 1, Color::Name::WHITE, 0.18f);
		for (int8_t i = 0; i < count; ++i)
		{
			const int16_t sx = static_cast<int16_t>(strip_x + i * strip_w / count);
			const int16_t sw = static_cast<int16_t>(strip_x + (i + 1) * strip_w / count - sx);
			const bool selected = (i == category_sub);
			// 2026-12-03 真机对照参考端：二级分类"未选中=浅色字、选中=深色粗体+高亮底块"。
			// 未选中白字压深蓝烘焙带；选中态深色字+底块（深灰压深蓝看不清，故改此）。
			if (selected)
				select_bg.draw(DrawArgument(position + Point<int16_t>(sx, strip_abs_y),
				                            Point<int16_t>(sw, SUB_ROW_H)));
			Text label(Text::Font::A13B, Text::Alignment::CENTER,
			           selected ? Color::Name::BLACK : Color::Name::WHITE,
			           SUB_LABELS[menu_index][i]);
			// 2026-12-03：按"文字在有颜色背景矩形里垂直居中"原则，用墨迹API精确居中，
			// 不再用手抄的宋体行高 height()+3（字体切换后行高≠墨迹高导致偏高）。
			const int16_t ink_h = static_cast<int16_t>(label.height() - label.ink_offset());
			const int16_t ink_top = static_cast<int16_t>(strip_abs_y + (SUB_ROW_H - ink_h) / 2);
			const int16_t label_y = label.y_for_ink_top(ink_top);
			label.draw(position + Point<int16_t>(static_cast<int16_t>(sx + sw / 2), label_y));
		}
	}

	int8_t UICashShop::hit_category_sub_tab(Point<int16_t> cursor_relative) const
	{
		const int8_t count = active_sub_count();
		if (count <= 0)
			return -1;
		const int16_t strip_x = WND_TAB_X;
		const int16_t strip_w = SUB_STRIP_W;
		const int16_t strip_abs_y = WND_TAB_Y + SUB_ROW_Y;
		if (cursor_relative.y() < strip_abs_y - SUB_HIT_PAD_Y ||
		    cursor_relative.y() > strip_abs_y + SUB_ROW_H + SUB_HIT_PAD_Y)
			return -1;
		if (cursor_relative.x() < strip_x || cursor_relative.x() >= strip_x + strip_w)
			return -1;
		int8_t hit = static_cast<int8_t>((cursor_relative.x() - strip_x) * count / strip_w);
		if (hit < 0 || hit >= count)
			hit = static_cast<int8_t>(count - 1);
		return hit;
	}

	int8_t UICashShop::hit_bag_tab(Point<int16_t> cursor_relative) const
	{
		// 2026-11-30：横排命中（与 draw 一致）。
		const int16_t x = cursor_relative.x();
		const int16_t y = cursor_relative.y();
		if (y < BAG_TAB_Y0 || y >= BAG_TAB_Y0 + BAG_TAB_H)
			return -1;
		for (uint8_t t = 0; t < 5; t++)
		{
			const int16_t tx = static_cast<int16_t>(BAG_TAB_X + BAG_TAB_DX * t);
			if (x >= tx && x < tx + BAG_TAB_W)
				return static_cast<int8_t>(t);
		}
		return -1;
	}

	bool UICashShop::matches_sub(const CashCommodity& c) const
	{
		const int8_t sn_sub = static_cast<int8_t>((c.sn / 100000) % 100);
		if (menu_index != 2)
			return sn_sub == category_sub;
		// 装备（menu_index==2）：热销按 priority，其余先看 SN 子类
		// （Legacy 行 SN 无子类）再按 itemid/10000 设备类型回落。
		if (category_sub == 4)
			return c.priority >= 8;
		if (sn_sub == category_sub)
			return true;
		const int32_t type = c.itemid / 10000;
		if (type >= 180 && type <= 183)
			return false; // 宠物装备归宠物，不进装备子类
		switch (category_sub)
		{
		case 0:  return type == 100;                       // 帽子
		case 1:  return type == 101 || type == 103;        // 脸饰
		case 2:  return type == 102;                       // 眼饰
		case 3:  return type == 104 || type == 105;        // 长袍
		case 5:  return type == 106;                       // 裤裙
		case 6:  return type == 107;                       // 鞋子
		case 7:  return type == 108;                       // 手套
		case 8:  return type == 109 || (type >= 130 && type <= 170); // 武器
		case 9:  return type == 111;                       // 戒指
		case 10: return type == 114;                       // 勋章
		case 11: return type == 110;                       // 披风
		default: return true;
		}
	}

}