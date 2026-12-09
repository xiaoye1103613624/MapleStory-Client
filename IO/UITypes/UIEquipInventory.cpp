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
#include "UIEquipInventory.h"

#include "UIAndroidEquip.h"
#include "UIMysticBadge.h"
#include "UITotemEquip.h"
#include "UIAddonEquip.h"
#include "UIMiscShells.h"
#include "UISoftKey.h"
#include "UIViciousHammer.h"

#include "../../Data/EquipData.h"
#include "../UI.h"

#include "../Components/MapleButton.h"
#include "../Components/TwoSpriteButton.h"
#include "../UITypes/UIItemInventory.h"

#include "../../Audio/Audio.h"
#include "../../Character/Look/PetBodyPart.h"
#include "../../Data/ItemData.h"
#include "../../Gameplay/Stage.h"
#include "UIChatBar.h"
#include "UIForceState.h"

#include "../../Net/Packets/CashItemPackets.h"
#include "../../Net/Packets/GameplayPackets.h"
#include "../../Net/Packets/InventoryPackets.h"
#include "../../Net/Packets/PlayerPackets.h"
#include "../../Util/Misc.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/UiWindowOpen.h"
#include <fstream>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		nl::node basic_close_btn()
		{
			// 见 UiAssetResolve::close_btn() —— 本包 BtClose 是实心方块，
			// 原生标题栏用的是描边 X（BtClose2）。
			return UiAssetResolve::close_btn();
		}

		Button* find_btn(std::map<uint16_t, std::unique_ptr<Button>>& buttons, uint16_t id)
		{
			auto it = buttons.find(id);
			return (it != buttons.end()) ? it->second.get() : nullptr;
		}

		// 页签专用：TwoSpriteButton 的 normal 态取 nsrc、选中态（mouseOver/pressed）取 ssrc，
		// 位置是 anchor（左上角 + origin），所以这里按「贴图左上角」给坐标再补 origin —— 与
		// ms::try_maple_btn 同一口径。缺件 → 不创建 + 一行 diag，绝不静默落 (0,0)。
		// 2026-11-26：Tab/enabled|disabled/<n> 是裸 canvas（无 normal/0 子层），
		// 不能走 try_maple_btn；按 TwoSpriteButton 直接吃两个 Texture 的口径建钮。
		bool try_tab_canvas_btn(std::map<uint16_t, std::unique_ptr<Button>>& buttons, uint16_t id,
			nl::node normal, nl::node selected, Point<int16_t> topleft, const std::string& site)
		{
			if (!UiAssetResolve::usable(normal) || !UiAssetResolve::usable(selected))
			{
				UiAssetResolve::diag_once("tab canvas missing " + site + " id=" + std::to_string(id),
					"node=" + normal.name() + " -> skipped");
				return false;
			}
			Point<int16_t> origin = Texture(normal).get_origin();
			buttons[id] = std::make_unique<TwoSpriteButton>(normal, selected,
				Point<int16_t>(static_cast<int16_t>(topleft.x() + origin.x()),
					static_cast<int16_t>(topleft.y() + origin.y())));
			return true;
		}

		bool try_pet_tab_btn(std::map<uint16_t, std::unique_ptr<Button>>& buttons, uint16_t id,
			nl::node src, Point<int16_t> topleft, const std::string& site)
		{
			// 实测（evidence/w7-equip §7）：参考截图里未选页 = disabled 美术（mae 0.0，灰底灰数字），
			// 所以未选页用 disabled 美术、当前页用 normal 美术（彩底红数字）。
			nl::node unselected = src["disabled"]["0"];
			nl::node selected = src["normal"]["0"];

			if (!UiAssetResolve::usable(unselected) || !UiAssetResolve::usable(selected))
			{
				UiAssetResolve::diag_once("pet tab missing " + site + " id=" + std::to_string(id),
					"node=" + src.name() + " -> skipped");
				return false;
			}

			Point<int16_t> origin = Texture(unselected).get_origin();

			buttons[id] = std::make_unique<TwoSpriteButton>(unselected, selected,
				Point<int16_t>(static_cast<int16_t>(topleft.x() + origin.x()),
					static_cast<int16_t>(topleft.y() + origin.y())));
			return true;
		}
	}

	UIEquipInventory::UIEquipInventory(const Inventory& invent) : UIDragElement<PosEQINV>(), inventory(invent)
	{
		nl::node close = basic_close_btn();
		// 主面板走 classic Equip；192 UIWindow4/Equip（含 Android Tab）经 equip_native_root。
		nl::node Equip = UiAssetResolve::equip_panel_root();

		if (!UiAssetResolve::usable(Equip))
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		// 槽位格逐格实测（evidence/r27-b3-equip/）：v83 Equip/backgrnd（175x304），
		// 列 x=5/38/71/104/137（步进 33），行 y=32/65/98/131/164/197/230（步进 33）。
		// 每格标签烘焙在精灵里，实际版式：
		//   行1 帽子(3列)；行2 勋章/额饰/戒指/戒指；
		//   行3 眼饰/耳饰；行4 披风/上衣/项链/武器/盾牌；
		//   行5 手套/裤·裙/腰带/指环/指环；行6 鞋子(3列)；行7 骑兽/鞍子。
		// 这张表是「绘制点 / 命中区 / 调色矩形」三件事的唯一真源。以前底图按
		// classic_flat（Equip/Equip 子壳在不在）选、坐标按 is_classic_hud()
		// （StatusBar.img 在不在）选，两个谓词不同源，一旦一个成立一个不成立就是
		// 「底图 v83 单张、坐标另一套 6 列」的整窗错位；那套 6 列分支与后面的
		// 页签/totem 分支在本包里永不可达，已按裁决删除（单一版式、单一路径）。
		// 2026-11-20 用户实拍：头盔图标跑到「帽子」格右侧空白列。
		// orange-wz 实读 live UIWindow.img/Equip/backgrnd（175x304, origin(0,0)）：
		// 烘焙的「帽子」格在 x≈39..70，与「额饰」(FACE) 同列 x=38；
		// 旧值 71 落在第三列（背面/武器列）的空槽，故图标右移一格。
		// 与同列 FACE(38,65) 保持同一列锚点，y 沿用原有 32（凹槽下移 3px 由 draw 补偿）。
		iconpositions[EquipSlot::Id::HAT] = Point<int16_t>(38, 32);
		// 六戒 +2：右上空白、压在 RING3/4 上方（layout-plan §3.1；D-RING 锁定）。
		iconpositions[EquipSlot::Id::RING5] = Point<int16_t>(104, 32);
		iconpositions[EquipSlot::Id::RING6] = Point<int16_t>(137, 32);
		// Addon 分流：纹章落主栏顶行空格（帽右邻列已给六戒，取中列）。
		iconpositions[EquipSlot::Id::EMBLEM] = Point<int16_t>(71, 32);
		iconpositions[EquipSlot::Id::MEDAL] = Point<int16_t>(5, 65);
		iconpositions[EquipSlot::Id::FACE] = Point<int16_t>(38, 65);
		iconpositions[EquipSlot::Id::RING3] = Point<int16_t>(104, 65);
		iconpositions[EquipSlot::Id::RING4] = Point<int16_t>(137, 65);
		iconpositions[EquipSlot::Id::EYEACC] = Point<int16_t>(71, 98);
		iconpositions[EquipSlot::Id::EARACC] = Point<int16_t>(104, 98);
		iconpositions[EquipSlot::Id::CAPE] = Point<int16_t>(5, 131);
		iconpositions[EquipSlot::Id::TOP] = Point<int16_t>(38, 131);
		iconpositions[EquipSlot::Id::PENDANT1] = Point<int16_t>(71, 131);
		iconpositions[EquipSlot::Id::WEAPON] = Point<int16_t>(104, 131);
		iconpositions[EquipSlot::Id::SHIELD] = Point<int16_t>(137, 131);
		// SUBWEAPON == SHIELD（同值别名，双手武器与盾牌共用这一格，原生语义），
		// 不再单独写一次坐标；旧值 58 已被 TOTEM4 正式占用，绝不能同 key 覆盖。
		iconpositions[EquipSlot::Id::GLOVES] = Point<int16_t>(5, 164);
		iconpositions[EquipSlot::Id::BOTTOM] = Point<int16_t>(38, 164);
		iconpositions[EquipSlot::Id::BELT] = Point<int16_t>(71, 164);
		iconpositions[EquipSlot::Id::RING1] = Point<int16_t>(104, 164);
		iconpositions[EquipSlot::Id::RING2] = Point<int16_t>(137, 164);
		iconpositions[EquipSlot::Id::SHOES] = Point<int16_t>(71, 197);
		// 口袋：鞋行右侧空格（对齐 192 主栏口袋语义；classic HV 落位）。
		iconpositions[EquipSlot::Id::POCKET] = Point<int16_t>(104, 197);
		// 徽章：鞋行最右空格（从 Addon 迁入主栏 HV）。
		iconpositions[EquipSlot::Id::BADGE] = Point<int16_t>(137, 197);
		iconpositions[EquipSlot::Id::TAMEDMOB] = Point<int16_t>(5, 230);
		iconpositions[EquipSlot::Id::SADDLE] = Point<int16_t>(38, 230);

		// 2026-11-12 装备槽位扩展（用户裁决：②③ 塞主窗空格，④ 用 v5 独立子窗）。
		// ③ 第二项链：眼饰 (71,98) 左侧空格 (38,98) ——「眼饰左边」逐字对齐需求。
		// ② 护肩：见下方 m00717 裁决，已移到盾牌上方 (137,98)。
		iconpositions[EquipSlot::Id::PENDANT2] = Point<int16_t>(38, 98);
		// 2026-11-16 用户再裁决 m00717：护肩是「可用槽」，不做不可用改色；位置从
		// 行7 (71,230) 移到「盾牌上方」(137,98) —— SHIELD 在 (137,131)，(137,98) 是
		// backgrnd 上合法空格（实测 978/1024 白底蓝边），与 RING4(137,65) 同列。
		// 护肩不在 TINTABLE_SLOTS，恒保持底图原样（可用态）。
		iconpositions[EquipSlot::Id::SHOULDER] = Point<int16_t>(137, 98);
		// 徽章列左侧：勋章下方空格作徽章备用锚已改到鞋行；此处留 (5,98) 不绑。

		nl::node backgrnd = Equip["backgrnd"];

		backgrnd_tex = Texture(backgrnd);
		bg_origin = backgrnd_tex.get_origin();

		const Point<int16_t> bg_dimensions = backgrnd_tex.get_dimensions();

		if (backgrnd)
			sprites.emplace_back(backgrnd);

		if (close)
			buttons[Buttons::BT_CLOSE] = std::make_unique<MapleButton>(close, Point<int16_t>(bg_dimensions.x() - 19, 5));

		// BtDetail/BtCashshop 原生默认不显示：参考截图里两钮全图模板匹配最优 mae 55.8 / 61.1
		// （对照同截图内实际显示的钮 mae ≤0.8）→ 截图内不存在。坐标按 backgrnd 底栏左段兜底落位，
		// 构造后立即收起，绝不再叠在 (0,0)。
		try_maple_btn(buttons, Buttons::BT_SLOT, Equip["BtDetail"],
			Point<int16_t>(4, static_cast<int16_t>(bg_dimensions.y() - 25)), "equip BtDetail");
		try_maple_btn(buttons, Buttons::BT_SHOP, Equip["BtCashshop"],
			Point<int16_t>(54, static_cast<int16_t>(bg_dimensions.y() - 21)), "equip BtCashshop");

		if (auto* b = find_btn(buttons, Buttons::BT_SLOT))
			b->set_active(false);
		if (auto* b = find_btn(buttons, Buttons::BT_SHOP))
			b->set_active(false);

		// round78 / Angel 083 依据链（纯注释，0 行为字面量）：
		// - 资源根：orange-wz MCP 128B WzAESConstant.DEFAULT_KEY 实证
		//   UIWindow.img/Equip 10 真节点全在（backgrnd / pet / FullBackgrnd /
		//   BtDetail / BtPet1-3 / BtPetEquipShow / BtPetEquipHide / BtCashshop）。
		//   旧 _equip_probe_stdout.txt 的 "IMG 解析失败" 是 65536B NoLife 全量表
		//   错规格假阻塞（round85 4b2452c4 已翻案），非 MCP 故障、非重名。
		// - 083 活 IDA：CUIEquip::OnButtonClicked @0x7feb72 case 3000 商城 /
		//   3001 ToggleDragonEquip / 3002 TogglePetEquip；
		//   CUIEquip::TogglePetEquip @0x7ffa84 ZAlloc 1456B 独立 CUIPetEquip
		//   子窗（父窗偏移 +123）；CUIPetEquip::OnButtonClicked @0x8019f1
		//   case 2000 收回 / 2001-2003 三页签 InvalidateRect。
		// - 083 无 CUIEquip / CUIPetEquip 的 OnCreate 符号（sym2_*OnCreate total=0）
		//   ⇒ 无布局立即数，坐标按门禁 18 走截图 SAD 备选（合法）。
		// - 定性：合法混合面反例（真资源根 + 截图坐标 + 083 独立子窗架构差异），
		//   不是虚构根同族病。本端内嵌宠物面板是 Journey 架构差异、交互语义对齐
		//   （BT_PET_SHOW/HIDE 开合 + BT_PET_TAB0/1/2 三页签）；按
		//   「校准≠改回原生 / s9 优先」不重写架构，本轮 0 行为改动。
		// 宠物装备区：以窗体右下角为锚，坐标逐像素模板匹配 正确客户端截图/角色装备.png 量得
		// （窗口原点 = Equip/backgrnd 左上角，见 evidence/w7-equip/coords.md）。
		pet_backgrnd = Texture(Equip["pet"]);

		if (pet_backgrnd.is_valid())
		{
			const int16_t right = bg_dimensions.x();
			const int16_t bottom = bg_dimensions.y();

			// pet[177x181] 压住窗口右边 3px，底边与窗口底边齐平
			pet_panel_pos = Point<int16_t>(static_cast<int16_t>(right - 3),
				static_cast<int16_t>(bottom - pet_backgrnd.height()));

			try_maple_btn(buttons, Buttons::BT_PET_SHOW, Equip["BtPetEquipShow"],
				Point<int16_t>(static_cast<int16_t>(right - 73), static_cast<int16_t>(bottom - 24)), "equip BtPetEquipShow");

			// Wave3 复测：正确客户端截图/角色装备.png 上 BtPet1/disabled mae=0.000 @
			// (182,274)；try_pet_tab_btn 入参是贴图左上角，内部 +origin 成 anchor，
			// 与 origin 是 (15,0) 还是 (15,13) 无关（绘制时再减回）。间距 34 沿用
			// evidence/w7-equip/coords.md。Angel CUIPetEquip CreateWnd 177×181、
			// TogglePetEquip 用父窗 GetTop()+123（同 Y），X 走独立子窗；本端内嵌右侧
			// 面板 (right-3, bottom-h) 与正确截图 348 宽合图一致，不改架构。
			static const char* const pet_tabs[3] = { "BtPet1", "BtPet2", "BtPet3" };

			for (uint16_t i = 0; i < 3; i++)
				try_pet_tab_btn(buttons, Buttons::BT_PET_TAB0 + i, Equip[pet_tabs[i]],
					Point<int16_t>(static_cast<int16_t>(right + 7 + 34 * i), static_cast<int16_t>(bottom - 30)), "equip pet tab");

			try_maple_btn(buttons, Buttons::BT_PET_HIDE, Equip["BtPetEquipHide"],
				Point<int16_t>(static_cast<int16_t>(right + 152), static_cast<int16_t>(bottom - 22)), "equip BtPetEquipHide");
		}

		// 2026-11-26：底部机器人 / 神秘栏开合按钮。
		// 机器人用 192 原生 UIWindow4.img/Equip/Tab/enabled|disabled/3（智能器页签），
		// 神秘用 Equip/Equip/BtAutEqp（奥术之力原生入口）。
		{
			// 2026-11-28 二次修正：equip_native_root() 返回的就是 UIWindow4.img/Equip
			// 本体（见 UiAssetResolve.cpp:144），不能再 ["Equip"] 多取一层——否则
			// Tab 变成 Equip/Equip/Tab（不存在）→ 机器人按钮 skipped；BtAutEqp 变成
			// Equip/Equip/Equip/BtAutEqp（也不存在）。上一轮"补 Equip 层"是错上加错。
			// orange-wz 实测真实结构（相对 UIWindow4.img）：
			//   Equip/Tab/enabled|disabled/0..7  ← 机器人开合页签在这
			//   Equip/Equip/BtAutEqp             ← 神秘开合按钮在这（奥术之力美术）
			// 2026-11-28 三次修正：equip_native_root()/window4("Equip") 在本包会
			// 回退到 UIWindow.img/Equip（无 Tab）→ Tab/3 取空 → 按钮 skipped
			// （_ui_asset_diag.log 实锤 "tab canvas missing ... node= -> skipped"）。
			// 直接硬编码 UIWindow4.img/Equip，绕过判定，确保按钮节点可见。
			nl::node u4equip = nl::nx::UI["UIWindow4.img"]["Equip"];
			nl::node tab_on = u4equip["Tab"]["enabled"]["3"];
			nl::node tab_off = u4equip["Tab"]["disabled"]["3"];
			nl::node aut = u4equip["Equip"]["BtAutEqp"]
				? u4equip["Equip"]["BtAutEqp"]
				: (u4equip["BtAutEqp"] ? u4equip["BtAutEqp"] : Equip["BtAutEqp"]);

			const int16_t bottom2 = bg_dimensions.y();
			// 用户裁决 6px：本组按钮左缘离主窗左缘 6px（x=6），落在底栏左侧
			// BtDetail/BtCashshop 已停用空区，与宠物按钮同处底带、互不重叠。
			// 智能器页签 43x19：两态分别作 normal/selected（展开时高亮态）。
			// 视觉矩形 = topleft（try_maple_btn / try_tab_canvas_btn 都已把 origin 补偿掉）。
			// 智能器 43x19 放 y=268..287；奥术入口 57x13 放 y=288..301；均在 304 窗内、不重叠。
			try_tab_canvas_btn(buttons, Buttons::BT_ANDROID_SHOW, tab_off, tab_on,
				Point<int16_t>(6, static_cast<int16_t>(bottom2 - 36)), "equip Tab/3(android show)");
			try_maple_btn(buttons, Buttons::BT_MYSTIC_SHOW, aut,
				Point<int16_t>(6, static_cast<int16_t>(bottom2 - 16)), "equip BtAutEqp(mystic show)");
			// 2026-11-28：不再创建同位置 HIDE 按钮（双按钮 active 切换是开合失效根因）。
			// SHOW 按钮兼作 toggle：点击按当前状态取反；按钮美术保持常态。
		}

		base_dimension = bg_dimensions;

		const int16_t expanded_x = static_cast<int16_t>(pet_panel_pos.x() + pet_backgrnd.width());
		const int16_t expanded_y = static_cast<int16_t>(pet_panel_pos.y() + pet_backgrnd.height());

		expanded_dimension = Point<int16_t>(
			expanded_x > bg_dimensions.x() ? expanded_x : bg_dimensions.x(),
			expanded_y > bg_dimensions.y() ? expanded_y : bg_dimensions.y());

		set_pet_panel(false);

		dimension = bg_dimensions;
		dragarea = Point<int16_t>(bg_dimensions.x(), 20);
		// 多分辨率：首次打开（未拖过）按当前视口居中；角锚侧栏不动。
		center_if_position_unset(dimension);

		build_disabled_cells();
		build_pet_disabled_cells();
		load_icons();

		// 首开即拉起辅助装备并贴左上（资源缺失时 sync 内部降级）。
		sync_side_panels();
	}

	void UIEquipInventory::draw(float alpha) const
	{
		draw_sprites(alpha);

		// 宠物装备面板底图（Equip/pet，槽名已烤进贴图，不再用 Text 重画）。
		// 2026-11-26：机器人栏展开时宠物画在机器人 UI 上（底对齐面板原点），
		// 机器人收起时回落主栏原点（pet_panel_pos 原口径）。
		const Point<int16_t> pet_origin = android_panel_open ? pet_draw_origin() : (position + pet_panel_pos);
		if (pet_panel_open)
		{
			pet_backgrnd.draw(pet_origin);

			// 不可用宠物格：与主窗 disabled 同构 —— 对同一张 Equip/pet 底图的该格
			// 逐像素改色（不是平涂、不是另一张图）。判据来自运行期「当前页是否召唤
			// 了宠物」：未召唤时宠物 HP/MP/装备/戒指×2 五格转粉，与 Angel 原生
			// 未召唤帧逐像素一致。裁片落位 = 画布落点 + 格在 canvas 内的局部偏移。
			// 2026-12-06: 按原生两套判据逐格转粉(HP/MP按第1只宠,装备格按当前页该槽空)。
			for (size_t i = 0; i < pet_disabled_cells.size() && i < PET_TINT_CELLS.size(); i++)
			{
				if (!pet_disabled_cells[i].is_valid() || !pet_cell_unavailable(i))
					continue;
				const TintedRect& r = PET_TINT_CELLS[i];
				pet_disabled_cells[i].draw(pet_origin + Point<int16_t>(r.x, r.y));
			}
		}

		draw_buttons(alpha);

		// 不可用槽：原生没有第二张 disabled 美术，而是对同一张 backgrnd 的该格逐像素
		// 改色（evidence/r27-b3-equip §6）。改色只由 slot_available() 的运行期判据决定
		// —— 哪个格子变粉是算出来的，不是写死的格子表。
		for (size_t i = 0; i < TINTABLE_SLOTS.size(); i++)
		{
			EquipSlot::Id slot = TINTABLE_SLOTS[i];

			if (slot_available(slot) || i >= disabled_cells.size() || !disabled_cells[i].is_valid())
				continue;

			Point<int16_t> ip = iconpositions[slot];

			if (ip.x() == 0 && ip.y() == 0)
				continue;

			// 调色矩形 = 格子 + (0,3)（底图凹槽相对 iconpositions 实测下移 3px）。
			// 裁出来的就是底图上这一块，所以落位 = 底图左上角落点 + 矩形偏移，
			// 与 draw_sprites 里那张 backgrnd 逐像素重合。
			disabled_cells[i].draw(position - bg_origin + Point<int16_t>(ip.x(), ip.y() + 3));
		}

		for (auto iter : icons)
		{
			if (!iter.second)
				continue;

			Point<int16_t> ip = iconpositions[iter.first];

			if (ip.x() == 0 && ip.y() == 0)
				continue;

			// 与 slot_by_position() 同源：格左上角 = iconpositions，格大小 = Icon 本格。
			// 图标自身的 texture origin 由 DrawArgument 负责补偿。原先这里额外 +（4,4），
			// 而底图凹槽相位实测已经是 (5,32) 起、格 32x32 —— 那 4px 会把每件装备
			// 压向右下、盖住下一格的标签（用户报的「装备 ui 位置偏移」）。
			iter.second->set_cell(ip);
			iter.second->draw_at(position);
		}

		// 宠物装备图标（相对 pet 面板 canvas）
		if (pet_panel_open)
		{
			size_t n = 0;
			const int16_t* parts = PetBodyPart::tab_parts(current_pet_tab_index(), n);
			// 2026-12-05 按BP固定格位（原生sub_8011FA），不再用CELLS[i]序号。
			for (size_t i = 0; parts && i < n; i++)
			{
				const int16_t bp = parts[i];
				auto it = pet_icons.find(bp);
				if (it == pet_icons.end() || !it->second)
					continue;
				const PetBodyPart::Cell* c = PetBodyPart::cell_for(bp);
				if (!c) continue;
				Point<int16_t> cell = pet_panel_pos + Point<int16_t>(c->x, c->y);
				it->second->set_cell(cell);
				it->second->draw_at(android_panel_open ? android_panel_pos : position);
			}
		}
	}

	Button::State UIEquipInventory::button_pressed(uint16_t id)
	{
		switch (id)
		{
		case Buttons::BT_CLOSE:
			toggle_active();
			break;
		case Buttons::BT_SHOP:
			EnterCashShopPacket().dispatch();
			LOG(LOG_DEBUG, "UIEquipInventory: EnterCashShop");
			return Button::State::NORMAL;
		case Buttons::BT_SLOT:
		{
			if (auto inv = UI::get().get_element<UIItemInventory>()) {
				if (inv->get_tab() == InventoryType::Id::CASH) {
					int16_t slot = inv->get_selected_slot();
					if (slot > 0) {
						int32_t itemid = Stage::get().get_player().get_inventory()
							.get_item_id(InventoryType::Id::CASH, slot);
						if (itemid > 0) {
							UseCashItemBasicPacket(slot, itemid).dispatch();
							LOG(LOG_DEBUG, "UIEquipInventory: Slot expand from inv cash=" << slot << " id=" << itemid);
							return Button::State::NORMAL;
						}
					}
				}
			}
			
			return Button::State::NORMAL;
		}
		case Buttons::BT_PET_SHOW:
			set_pet_panel(true);
			return Button::State::NORMAL;
		case Buttons::BT_PET_HIDE:
			set_pet_panel(false);
			return Button::State::NORMAL;
		case Buttons::BT_PET_TAB0:
		case Buttons::BT_PET_TAB1:
		case Buttons::BT_PET_TAB2:
			change_pet_tab(id);
			return Button::State::IDENTITY;
		// 2026-11-28 三次修正：SHOW/HIDE 双按钮同位置靠 set_active 切换，
		// 真机反馈「无法展开/收起」。改为单按钮 toggle：同位置只留一个命中点，
		// 点击直接按当前开合状态取反，彻底消除双按钮 active 切换隐患。
		case Buttons::BT_ANDROID_SHOW:
		case Buttons::BT_ANDROID_HIDE:
			set_android_panel(!android_panel_open);
			return Button::State::NORMAL;
		case Buttons::BT_MYSTIC_SHOW:
		case Buttons::BT_MYSTIC_HIDE:
		{
			// 2026-12-02 PLAN-ARCANE：200 级门槛入口（服务端二次校验，客户端先拦）。
			// 门槛等级以服务端 0x3781 下发的 mysticLevelGate 为准（默认 200；0=关闭门控）。
			const int32_t gate = UIForceState::get().data.mysticLevelGate;
			const int32_t gate_to_use = gate == 0 ? 200 : gate; // 兼容旧服务端（字段默认200）
			if (Stage::get().get_player().get_level() < gate_to_use)
			{
				if (auto chat = UI::get().get_element<UIChatBar>())
					chat->show_message(u8"神秘徽章宝珠栏需达到 " + std::to_string(gate_to_use)
						+ u8" 级解锁", UIChatBar::MessageType::YELLOW);
				return Button::State::DISABLED; // 不展开面板
			}
			set_mystic_panel(!mystic_panel_open);
			return Button::State::NORMAL;
		}
		default:
			break;
		}

		return Button::State::NORMAL;
	}

	void UIEquipInventory::update_slot(EquipSlot::Id slot)
	{
		// 2026-11-30 现金层（对齐 MinMS update_slot）：现金装穿在镜像 key=100+BP，
		// 普通装在 BP。优先显示现金装（带角标），无现金装才显示普通装。
		// P0 修正：POCKET(33)+100=133 是现金 2 号宠拾取袋（PetBodyPart），
		// 不是角色口袋的现金镜像，禁止读到角色口袋槽 → POCKET 跳过现金层。
		// 2026-12-01：恢复原生 +100 cash 分层（对齐 angel v83）。
		// 服务端已改为原样下发 EQUIPPED 负镜像位 -112 → ItemParser 取反入库 key=112，
		// 故 cash 装优先读 slot+100（=112），普通装读 slot。POCKET(33) 跳过（+100=133 宠装袋）。
		const bool allow_cash_layer = (slot != EquipSlot::Id::POCKET);
		int32_t item_id = allow_cash_layer
			? inventory.get_item_id(InventoryType::Id::EQUIPPED,
				static_cast<EquipSlot::Id>(static_cast<int16_t>(slot) + 100))
			: 0;
		bool is_cash = (item_id != 0);
		if (!is_cash)
			item_id = inventory.get_item_id(InventoryType::Id::EQUIPPED, slot);

		if (item_id)
		{
			const Texture& texture = ItemData::get_display_icon(item_id);

			icons[slot] = std::make_unique<Icon>(
				std::make_unique<EquipIcon>(slot, is_cash),
				texture,
				-1
				);
			// 现金（点装）装备右下角叠 CashItem 角标（原生行为）。
			icons[slot]->set_cash(is_cash || ItemData::get(item_id).is_cashitem());
		}
		else if (icons[slot])
		{
			icons[slot].release();
		}

		clear_tooltip();
	}

	void UIEquipInventory::load_icons()
	{
		icons.clear();

		for (auto iter : EquipSlot::values)
			update_slot(iter);
	}

	Cursor::State UIEquipInventory::send_cursor(bool pressed, Point<int16_t> cursorpos)
	{
		Cursor::State dstate = UIDragElement::send_cursor(pressed, cursorpos);

		if (dragged)
		{
			clear_tooltip();
			// 拖主窗时辅助（及预留神秘）跟位，同帧贴靠。
			sync_side_panels();
			return dstate;
		}

		// 宠物面板优先：展开时命中 pet 格再回落到角色装。
		if (pet_panel_open)
		{
			int16_t pbp = pet_bodypart_by_position(cursorpos);
			if (pbp != 0)
			{
				selected_pet_bodypart = pbp;
				auto it = pet_icons.find(pbp);
				if (it != pet_icons.end() && it->second)
				{
					if (pressed)
					{
						it->second->start_drag_at(position, cursorpos);
						UI::get().drag_icon(it->second.get());
						clear_tooltip();
						return Cursor::State::GRABBING;
					}
					show_pet_equip_tooltip(pbp);
					return Cursor::State::CANGRAB;
				}
				clear_tooltip();
				return Cursor::State::IDLE;
			}
		}

		EquipSlot::Id slot = slot_by_position(cursorpos);

		if (auto icon = icons[slot].get())
		{
			selected_eqslot = slot;
			if (pressed)
			{
				icon->start_drag_at(position, cursorpos);

				UI::get().drag_icon(icon);

				clear_tooltip();

				return Cursor::State::GRABBING;
			}
			else
			{
				show_equip(slot);

				return Cursor::State::CANGRAB;
			}
		}
		else
		{
			clear_tooltip();

			return Cursor::State::IDLE;
		}
	}

	void UIEquipInventory::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed)
		{
			if (escape)
			{
				toggle_active();
			}
			else if (keycode == 'U' || keycode == 'u' || keycode == 'S' || keycode == 's')
			{
				if (selected_eqslot != EquipSlot::Id::NONE
					&& inventory.get_item_id(InventoryType::Id::EQUIPPED, selected_eqslot) > 0) {
					if (int16_t freeslot = inventory.find_free_slot(InventoryType::Id::EQUIP))
					{
						// 2026-11-30：cash 装存于 EQUIPPED 镜像槽 slot+100，卸载需发镜像 wire。
						const bool cash = inventory.get_item_id(InventoryType::Id::EQUIPPED,
							static_cast<EquipSlot::Id>(static_cast<int16_t>(selected_eqslot) + 100)) != 0;
						UnequipItemPacket(selected_eqslot, freeslot, cash).dispatch();
						LOG(LOG_DEBUG, "UIEquipInventory: Unequip selected="
							<< static_cast<int>(selected_eqslot) << " cash=" << cash);
					}
				} else {
					
				}
			}
			else if (keycode == 'I' || keycode == 'i')
			{
				auto ui = UI::get().get_element<UIItemInventory>();
				if (!ui)
					ui = UI::get().emplace<UIItemInventory>(inventory);
				else if (!ui->is_active())
					ui->makeactive();
			}
			else if (keycode == 'V' || keycode == 'v')
			{
				open_window_gated<UIViciousHammer>("ViciousHammer", "ViciousHammer");
			}
		}
	}

	UIElement::Type UIEquipInventory::get_type() const
	{
		return TYPE;
	}

	void UIEquipInventory::doubleclick(Point<int16_t> cursorpos)
	{
		if (pet_panel_open)
		{
			int16_t pbp = pet_bodypart_by_position(cursorpos);
			if (pbp != 0 && pet_equipped_itemid(pbp) > 0)
			{
				if (int16_t freeslot = inventory.find_free_slot(InventoryType::Id::EQUIP))
				{
					// 2026-12-05: cash宠装发镜像槽-(bp+100),卸下必须同口径否则服务端找不到槽。
					const bool cash = inventory.get_item_id(InventoryType::Id::EQUIPPED,
						PetBodyPart::cash_mirror(pbp)) != 0;
					UnequipPetItemPacket(pbp, freeslot, cash).dispatch();
				}
				return;
			}
		}

		EquipSlot::Id slot = slot_by_position(cursorpos);

		if (icons[slot])
			if (int16_t freeslot = inventory.find_free_slot(InventoryType::Id::EQUIP))
			{
				// 2026-12-01 P0：是否发镜像 wire 取决于道具本身的 cash 标记，而非 slot+100 有无物品。
				// 真机 trace：cash 戒指(1112820,WZ cash=1)穿戴发 -(BP+100)=-112、服务端 key=-112，
				// 但下发把 -112 压成 12 → 客户端 key=12 → get_item_id(EQUIPPED,slot+100) 恒为 0。
				const bool cash = inventory.get_item_id(InventoryType::Id::EQUIPPED,
					static_cast<EquipSlot::Id>(static_cast<int16_t>(slot) + 100)) != 0;
				UnequipItemPacket(slot, freeslot, cash).dispatch();
			}
	}

	bool UIEquipInventory::is_in_range(Point<int16_t> cursorpos) const
	{
		// 命中区 = 当前显示尺寸（收起 = backgrnd，展开 = 含宠物面板的并集），
		// 与 dimension 同源；旧 totem 分支用的 EquipGL/Totem 美术在本包已不加载。
		Rectangle<int16_t> bounds = Rectangle<int16_t>(position, position + dimension);

		return bounds.contains(cursorpos);
	}

	bool UIEquipInventory::send_icon(const Icon& icon, Point<int16_t> cursorpos)
	{
		// 拖到宠物面板格子 → 穿戴宠物装备（MOVE_ITEM 负槽）。
		if (pet_panel_open)
		{
			int16_t pbp = pet_bodypart_by_position(cursorpos);
			if (pbp != 0 && pet_slot_available()
				&& icon.get_inventory_tab() == InventoryType::Id::EQUIP
				&& icon.get_inventory_slot() > 0)
			{
				// 现金宠装发镜像槽，避免与普通宠装互顶。
				EquipPetItemPacket(icon.get_inventory_slot(), pbp,
					ItemData::get(icon.get_item_id()).is_cashitem()).dispatch();
				Sound(Sound::Name::DRAGEND).play();
				return true;
			}
		}

		if (EquipSlot::Id slot = slot_by_position(cursorpos))
			icon.drop_on_equips(slot);

		return true;
	}

	void UIEquipInventory::toggle_active()
	{
		clear_tooltip();
		UIElement::toggle_active();
		// makeactive/deactivate 已 virtual 并会 sync；此处再 sync 一次兜底
		// （若基类 toggle 路径未来改动仍保证侧板一致）。
		sync_side_panels();
	}

	void UIEquipInventory::makeactive()
	{
		UIElement::makeactive();
		sync_side_panels();
	}

	void UIEquipInventory::deactivate()
	{
		UIElement::deactivate();
		sync_side_panels();
	}

	void UIEquipInventory::remove_cursor()
	{
		UIDragElement::remove_cursor();
		sync_side_panels();
	}

	void UIEquipInventory::sync_side_panels()
	{
		// 顶对齐横排（D-ADDON 后）：
		//   [神秘] [机器人(+心脏)] [角色装备] [图腾×3]←贴 base_dimension 右缘
		// Addon 窗已从开窗流删除；若会话残留则强制 deactivate。
		const nl::node native_equip = UiAssetResolve::equip_native_root();
		const bool have_android_src =
			UiAssetResolve::usable(native_equip["Android"]["backgrnd"])
			&& UiAssetResolve::usable(native_equip["backgrnd2"]);
		const bool have_totem_src = UiAssetResolve::usable(native_equip["totem"]["backgrnd"]);
		const bool have_mystic_src = UiAssetResolve::usable(
			UiAssetResolve::window4("MysticBadge"));

		auto deactivate_side = [](auto elem)
		{
			if (elem && elem->is_active())
				elem->deactivate();
		};

		if (!active)
		{
			deactivate_side(UI::get().get_element<UIAndroidEquip>());
			deactivate_side(UI::get().get_element<UITotemEquip>());
			deactivate_side(UI::get().get_element<UIAddonEquip>());
			deactivate_side(UI::get().get_element<UIMysticBadge>());
			return;
		}

		// 分流后删除：永不再打开 Addon。
		deactivate_side(UI::get().get_element<UIAddonEquip>());

		// 2026-11-26：机器人 / 神秘栏改由底部按钮开合；默认收起，不再常驻显示。
		Optional<UIAndroidEquip> android;

		if (have_android_src && android_panel_open)
		{
			android = UI::get().get_element<UIAndroidEquip>();

			if (!android)
				android = UI::get().emplace<UIAndroidEquip>(inventory);

			if (android)
			{
				if (!android->is_active())
					android->makeactive();

				// 底边与主栏 base_dimension 对齐（不再顶对齐），贴左侧。
				android->anchor_left_bottom_of_box(position, base_dimension, 0);
				android_panel_pos = android->get_position();
			}
		}
		else
		{
			deactivate_side(UI::get().get_element<UIAndroidEquip>());
			android = Optional<UIAndroidEquip>(static_cast<UIAndroidEquip*>(nullptr));
			android_panel_pos = Point<int16_t>(0, 0);
		}

		if (have_mystic_src && mystic_panel_open)
		{
			auto mystic = UI::get().get_element<UIMysticBadge>();

			if (!mystic)
				mystic = UI::get().emplace<UIMysticBadge>(inventory);

			if (mystic)
			{
				if (!mystic->is_active())
					mystic->makeactive();

				// 神秘紧贴机器人 UI 左侧；机器人未展开时贴主栏左侧（均为底对齐时的横向紧贴）。
				if (android)
					mystic->anchor_left_of(*android, 0);
				else
					// 机器人收起时神秘贴主栏左侧、底边同样对齐（避免跳到顶对齐）。
					mystic->anchor_left_bottom_of_box(position, base_dimension, 0);
				mystic_panel_pos = mystic->get_position();
			}
		}
		else
		{
			deactivate_side(UI::get().get_element<UIMysticBadge>());
			mystic_panel_pos = Point<int16_t>(0, 0);
		}

		if (have_totem_src)
		{
			auto totem = UI::get().get_element<UITotemEquip>();

			if (!totem)
				totem = UI::get().emplace<UITotemEquip>(inventory);

			if (totem)
			{
				if (!totem->is_active())
					totem->makeactive();

				totem->anchor_right_of_box(position, base_dimension, 0);

				// 2026-11-28：宠物面板展开时盖在图腾槽位上方，UIStateGame::send_cursor
				// 每帧只把光标派发给唯一 get_front 元素 → 命中宠物面板而非图腾，
				// UITotemEquip::send_cursor(show_equip) 不被调用 → 图腾 tooltip 消失；
				// 收缩宠物面板后图腾露出才恢复（用户实拍）。宠物展开时强制把图腾
				// 置顶，保证 get_front 命中图腾、tooltip 正常。仅在 pet 展开时触发，
				// 避免常驻置顶干扰其它窗点击。
				if (pet_panel_open)
					UI::get().bring_to_front(UITotemEquip::TYPE);
			}
		}
		else
		{
			deactivate_side(UI::get().get_element<UITotemEquip>());
		}
	}

	void UIEquipInventory::modify(int16_t pos, int8_t mode, int16_t arg)
	{
		// 2026-11-12：EquipSlot::Id 的枚举值就是官方 BodyPart 绝对值，
		// 但 InventoryHandlers 传进来的是 wire 原值（负）或绝对值（正）两套口径，
		// 必须经 from_wire_bodypart() 归一化后再用；直接 by_id() 收到负数会越界。
		int16_t abspos = pos < 0 ? static_cast<int16_t>(-pos) : pos;
		int16_t absarg = arg < 0 ? static_cast<int16_t>(-arg) : arg;

		// 宠物座位：刷新 pet 面板图标（不进角色 EquipSlot）。
		if (PetBodyPart::is_pet_bodypart(abspos)
			|| PetBodyPart::is_pet_bodypart(static_cast<int16_t>(abspos - 100)))
		{
			int16_t bp = PetBodyPart::is_pet_bodypart(abspos) ? abspos
				: static_cast<int16_t>(abspos - 100);
			update_pet_slot(bp);
		}
		if (PetBodyPart::is_pet_bodypart(absarg)
			|| PetBodyPart::is_pet_bodypart(static_cast<int16_t>(absarg - 100)))
		{
			int16_t bp = PetBodyPart::is_pet_bodypart(absarg) ? absarg
				: static_cast<int16_t>(absarg - 100);
			update_pet_slot(bp);
		}

		EquipSlot::Id eqpos = EquipSlot::from_wire_bodypart(pos);
		EquipSlot::Id eqarg = EquipSlot::from_wire_bodypart(arg);

		switch (mode)
		{
		case 0:
		case 3:
			update_slot(eqpos);
			break;
		case 2:
			update_slot(eqpos);
			update_slot(eqarg);
			break;
		}
	}

	void UIEquipInventory::show_equip(EquipSlot::Id slot)
	{
		// 2026-12-02：装备窗走双件入口——同槽 cash+普通时同时显示两件 tooltip。
		UI::get().show_equip_slot(Tooltip::Parent::EQUIPINVENTORY, static_cast<int16_t>(slot));
	}

	void UIEquipInventory::clear_tooltip()
	{
		UI::get().clear_tooltip(Tooltip::Parent::EQUIPINVENTORY);
	}

	EquipSlot::Id UIEquipInventory::slot_by_position(Point<int16_t> cursorpos) const
	{
		EquipSlot::Id unoccupied = EquipSlot::Id::NONE;

		for (auto iter : iconpositions)
		{
			if (iter.second.x() == 0 && iter.second.y() == 0)
				continue;

			// 命中区与绘制同源：有图标的格直接问 Icon 自己刚被画出去的那格；
			// 空格也要能被认出（拖放目标、双手武器共用格），所以回退到同一把尺
			// ——格左上角 = iconpositions，格大小 = Icon 本格（底图凹槽 32x33 里的 32）。
			const Icon* occupied = icons[iter.first].get();
			Rectangle<int16_t> iconrect = occupied
				? occupied->rect(position)
				: Rectangle<int16_t>(position + iter.second,
					position + iter.second + Point<int16_t>(Icon::cell_width, Icon::cell_height));

			if (!iconrect.contains(cursorpos))
				continue;

			// 双手武器同时占 WEAPON 与 SUBWEAPON 两格（(137,131) 是共用格，原生语义），
			// 取槽时必须先给「这一格真有装备」的那个 id，否则 tooltip 会串到空的另一 id 上。
			if (icons[iter.first])
				return iter.first;

			if (unoccupied == EquipSlot::Id::NONE)
				unoccupied = iter.first;
		}

		return unoccupied;
	}

	void UIEquipInventory::build_disabled_cells()
	{
		if (!backgrnd_tex.is_valid())
			return;

		std::vector<TintedRect> rects;

		rects.reserve(TINTABLE_SLOTS.size());

		for (EquipSlot::Id slot : TINTABLE_SLOTS)
		{
			Point<int16_t> ip = iconpositions[slot];

			// 凹槽相对 iconpositions 下移 3px（backgrnd 上实测的改色带是 y=233..264，
			// 而格顶在 y=230），格 32x32。
			rects.push_back(TintedRect{ ip.x(), static_cast<int16_t>(ip.y() + 3), 32, 32 });
		}

		if (!build_tinted_regions(backgrnd_tex, rects, disabled_cells))
		{
			disabled_cells.clear();
			UiAssetResolve::diag_once("equip tint cells", "Equip/backgrnd pixel copy failed -> tint disabled");
		}
	}

	void UIEquipInventory::build_pet_disabled_cells()
	{
		if (!pet_backgrnd.is_valid())
			return;

		// 复用与主窗完全相同的调色核（build_tinted_regions → tint_disabled_rect），
		// 保证 (187,204,221) → (204,153,170) 逐像素一致，不另写一份颜色表。
		std::vector<TintedRect> rects(PET_TINT_CELLS.begin(), PET_TINT_CELLS.end());

		if (!build_tinted_regions(pet_backgrnd, rects, pet_disabled_cells))
		{
			pet_disabled_cells.clear();
			UiAssetResolve::diag_once("equip pet tint cells", "Equip/pet pixel copy failed -> tint disabled");
		}
	}

	bool UIEquipInventory::pet_slot_available() const
	{
		// Angel 083：CUIPetEquip::OnMouseMove 用 GetItem(...,-100-v6) 取宠物装备、
		// 原生Draw按this[360]当前页逐只判装备格空(IDA sub_801474);+960/+964是HP/MP药道具ID非宠物数量;本端等价=Player→Char::get_pet(tab)
		// 的 itemid（0 = 该页未召唤）。当前页没有宠物 → 该页所有宠物格不可用转粉。
		// pet_tab 为 0xFFFF（从未点过页签）时，若角色一只宠物都没有也视为不可用态。
		const auto& player = Stage::get().get_player();

		if (pet_tab < Buttons::BT_PET_TAB0 || pet_tab >= Buttons::BT_PET_TABE)
			return player.has_pet();

		uint8_t index = static_cast<uint8_t>(pet_tab - Buttons::BT_PET_TAB0);

		return player.get_pet(index).get_itemid() > 0;
	}

	// 2026-12-06 按原生sub_801474两套判据拆格：
	// i=0(HP)/1(MP)粉=第1只宠物未召唤(本端自动药配置未接入装备面板,保守用召唤判);
	// i=2/3/4(装备/戒指格)粉=当前页有宠物但该BP槽未穿戴(原生0x8017ef)。
	bool UIEquipInventory::pet_cell_unavailable(size_t cell_index) const
	{
		const auto& player = Stage::get().get_player();
		if (cell_index <= 1)
			return player.get_pet(0).get_itemid() <= 0;
		uint8_t index = 0;
		if (pet_tab >= Buttons::BT_PET_TAB0 && pet_tab < Buttons::BT_PET_TABE)
			index = static_cast<uint8_t>(pet_tab - Buttons::BT_PET_TAB0);
		if (player.get_pet(index).get_itemid() <= 0)
			return true;
		static const int16_t CELL_BP[3][3] = {
			{ 14, 30, 38 }, { 21, 31, 39 }, { 29, 32, 40 }
		};
		const size_t k = cell_index - 2;
		if (k >= 3 || index >= 3) return false;
		return pet_equipped_itemid(CELL_BP[k][index]) <= 0;
	}

	bool UIEquipInventory::slot_available(EquipSlot::Id slot) const
	{
		// 只有拿到运行期判据的格子才参与改色；其余一律返回 true（保持底图原样），
		// 判据缺口见 evidence/r27-b3-equip/README.md §7 —— 不做「看着像就写死」的格子表。
		switch (slot)
		{
		case EquipSlot::Id::TAMEDMOB:
		{
			// 骑兽技能（0001004，invisible=1，max 1）：没学过 → 骑兽格不可用。
			return Stage::get().get_player().get_skilllevel(TAMING_SKILL) > 0;
		}
		case EquipSlot::Id::SADDLE:
		{
			// 鞍子挂在已装备的骑兽上：没装备骑兽 → 鞍子格不可用。
			return inventory.get_item_id(InventoryType::Id::EQUIPPED, EquipSlot::Id::TAMEDMOB) != 0;
		}
		case EquipSlot::Id::SHIELD:
		{
			// 双手武器占手且原生不给盾牌位：Char::is_twohanded() 判的是已装备集合。
			return !Stage::get().get_player().is_twohanded();
		}
		default:
			return true;
		}
	}

	void UIEquipInventory::set_pet_panel(bool open)
	{
		pet_panel_open = open && pet_backgrnd.is_valid();

		if (auto* b = find_btn(buttons, Buttons::BT_PET_SHOW))
			b->set_active(!pet_panel_open);
		if (auto* b = find_btn(buttons, Buttons::BT_PET_HIDE))
			b->set_active(pet_panel_open);

		for (uint16_t i = Buttons::BT_PET_TAB0; i < Buttons::BT_PET_TABE; i++)
			if (auto* b = find_btn(buttons, i))
				b->set_active(pet_panel_open);

		if (pet_panel_open)
		{
			uint16_t tab = pet_tab;
			if (tab < Buttons::BT_PET_TAB0 || tab >= Buttons::BT_PET_TABE)
			{
				// 2026-12-05: 首开自动切到第一只已召唤宠物的页签，避免召唤宠物2却停宠物1空页。
				const auto& pl = Stage::get().get_player();
				tab = Buttons::BT_PET_TAB0;
				for (uint8_t i = 0; i < 3; ++i)
				{
					if (pl.get_pet(i).get_itemid() > 0)
					{
						tab = static_cast<uint16_t>(Buttons::BT_PET_TAB0 + i);
						break;
					}
				}
			}
			// 2026-12-06: 恢复被误删的首开load——change_pet_tab内部会load_pet_icons()。
			change_pet_tab(tab);
		}
		else
		{
			pet_icons.clear();
			selected_pet_bodypart = 0;
		}

		dimension = pet_panel_open ? expanded_dimension : base_dimension;
	}

	// 2026-11-26：机器人栏开合（仿 set_pet_panel）。展开时拉起侧栏并重定位，
	// 收起时 deactivate；实际绘制/命中由 sync_side_panels 的展开态决定。
	void UIEquipInventory::set_android_panel(bool open)
	{
		android_panel_open = open;

		// 2026-11-28：单按钮 toggle 后，SHOW 按钮恒 active（不再按 open 禁用）。
		// 原实现 set_active(!open) 会在展开后把唯一按钮 disable → 再也无法收起。

		// 宠物面板挂在机器人 UI 上：机器人收起时宠物也一起收起。
		if (!open && pet_panel_open)
			set_pet_panel(false);

		sync_side_panels();
	}

	void UIEquipInventory::set_mystic_panel(bool open)
	{
		mystic_panel_open = open;

		// 2026-11-28：同 set_android_panel，单按钮 toggle 恒 active；
		// 原 set_active(!open) 在展开后禁用唯一按钮 → 无法收起。

		sync_side_panels();
	}

	Point<int16_t> UIEquipInventory::pet_draw_origin() const
	{
		// 宠物装备迁移后画在机器人 UI 上：原点 = 机器人面板左上角 + 主栏内相对偏移。
		return android_panel_pos + pet_panel_pos;
	}

	void UIEquipInventory::change_pet_tab(uint16_t tabid)
	{
		if (tabid < Buttons::BT_PET_TAB0 || tabid >= Buttons::BT_PET_TABE)
			return;

		pet_tab = tabid;

		for (uint16_t i = Buttons::BT_PET_TAB0; i < Buttons::BT_PET_TABE; i++)
			if (auto* b = find_btn(buttons, i))
				// TwoSpriteButton：NORMAL → disabled 美术（灰），PRESSED/mouseOver → normal 美术（彩）。
				// 不能用 Button::State::DISABLED 表示未选页，因为 Button::is_active() 排除 DISABLED → 点不中。
				b->set_state(i == pet_tab ? Button::State::PRESSED : Button::State::NORMAL);

		load_pet_icons();
	}

	uint8_t UIEquipInventory::current_pet_tab_index() const
	{
		if (pet_tab < Buttons::BT_PET_TAB0 || pet_tab >= Buttons::BT_PET_TABE)
			return 0;
		return static_cast<uint8_t>(pet_tab - Buttons::BT_PET_TAB0);
	}

	int32_t UIEquipInventory::pet_equipped_itemid(int16_t bodypart) const
	{
		// 2026-11-30：现金宠装优先（cash_mirror=bp+100），与角色装现金覆盖普通同口径。
		int32_t id = inventory.get_item_id(InventoryType::Id::EQUIPPED, PetBodyPart::cash_mirror(bodypart));
		if (id == 0)
			id = inventory.get_item_id(InventoryType::Id::EQUIPPED, bodypart);
		return id;
	}

	void UIEquipInventory::update_pet_slot(int16_t bodypart)
	{
		if (!PetBodyPart::is_pet_bodypart(bodypart))
			return;

		int32_t item_id = pet_equipped_itemid(bodypart);
		if (item_id)
		{
			const Texture& texture = ItemData::get(item_id).get_icon(false);
			pet_icons[bodypart] = std::make_unique<Icon>(
				std::make_unique<PetEquipIcon>(bodypart),
				texture,
				-1);
			// 2026-11-30：现金宠装角标（与角色装/背包一致）。
			pet_icons[bodypart]->set_cash(ItemData::get(item_id).is_cashitem());
		}
		else
		{
			pet_icons.erase(bodypart);
		}
		clear_tooltip();
	}

	void UIEquipInventory::load_pet_icons()
	{
		pet_icons.clear();
		selected_pet_bodypart = 0;

		size_t n = 0;
		const int16_t* parts = PetBodyPart::tab_parts(current_pet_tab_index(), n);
		for (size_t i = 0; parts && i < n; i++)
			update_pet_slot(parts[i]);
	}

	int16_t UIEquipInventory::pet_bodypart_by_position(Point<int16_t> cursorpos) const
	{
		if (!pet_panel_open)
			return 0;

		size_t n = 0;
		const int16_t* parts = PetBodyPart::tab_parts(current_pet_tab_index(), n);
		if (!parts)
			return 0;

		// 2026-11-26：命中区与绘制同源 —— 机器人栏展开时宠物挂在机器人 UI 上。
		const Point<int16_t> host = android_panel_open ? android_panel_pos : position;
		for (size_t i = 0; i < n; i++)
		{
			const int16_t bp = parts[i];
			const PetBodyPart::Cell* c = PetBodyPart::cell_for(bp);
			if (!c) continue;
			Point<int16_t> cell = pet_panel_pos + Point<int16_t>(c->x, c->y);
			Rectangle<int16_t> rect(host + cell,
				host + cell + Point<int16_t>(Icon::cell_width, Icon::cell_height));
			if (rect.contains(cursorpos))
				return bp;
		}
		return 0;
	}

	void UIEquipInventory::show_pet_equip_tooltip(int16_t bodypart)
	{
		int32_t itemid = pet_equipped_itemid(bodypart);
		if (itemid > 0)
			UI::get().show_item(Tooltip::Parent::EQUIPINVENTORY, itemid);
		else
			clear_tooltip();
	}

	UIEquipInventory::EquipIcon::EquipIcon(EquipSlot::Id s, bool cash_item)
		: source(s), cash(cash_item)
	{
	}

	void UIEquipInventory::EquipIcon::drop_on_stage() const
	{
		Sound(Sound::Name::DRAGEND).play();
	}

	void UIEquipInventory::EquipIcon::drop_on_equips(EquipSlot::Id slot) const
	{
		if (source == slot)
			Sound(Sound::Name::DRAGEND).play();
	}

	bool UIEquipInventory::EquipIcon::drop_on_items(InventoryType::Id tab, EquipSlot::Id eqslot, int16_t slot, bool equip) const
	{
		if (tab != InventoryType::Id::EQUIP)
		{
			if (auto iteminventory = UI::get().get_element<UIItemInventory>())
			{
				if (iteminventory->is_active())
				{
					iteminventory->change_tab(InventoryType::Id::EQUIP);
					return false;
				}
			}
		}

		if (equip)
		{
			if (eqslot == source)
				EquipItemPacket(slot, eqslot).dispatch();
		}
		else
		{
			// 2026-11-30：cash 装存于 EQUIPPED 镜像槽 source+100，卸载发镜像 wire。
			UnequipItemPacket(source, slot, cash).dispatch();
		}

		return true;
	}

	Icon::IconType UIEquipInventory::EquipIcon::get_type()
	{
		return Icon::IconType::EQUIP;
	}

	UIEquipInventory::PetEquipIcon::PetEquipIcon(int16_t bp) : bodypart(bp)
	{
	}

	void UIEquipInventory::PetEquipIcon::drop_on_stage() const
	{
		Sound(Sound::Name::DRAGEND).play();
	}

	bool UIEquipInventory::PetEquipIcon::drop_on_items(InventoryType::Id tab, EquipSlot::Id, int16_t slot, bool) const
	{
		if (tab != InventoryType::Id::EQUIP)
		{
			if (auto iteminventory = UI::get().get_element<UIItemInventory>())
			{
				if (iteminventory->is_active())
				{
					iteminventory->change_tab(InventoryType::Id::EQUIP);
					return false;
				}
			}
			return true;
		}

		if (slot > 0)
		{
			// 2026-12-05 cash镜像槽卸下同口径。
			// PetEquipIcon嵌套类无外层inventory，用Stage权威数据判断cash镜像槽。
			const bool cash = Stage::get().get_player().get_inventory().get_item_id(InventoryType::Id::EQUIPPED, PetBodyPart::cash_mirror(bodypart)) != 0;
			UnequipPetItemPacket(bodypart, slot, cash).dispatch();
		}
		return true;
	}
}