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
#include "UICharInfo.h"

#include "../Components/MapleButton.h"

#include "../../Data/ItemData.h"
#include "../../Gameplay/Stage.h"
#include "../../Net/Packets/PetPackets.h"  // 2026-12-09: PetExcludeItemsPacket
#include <algorithm>  // std::find
#include "../../Graphics/Geometry.h"

#include "../../Net/Packets/BuddyPackets.h"
#include "../../Net/Packets/CashItemPackets.h"
#include "../../Net/Packets/FamilyPackets.h"
#include "../../Net/Packets/MessagingPackets.h"
#include "../../Net/Packets/MessengerPackets.h"
#include "../../Net/Packets/MiscOutPackets.h"
#include "../../Net/Packets/NotePackets.h"
#include "../../Net/Packets/PartyPackets.h"
#include "../../Net/Packets/PlayerInteractionPackets.h"
#include "../../Net/Packets/PlayerPackets.h"
#include "../../Net/Packets/TradePackets.h"
#include "../../Character/Inventory/InventoryType.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"
#include "../UI.h"
#include "UIFamily.h"
#include "UIItemInventory.h"
#include "UIMiscShells.h"
#include "../../Util/Locale.h"
#include "UIMonsterBook.h"
#include "UISoftKey.h"
#include "UIChatBar.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#include "../../Configuration.h"
#endif

namespace ms
{
	UICharInfo::UICharInfo(int32_t cid) : UIDragElement<PosCHARINFO>(), is_loading(true), timestep(Constants::TIMESTEP), personality_enabled(false), collect_enabled(false), damage_enabled(false), item_enabled(false), target_cid(cid)
	{
		nl::node close = UiAssetResolve::close_btn();

		nl::node UserInfo = UiAssetResolve::window("UserInfo");
		nl::node character = UserInfo["character"] ? UserInfo["character"] : UserInfo;
		// 2026-12-02：Marry 结婚图标 + BOSS宠物皇冠（WZ实证存在，原生SP_2577/2578/4682）。
		if (nl::node mm = character["Marry"]["married"]["0"]) marry_married = Texture(mm);
		if (nl::node mu = character["Marry"]["unmarried"]["0"]) marry_unmarried = Texture(mu);
		if (nl::node crown = character["bossPetCrown"]) boss_pet_crown = Texture(crown);
		nl::node backgrnd = character["backgrnd"] ? character["backgrnd"] : UserInfo["backgrnd"];

		if (!UiAssetResolve::usable(UserInfo) || !backgrnd)
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		/// Main Window
		// 正确端个人情报框默认态 = 仅 backgrnd(275x199)。backgrnd2/5/7 是"子窗全展开"
		// 大背景板（含种类/亲密度空槽），旧代码无条件叠加导致默认态出现空框/空白面板；
		// 这些板由 show_*_window 的子窗 sprite 各自负责，主窗只画 backgrnd。
		sprites.emplace_back(backgrnd);

		Point<int16_t> backgrnd_dim = Texture(backgrnd).get_dimensions();
		Point<int16_t> close_dimensions = Point<int16_t>(backgrnd_dim.x() - 21, 6);

		auto try_btn = [&](uint16_t id, nl::node src, Point<int16_t> pos = {})
		{
			if (src)
				buttons[id] = std::make_unique<MapleButton>(src, pos);
		};

		// 坐标以正确端截图（个人请报框.png）逐像素量取，相对主窗左上角。
		// 关闭钮
		try_btn(Buttons::BtClose, close, close_dimensions);
		// 顶部功能按钮区：学院(40x37) / 组队邀请(59x17) / 道具(60x19) / 交易邀请(59x17) / 想买的(60x19)
		try_btn(Buttons::BtFamily, character["BtFamily"] ? character["BtFamily"] : UserInfo["BtFamily"], Point<int16_t>(100, 20));
		try_btn(Buttons::BtParty, character["BtParty"] ? character["BtParty"] : UserInfo["BtParty"], Point<int16_t>(148, 22));
		try_btn(Buttons::BtItem, character["BtItem"] ? character["BtItem"] : UserInfo["BtItem"], Point<int16_t>(209, 22));
		try_btn(Buttons::BtTrad, character["BtTrade"] ? character["BtTrade"] : UserInfo["BtTrade"], Point<int16_t>(148, 44));
		try_btn(Buttons::BtWish, character["BtWish"] ? character["BtWish"] : UserInfo["BtWish"], Point<int16_t>(209, 44));
		// 底部按钮区：骑宠(47x17) / 宠物(49x17) / 收藏(49x17) / 排除道具(71x17)
		try_btn(Buttons::BtRide, character["BtTamingShow"] ? character["BtTamingShow"] : UserInfo["BtTamingShow"], Point<int16_t>(5, 177)); // 2026-12-03 IDA原生
		try_btn(Buttons::BtPet, character["BtPetShow"] ? character["BtPetShow"] : UserInfo["BtPetShow"], Point<int16_t>(93, 177)); // 2026-12-03 IDA原生
		// 2026-11-30：宠物 tab（原生 UserInfo/BtPet1/2/3，30x27 origin 15,13）。
		// 锚点 = MinMS 槽位原点(168+34i,179) + 按钮 origin(15,13) = (183+34i,192)，
		// 贴图覆盖 x=168..266/y=179..206，全在 backgrnd2(275x399) 内。
		for (uint16_t i = 0; i < 3; i++)
		{
			std::string btnname = "BtPet" + std::to_string(i + 1);
			nl::node src = character[btnname] ? character[btnname] : UserInfo[btnname];
			try_btn(static_cast<uint16_t>(Buttons::BtPetTab1 + i), src,
				Point<int16_t>(static_cast<int16_t>(183 + i * 34), 190)); // 2026-12-03 原生槽177+origin13
		}
		try_btn(Buttons::BtCollect, character["BtCollectionShow"] ? character["BtCollectionShow"] : UserInfo["BtCollectionShow"], Point<int16_t>(145, 177)); // 2026-12-03 IDA原生
		try_btn(Buttons::BtException, character["BtExceptionShow"] ? character["BtExceptionShow"] : UserInfo["BtExceptionShow"], Point<int16_t>(199, 177)); // 2026-12-03 IDA原生
		// 兼容保留：旧子窗/调试按钮（运行时扁平 UserInfo 多不存在，try_btn guard 跳过），不给定坐标。
		try_btn(Buttons::BtDamage, character["BtDamage"]);
		try_btn(Buttons::BtPersonality, character["BtPersonality"]);
		try_btn(Buttons::BtPopDown, character["BtPopDown"]);
		try_btn(Buttons::BtPopUp, character["BtPopUp"]);
		// 不加载 BtBook：正确端主窗无此按钮（「道具/想买的」已占右上区域）。

		// 正确端个人情报框字段值：深色黑字、A11M 字重，与粉底标签同一行基线。
		// 旧代码用 EMPEROR 灰字 + 值起点 y=65 → 观感「字体不对/位置偏上」（实测值字 y≈60，标签 y≈75）。
		name = Text(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE);
		job = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK);
		level = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK);
		fame = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK);
		guild = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK);
		alliance = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK);

		// 正确端底部按钮（骑宠/宠物/收藏/排除道具）normal 态贴图本身即带文字，
		// 不再强制 DISABLED——旧代码把 BtPet/BtRide 设为禁用导致渲染成灰空框。

		/// Farm
		nl::node farm = UserInfo["farm"];
		nl::node farm_backgrnd = farm["backgrnd"];

		loading = farm["loading"];

		farm_dim = farm_backgrnd ? Texture(farm_backgrnd).get_dimensions() : Point<int16_t>(0, 0);
		farm_adj = Point<int16_t>(-farm_dim.x(), 0);

		if (farm_backgrnd)
			sprites.emplace_back(farm_backgrnd, farm_adj);
		if (farm["backgrnd2"])
			sprites.emplace_back(farm["backgrnd2"], farm_adj);
		if (farm["default"])
			sprites.emplace_back(farm["default"], farm_adj);
		if (farm["cover"])
			sprites.emplace_back(farm["cover"], farm_adj);

		try_btn(Buttons::BtFriend, farm["btFriend"], farm_adj);
		try_btn(Buttons::BtVisit, farm["btVisit"], farm_adj);

		farm_name = Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::SUPERNOVA);
		farm_level = Charset(farm["number"], Charset::Alignment::LEFT);

#pragma region BottomWindow
		bottom_window_adj = Point<int16_t>(0, backgrnd_dim.y() + 1);

		/// Personality
		nl::node personality = UserInfo["personality"];
		nl::node personality_backgrnd = personality["backgrnd"];

		if (personality_backgrnd)
			personality_sprites.emplace_back(personality_backgrnd, bottom_window_adj);
		if (personality["backgrnd2"])
			personality_sprites.emplace_back(personality["backgrnd2"], bottom_window_adj);

		if (personality["backgrnd3"])
			personality_sprites_enabled[true].emplace_back(personality["backgrnd3"], bottom_window_adj);
		if (personality["backgrnd4"])
			personality_sprites_enabled[true].emplace_back(personality["backgrnd4"], bottom_window_adj);
		if (personality["center"])
			personality_sprites_enabled[true].emplace_back(personality["center"], bottom_window_adj);
		if (personality["before30level"])
			personality_sprites_enabled[false].emplace_back(personality["before30level"], bottom_window_adj);

		personality_dimensions = Texture(personality_backgrnd).get_dimensions();

		/// Collect
		nl::node collect = UserInfo["collect"];
		nl::node collect_backgrnd = collect["backgrnd"];

		if (collect_backgrnd)
			collect_sprites.emplace_back(collect_backgrnd, bottom_window_adj);
		if (collect["backgrnd2"])
			collect_sprites.emplace_back(collect["backgrnd2"], bottom_window_adj);

		default_medal = collect["icon1"];

		try_btn(Buttons::BtArrayGet, collect["BtArrayGet"], bottom_window_adj);
		try_btn(Buttons::BtArrayName, collect["BtArrayName"], bottom_window_adj);

		medal_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR, "-");
		medal_total = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR, "2");

		collect_dimensions = Texture(collect_backgrnd).get_dimensions();

		/// Damage
		nl::node damage = UserInfo["damage"];
		nl::node damage_backgrnd = damage["backgrnd"];

		if (damage_backgrnd)
			damage_sprites.emplace_back(damage_backgrnd, bottom_window_adj);
		if (damage["backgrnd2"])
			damage_sprites.emplace_back(damage["backgrnd2"], bottom_window_adj);
		if (damage["backgrnd3"])
			damage_sprites.emplace_back(damage["backgrnd3"], bottom_window_adj);

		try_btn(Buttons::BtFAQ, damage["BtFAQ"], bottom_window_adj);
		try_btn(Buttons::BtRegist, damage["BtRegist"], bottom_window_adj);

		damage_dimensions = Texture(damage_backgrnd).get_dimensions();
#pragma endregion

#pragma region RightWindow
		// 2026-12-06: 原生CUIUserInfo::OnCreate固定偏移+270(Angel083 0x8ff269/0x8ff1ff;192 +271),
		// 不再绑背景图宽度(仅当backgrnd宽恰≈270时偶然对上)。
		right_window_adj = Point<int16_t>(270, 0);

		/// Item
		nl::node item = UserInfo["item"];
		nl::node item_backgrnd = item["backgrnd"];

		if (item_backgrnd)
			item_sprites.emplace_back(item_backgrnd, right_window_adj);
		if (item["backgrnd2"])
			item_sprites.emplace_back(item["backgrnd2"], right_window_adj);

		item_dimensions = Texture(item_backgrnd).get_dimensions();
#pragma endregion

		/// Full-fill 子窗背景板（运行时 UserInfo.img 独立 canvas）
		// 右侧浮层板（240x162/159x147）挂在 right_window_adj；整窗展开板（275宽）挂 (0,0)。
		panel_offset = right_window_adj;
		if (UserInfo["backgrnd2"]) panel_bg_pet = Sprite(UserInfo["backgrnd2"], Point<int16_t>(0, 0));
		if (UserInfo["backgrnd5"]) panel_bg_mount = Sprite(UserInfo["backgrnd5"], Point<int16_t>(0, 0));
		if (UserInfo["backgrnd7"]) panel_bg_medal = Sprite(UserInfo["backgrnd7"], Point<int16_t>(0, 0));
		if (UserInfo["backgrnd3"]) panel_bg_wish = Sprite(UserInfo["backgrnd3"], panel_offset);
		if (UserInfo["backgrnd4"]) panel_bg_item = Sprite(UserInfo["backgrnd4"], panel_offset);
		if (UserInfo["backgrnd6"]) panel_bg_exclude = Sprite(UserInfo["backgrnd6"], panel_offset);

		// 子窗数据文本（A11M/LEFT/EMPEROR 与字段区风格一致）
		for (int i = 0; i < 3; i++)
		{
			pet_name_texts.emplace_back(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE);
			pet_level_texts.emplace_back(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR);
		}
		mount_info_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR);
		mount_exinfo_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR);
		mount_exp_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR);
		mount_tired_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR);
		for (int i = 0; i < 6; i++)
		{
			wish_item_texts.emplace_back(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR);
			item_slot_texts.emplace_back(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR);
		}
		book_info_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR);
		medal_info_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR);
		for (int i = 0; i < 12; i++)
			medal_quest_texts.emplace_back(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE);

		dimension = backgrnd_dim;
		dragarea = Point<int16_t>(dimension.x(), 20);
		// 多分辨率：首次打开（未拖过）按当前视口居中。
		center_if_position_unset(dimension);

		target_character = Stage::get().get_character(cid).get();

		CharInfoRequestPacket(cid).dispatch();
	}

	void UICharInfo::draw(float inter) const
	{
		UIElement::draw_sprites(inter);

		for (size_t i = 0; i < Buttons::BtArrayGet; i++)
		{
			auto it = buttons.find(static_cast<uint16_t>(i));
			if (it != buttons.end() && it->second)
				it->second->draw(position);
		}
		// 正确端顶部「想买的」/ 底部「排除道具」按钮（追加枚举值，不落在旧循环范围）
		for (uint16_t id : { static_cast<uint16_t>(Buttons::BtWish), static_cast<uint16_t>(Buttons::BtException) })
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->draw(position);
		}
		// 2026-11-30：宠物 tab 按钮（追加枚举 > BtArrayGet，需显式绘制）；仅宠物子窗展开时显示。
		if (active_panel == SubPanel::PET)
		{
			for (uint8_t t = 0; t < 3; ++t)
			{
				// 2026-12-02：只画实际拥有的宠物tab（原生只enable this+446非空槽）。
				if (t >= full_data.pets.size() || full_data.pets[t].itemid == 0)
					continue;
				uint16_t id = static_cast<uint16_t>(Buttons::BtPetTab1) + t;
				auto it = buttons.find(id);
				if (it != buttons.end() && it->second)
					it->second->draw(position);
			}
		}

		/// Main Window
		// 正确端（个人请报框.png，r04 量取）：粉底标签 x=102 起、y=75/93/111/129/147（行距18）；
		// 值起点 x≈155，与标签同一基线。旧值 text_pos=(153,65) 使值字 y≈60，比标签偏上约19px。
		// 修正为 y=75 首行，与标签齐平；字体 A11M 深黑（构造函数已改）。
		int16_t row_height = 18;
		Point<int16_t> text_pos = position + Point<int16_t>(155, 75);

		// 目标可能已离图：禁止裸解引用（双击开窗后角色瞬移会空指针崩绘）。
		if (target_character)
			target_character->draw_preview(position + Point<int16_t>(63, 129), inter);
		// 2026-12-02：BOSS宠物皇冠叠加（原生 SP_4682，角色头像上方）。
		if (boss_pet_crown.width() > 0)
			boss_pet_crown.draw(DrawArgument(position + Point<int16_t>(63, 118)));

		// 名字条：正确端 y=147..162，居中文字基线取 y=150（旧值 131 偏上约16px）。
		name.draw(position + Point<int16_t>(59, 150));
		level.draw(text_pos + Point<int16_t>(0, row_height * 0));
		job.draw(text_pos + Point<int16_t>(0, row_height * 1));
		fame.draw(text_pos + Point<int16_t>(0, row_height * 2));
		guild.draw(text_pos + Point<int16_t>(0, row_height * 3));
		alliance.draw(text_pos + Point<int16_t>(0, row_height * 4));
		// 2026-12-02：结婚状态图标（原生按 SP_2577/2578 切已婚/未婚，数据 full_data.married）。
		{
			const Texture& mtex = full_data.married ? marry_married : marry_unmarried;
			if (mtex.width() > 0)
				mtex.draw(DrawArgument(position + Point<int16_t>(212, 150)));
		}

		/// Farm（v83 扁平面常无 farm 节点；invalid Texture 跳过）
		Point<int16_t> farm_pos = position + farm_adj;

		if (is_loading && farm_dim.x() > 0)
			loading.draw(farm_pos, inter);

		farm_name.draw(farm_pos + Point<int16_t>(136, 51));
		farm_level.draw(farm_level_text, farm_pos + Point<int16_t>(126, 34));

		/// Personality
		if (personality_enabled)
		{
			for (Sprite sprite : personality_sprites)
				sprite.draw(position, inter);

			bool show_personality = target_character && (target_character->get_level() >= 30);

			for (Sprite sprite : personality_sprites_enabled[show_personality])
				sprite.draw(position, inter);
		}

		/// Collect
		if (collect_enabled)
		{
			for (Sprite sprite : collect_sprites)
				sprite.draw(position, inter);

			for (size_t i = 0; i < 15; i++)
			{
				div_t div = std::div(i, 5);
				default_medal.draw(position + bottom_window_adj + Point<int16_t>(61, 66) + Point<int16_t>(38 * div.rem, 38 * div.quot), inter);
			}

			// buttons 是稀疏 map（try_btn 只在资源节点存在时插入），裸 at(i) 对缺失 id
			// 会抛 std::out_of_range；主窗口 :225-230 的 find+判空才是库层要求范式
			// （IO/UIElement.cpp:168-176 注释明言「必须判空后再解引用」）。
			for (size_t i = Buttons::BtArrayGet; i < Buttons::BtFAQ; i++)
			{
				auto it = buttons.find(static_cast<uint16_t>(i));
				if (it != buttons.end() && it->second)
					it->second->draw(position);
			}

			Point<int16_t> text_pos = Point<int16_t>(121, 8);

			medal_text.draw(position + bottom_window_adj + text_pos);
			medal_total.draw(position + bottom_window_adj + text_pos + Point<int16_t>(0, 19));
		}

		/// Damage
		if (damage_enabled)
		{
			for (Sprite sprite : damage_sprites)
				sprite.draw(position, inter);

			// 同上：稀疏 map 用 find 判空。damage 子窗键域是 [BtFAQ, BtBook)（BtFAQ=16 /
			// BtRegist=17），与主窗 [0,BtArrayGet)、collect [BtArrayGet,BtFAQ) 同为枚举分段；
			// 原上界 buttons.size() 是元素个数而非键域，缺资源时漏绘子窗按钮、键齐时又重复绘 BtBook(18)（:317 单独绘）。
			for (size_t i = Buttons::BtFAQ; i < Buttons::BtBook; i++)
			{
				auto it = buttons.find(static_cast<uint16_t>(i));
				if (it != buttons.end() && it->second)
					it->second->draw(position);
			}
		}

		/// Item
		if (item_enabled)
			for (Sprite sprite : item_sprites)
				sprite.draw(position, inter);

		// 正确端主窗无独立 BOOK INFO 按钮：顶部「道具/想买的」已占该区域；
		// 旧的 BtBook @(backgrnd_dim.x()-40,40) 会压在「想买的」上，故不加载也不绘制。

		// 全功能子窗（宠物/坐骑/心愿/道具/勋章/排除道具）叠加绘制
		draw_subpanel(inter);
		// 人气 ± 箭头（默认态显示；子窗展开时随整窗板覆盖）
		if (active_panel == SubPanel::NONE)
			draw_fame_arrows();
	}

	void UICharInfo::update()
	{
		if (timestep >= Constants::TIMESTEP * UCHAR_MAX)
		{
			is_loading = false;
		}
		else
		{
			loading.update();
			timestep += Constants::TIMESTEP;
		}
	}

	Button::State UICharInfo::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
			case Buttons::BtClose:
			{
				deactivate();

				return Button::State::NORMAL;
			}
			case Buttons::BtFamily:
			{
				int32_t self = Stage::get().get_player().get_oid();
				std::string n = target_character ? target_character->get_name() : name.get_text();
				if (target_cid > 0 && target_cid != self && !n.empty()) {
					FamilyAddPacket(n).dispatch();
					LOG(LOG_DEBUG, "UICharInfo: FamilyAdd name=" << n);
				} else {
					OpenFamilyPacket().dispatch();
					UI::get().emplace<UIFamily>();
					LOG(LOG_DEBUG, "UICharInfo: Family open");
				}
				return Button::State::NORMAL;
			}
			case Buttons::BtParty:
			{
				std::string n = target_character ? target_character->get_name() : name.get_text();
				if (!n.empty()) {
					PartyInvitePacket(n).dispatch();
					LOG(LOG_DEBUG, "UICharInfo: PartyInvite name=" << n);
				}
				return Button::State::NORMAL;
			}
			case Buttons::BtItem:
			{
				show_subpanel(SubPanel::ITEM);

				return Button::State::NORMAL;
			}
			case Buttons::BtBook:
			{
				UI::get().emplace<UIMonsterBook>();

				return Button::State::NORMAL;
			}
			case Buttons::BtWish:
			{
				// 「想买的」= 心愿单子窗（UserInfo/backgrnd3），数据来自 CHAR_INFO wishlist。
				show_subpanel(SubPanel::WISH);
				return Button::State::NORMAL;
			}
			case Buttons::BtException:
			{
				// 「排除道具」子窗（UserInfo/backgrnd6）。列表数据由 PET_EXCEPTION_LIST(173)
				// 提供，当前 handler 仅记录日志；子窗面板先展示原生背景 + 已有数据占位。
				show_subpanel(SubPanel::EXCLUDE);
				return Button::State::NORMAL;
			}
			case Buttons::BtRide:
			{
				show_subpanel(SubPanel::MOUNT);
				return Button::State::NORMAL;
			}
			case Buttons::BtPet:
			{
				show_subpanel(SubPanel::PET);
				return Button::State::NORMAL;
			}
			// 2026-11-30：宠物 tab 切换（点选即切索引，不做 toggle，对齐 MinMS）。
			case Buttons::BtPetTab1:
			case Buttons::BtPetTab2:
			case Buttons::BtPetTab3:
				// 2026-12-02：无该宠物时忽略点击（原生只enable实际槽）。
				if (static_cast<uint8_t>(buttonid - Buttons::BtPetTab1) >= full_data.pets.size())
					break;
			{
				pet_tab_index = static_cast<uint8_t>(buttonid - Buttons::BtPetTab1);
				if (active_panel != SubPanel::PET)
					active_panel = SubPanel::PET;
				return Button::State::NORMAL;
			}
			case Buttons::BtCollect:
			{
				// 收藏 → 勋章/图鉴子窗（UserInfo/backgrnd7）
				show_subpanel(SubPanel::MEDAL);
				return Button::State::NORMAL;
			}
			case Buttons::BtPersonality:
			case Buttons::BtDamage:
			{
				show_bottom_window(buttonid);

				return Button::State::NORMAL;
			}
			case Buttons::BtFriend:
			{
				std::string n = target_character ? target_character->get_name() : name.get_text();
				if (!n.empty()) {
					BuddyAddPacket(n, "Default Group").dispatch();
					LOG(LOG_DEBUG, "UICharInfo: BuddyAdd name=" << n);
				}
				return Button::State::NORMAL;
			}
			case Buttons::BtTrad:
			{
				if (target_cid > 0) {
					dispatch_trade_invite(target_cid);
					LOG(LOG_DEBUG, "UICharInfo: TradeInvite cid=" << target_cid);
				}
				return Button::State::NORMAL;
			}
			case Buttons::BtVisit:
			{
				// Angel CUIUserInfo 私聊入口 = CUIStatusBar::SetWhisperTarget（切密语频道 +
				// 预置 "/w <名字> "，焦点留给玩家输入），与右键菜单 BtWhisper 同语义。
				std::string n = target_character ? target_character->get_name() : name.get_text();
				if (n.empty())
					n = get_target_name();
				if (!n.empty()) {
					if (auto chat = UI::get().get_element<UIChatBar>())
						chat->set_whisper_target(n);
					else
						UI::get().emplace<UIChatBar>()->set_whisper_target(n);
					deactivate();
				}
				return Button::State::NORMAL;
			}
			case Buttons::BtPopUp:
			{
				if (target_cid > 0) {
					GiveFamePacket(target_cid, true).dispatch();
					LOG(LOG_DEBUG, "UICharInfo: Fame up cid=" << target_cid);
				}
				return Button::State::NORMAL;
			}
			case Buttons::BtPopDown:
			{
				if (target_cid > 0) {
					GiveFamePacket(target_cid, false).dispatch();
					LOG(LOG_DEBUG, "UICharInfo: Fame down cid=" << target_cid);
				}
				return Button::State::NORMAL;
			}
			case Buttons::BtFAQ:
			{
				// 全客户端「帮助/问号」统一走 ENTER_MTS，落点由服务端 use_mts 决定。
				EnterMtsPacket().dispatch();
				LOG(LOG_INFO, "UICharInfo: FAQ -> ENTER_MTS");
				return Button::State::NORMAL;
			}
			case Buttons::BtRegist:
			{
				if (auto uii = UI::get().get_element<UIItemInventory>()) {
					if (uii->get_tab() == InventoryType::Id::CASH) {
						int16_t slot = uii->get_selected_slot();
						if (slot > 0) {
							const Inventory& inv = Stage::get().get_player().get_inventory();
							int32_t itemid = inv.get_item_id(InventoryType::Id::CASH, slot);
							if (itemid > 0) {
								UseCashItemBasicPacket(slot, itemid).dispatch();
								LOG(LOG_DEBUG, "UICharInfo: BtRegist cash slot=" << slot << " id=" << itemid);
								return Button::State::NORMAL;
							}
						}
					}
				}
				
				// 伤害皮肤：s9 现已支持——characters.damage_skin 列 + 登录 DAMAGE_SKIN(247)
				// 包下发 + DAMAGE_MONSTER 包附带 skin id；客户端 Data/Effect/DamageSkin.img
				// 已移植 60+ 套皮肤，DamageNumber 按 id 切换字形、缺失回退 BasicEff。
				// 本按钮仅作「按现金道具 id 发送使用包」的调试入口；
				// 正式的皮肤选择 UI 按需求再接入。
				return Button::State::NORMAL;
			}
			case Buttons::BtArrayGet:
			case Buttons::BtArrayName:
			{
				std::string n = target_character ? target_character->get_name() : name.get_text();
				if (n.empty())
					n = get_target_name();
				if (!n.empty()) {
					FindPlayerPacket(n).dispatch();
					LOG(LOG_DEBUG, "UICharInfo: Array FindPlayer=" << n);
				} else {
					
				}
				return Button::State::NORMAL;
			}
			default:
			{
				break;
			}
		}

		return Button::State::DISABLED;
	}

	bool UICharInfo::is_in_range(Point<int16_t> cursorpos) const
	{
		Rectangle<int16_t> bounds = Rectangle<int16_t>(position, position + dimension);

		Rectangle<int16_t> farm_bounds = Rectangle<int16_t>(position, position + farm_dim);
		farm_bounds.shift(farm_adj);

		Rectangle<int16_t> bottom_bounds = Rectangle<int16_t>(Point<int16_t>(0, 0), Point<int16_t>(0, 0));
		Rectangle<int16_t> right_bounds = Rectangle<int16_t>(Point<int16_t>(0, 0), Point<int16_t>(0, 0));

		if (personality_enabled)
		{
			bottom_bounds = Rectangle<int16_t>(position, position + personality_dimensions);
			bottom_bounds.shift(bottom_window_adj);
		}

		if (collect_enabled)
		{
			bottom_bounds = Rectangle<int16_t>(position, position + collect_dimensions);
			bottom_bounds.shift(bottom_window_adj);
		}

		if (damage_enabled)
		{
			bottom_bounds = Rectangle<int16_t>(position, position + damage_dimensions);
			bottom_bounds.shift(bottom_window_adj);
		}

		// 旧 item_enabled 只覆盖 UserInfo/item 小浮层；六子窗改走 active_panel + 独立底板。
		if (item_enabled)
		{
			right_bounds = Rectangle<int16_t>(position, position + item_dimensions);
			right_bounds.shift(right_window_adj);
		}

		auto panel_bounds = [&](const Sprite& bg, bool use_panel_offset) -> Rectangle<int16_t>
		{
			if (bg.width() <= 0 || bg.height() <= 0)
				return Rectangle<int16_t>(Point<int16_t>(0, 0), Point<int16_t>(0, 0));

			Point<int16_t> origin = use_panel_offset ? (position + panel_offset) : position;
			return Rectangle<int16_t>(origin, origin + Point<int16_t>(bg.width(), bg.height()));
		};

		Rectangle<int16_t> sub_bounds(Point<int16_t>(0, 0), Point<int16_t>(0, 0));

		switch (active_panel)
		{
		case SubPanel::ITEM:
			sub_bounds = panel_bounds(panel_bg_item, true);
			break;
		case SubPanel::WISH:
			sub_bounds = panel_bounds(panel_bg_wish, true);
			break;
		case SubPanel::EXCLUDE:
			sub_bounds = panel_bounds(panel_bg_exclude, true);
			break;
		case SubPanel::PET:
			sub_bounds = panel_bounds(panel_bg_pet, false);
			break;
		case SubPanel::MOUNT:
			sub_bounds = panel_bounds(panel_bg_mount, false);
			break;
		case SubPanel::MEDAL:
			sub_bounds = panel_bounds(panel_bg_medal, false);
			break;
		default:
			break;
		}

		return bounds.contains(cursorpos)
			|| farm_bounds.contains(cursorpos)
			|| bottom_bounds.contains(cursorpos)
			|| right_bounds.contains(cursorpos)
			|| sub_bounds.contains(cursorpos);
	}

	Cursor::State UICharInfo::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		Cursor::State state = UIDragElement<PosCHARINFO>::send_cursor(clicked, cursorpos);

		// 道具/想买的：每帧重挂 tip（UIStateGame 派发入口先清 tooltip，仅 on-change 会一闪即没）。
		int16_t new_hover = -1;
		if (active_panel == SubPanel::ITEM || active_panel == SubPanel::WISH)
		{
			const std::vector<ItemSlotView>& views = (active_panel == SubPanel::ITEM) ? item_views : wish_views;
			Point<int16_t> org = position + panel_offset;
			for (size_t i = 0; i < views.size(); i++)
			{
				if (!views[i].itemid)
					continue;
				Rectangle<int16_t> hit = views[i].hit;
				hit.shift(org);
				if (hit.contains(cursorpos))
				{
					new_hover = (active_panel == SubPanel::ITEM)
						? static_cast<int16_t>(i)
						: static_cast<int16_t>(100 + i);
					break;
				}
			}
		}

		hovered_slot = new_hover;
		if (hovered_slot >= 0)
		{
			int32_t iid = (hovered_slot < 100)
				? (hovered_slot < static_cast<int16_t>(item_views.size()) ? item_views[hovered_slot].itemid : 0)
				: ((hovered_slot - 100) < static_cast<int16_t>(wish_views.size()) ? wish_views[hovered_slot - 100].itemid : 0);
			if (iid)
				UI::get().show_item(Tooltip::Parent::ITEMINVENTORY, iid);
			else
				UI::get().clear_tooltip(Tooltip::Parent::ITEMINVENTORY);
		}
		else
			UI::get().clear_tooltip(Tooltip::Parent::ITEMINVENTORY);

		return state;
	}

	void UICharInfo::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape) { deactivate(); return; }
		if (!pressed) return;
		// 快捷键须尊重按钮禁用态（如「看自己」时禁用组队/交易/好友），避免绕过门禁。
		auto enabled = [&](uint16_t id) {
			auto it = buttons.find(id);
			return it == buttons.end() || !it->second || it->second->get_state() != Button::State::DISABLED;
		};
		if (keycode == '+' || keycode == '=')
		{
			if (enabled(Buttons::BtPopUp)) button_pressed(Buttons::BtPopUp);
		}
		else if (keycode == '-' || keycode == '_')
		{
			if (enabled(Buttons::BtPopDown)) button_pressed(Buttons::BtPopDown);
		}
		else if (keycode == 'W' || keycode == 'w')
			button_pressed(Buttons::BtVisit);
		else if (keycode == 'T' || keycode == 't')
		{
			if (enabled(Buttons::BtTrad)) button_pressed(Buttons::BtTrad);
		}
		else if (keycode == 'B' || keycode == 'b')
		{
			if (enabled(Buttons::BtFriend)) button_pressed(Buttons::BtFriend);
		}
		else if (keycode == 'P' || keycode == 'p')
		{
			if (enabled(Buttons::BtParty)) button_pressed(Buttons::BtParty);
		}
		else if (keycode == 'F' || keycode == 'f')
		{
			if (target_cid > 0) {
				
			} else {
				
			}
		}
		else if (keycode == 'S' || keycode == 's')
		{
			std::string n = target_character ? target_character->get_name() : name.get_text();
			auto do_whisper = [](const std::string& to, const std::string& msg) {
				if (msg.empty()) return;
				// 统一走 send_whisper_external 以暂存正文，WhisperResult 成功时回显。
				if (auto chat = UI::get().get_element<UIChatBar>())
					chat->send_whisper_external(to, msg);
				else
					WhisperPacket(to, msg).dispatch();
			};
			if (!n.empty()) {
				
			} else {
				
			}
		}
		else if (keycode == 'M' || keycode == 'm')
		{
			std::string n = target_character ? target_character->get_name() : name.get_text();
			if (!n.empty()) {
				MessengerInvitePacket(n).dispatch();
				LOG(LOG_DEBUG, "UICharInfo: MessengerInvite name=" << n);
			}
		}
		else if (keycode == 'N' || keycode == 'n')
		{
			// NOTE_ACTION(131) action0：商城便签额度 >0 时 s9 才落库（NoteActionHandler）。
			// SoftKey 补齐 CharInfo「写便签」发包路径（parity-gap §1.2-E 复核项）。
			std::string n = target_character ? target_character->get_name() : name.get_text();
			if (n.empty())
				n = get_target_name();
			if (!n.empty()) {
				
			} else {
				
			}
		}
		else if (keycode == 'Y' || keycode == 'y')
		{
			button_pressed(Buttons::BtFamily);
		}
		else if (keycode == 'O' || keycode == 'o')
		{
			// 怪物图鉴入口（正确端主窗无独立 BtBook 按钮，改用快捷键 O）
			button_pressed(Buttons::BtBook);
		}
		else if (keycode == 'C' || keycode == 'c')
		{
			auto ui = UI::get().get_element<UICharacterClone>();
			if (!ui) ui = UI::get().emplace<UICharacterClone>();
			else if (!ui->is_active()) ui->makeactive();
		}
		else if (keycode == 'R' || keycode == 'r')
		{
			auto ui = UI::get().get_element<UICancelRequests>();
			if (!ui) ui = UI::get().emplace<UICancelRequests>();
			else if (!ui->is_active()) ui->makeactive();
		}
		else if (keycode == 'E' || keycode == 'e')
		{
			auto ui = UI::get().get_element<UIMapleEvent>();
			if (!ui) ui = UI::get().emplace<UIMapleEvent>();
			else if (!ui->is_active()) ui->makeactive();
		}
		else if (keycode == 'K' || keycode == 'k')
		{
			auto ui = UI::get().get_element<UIMonsterKilling>();
			if (!ui) ui = UI::get().emplace<UIMonsterKilling>();
			else if (!ui->is_active()) ui->makeactive();
		}
		else if (keycode == 'A' || keycode == 'a')
		{
			auto ui = UI::get().get_element<UIUtilDlgExAvatar>();
			if (!ui) ui = UI::get().emplace<UIUtilDlgExAvatar>();
			else if (!ui->is_active()) ui->makeactive();
		}
		else if (keycode == 'Z' || keycode == 'z')
		{
			button_pressed(Buttons::BtPet);
			auto pet = UI::get().get_element<UIUtilDlgExPet>();
			if (!pet) pet = UI::get().emplace<UIUtilDlgExPet>();
			else if (!pet->is_active()) pet->makeactive();
		}
	}

	UIElement::Type UICharInfo::get_type() const
	{
		return TYPE;
	}

	std::string UICharInfo::get_target_name() const
	{
		if (target_character)
			return target_character->get_name();
		return name.get_text();
	}

	void UICharInfo::update_stats(int32_t character_id, int16_t job_id, uint16_t lv, int16_t f, std::string g, std::string a)
	{
		int32_t player_id = Stage::get().get_player().get_oid();

		if (character_id == player_id)
		{
			auto disable = [&](uint16_t id)
			{
				auto it = buttons.find(id);
				if (it != buttons.end() && it->second)
					it->second->set_state(Button::State::DISABLED);
			};
			// 正确端「看自己」态：组队邀请 / 交易邀请为灰禁用（对自己无意义）；
			// 道具/想买的保持粉红正常态。
			disable(Buttons::BtParty);
			disable(Buttons::BtTrad);
			disable(Buttons::BtPopDown);
			disable(Buttons::BtPopUp);
			disable(Buttons::BtFriend);
		}

		Job character_job = Job(job_id);

		// 目标可能已离图 / 跨频道（CHAR_INFO 回包到达时 Stage 里查不到角色）：
		// target_character 为 nullptr，不得裸解引用。名字优先用现场对象，回退 name 当前值/占位。
		std::string target_name = target_character ? target_character->get_name() : name.get_text();
		if (target_name.empty())
			target_name = "-";
		name.change_text(target_name);
		job.change_text(character_job.get_name());
		level.change_text(std::to_string(lv));
		fame.change_text(std::to_string(f));

		if (g == "")
			guild.change_text("-");
		else
			guild.change_text(g);

		alliance.change_text(a);

		farm_name.change_text("");
		farm_level_text = "1";
	}

	void UICharInfo::update_extras(int pet_count, int wish_count, int32_t book_cards, int32_t medal_id, bool married)
	{
		medal_text.change_text(
			Locale::format_all("charinfo.pet_wish", { std::to_string(pet_count), std::to_string(wish_count) })
			+ (medal_id ? (" " + Locale::format("charinfo.medal_id", std::to_string(medal_id))) : "")
			+ (married ? (" " + Locale::text("charinfo.married")) : "")
		);
		medal_total.change_text(Locale::format("charinfo.book_count", std::to_string(book_cards)));
	}

	void UICharInfo::show_bottom_window(uint16_t buttonid)
	{
		personality_enabled = false;
		collect_enabled = false;
		damage_enabled = false;

		switch (buttonid)
		{
			case Buttons::BtPersonality:
				personality_enabled = true;
				break;
			case Buttons::BtCollect:
				collect_enabled = true;
				break;
			case Buttons::BtDamage:
				damage_enabled = true;
				break;
		}
	}

	void UICharInfo::show_right_window(uint16_t buttonid)
	{
		item_enabled = false;

		switch (buttonid)
		{
			case Buttons::BtItem:
				item_enabled = true;
				break;
		}
	}

	void UICharInfo::update_full(const CharInfoData& data)
	{
		full_data = data;
		has_full_data = true;

		// 宠物：名字 + Lv/亲密度/饱清感（空态 "-"，避免整片空白被误判未实现）
		for (size_t i = 0; i < pet_name_texts.size(); i++)
		{
			if (i < data.pets.size() && data.pets[i].itemid != 0)
			{
				const auto& p = data.pets[i];
				pet_name_texts[i].change_text(p.name.empty() ? "-" : p.name);
				pet_level_texts[i].change_text(
					"Lv." + std::to_string(p.level)
					+ "  " + std::to_string(p.tameness)
					+ "  " + std::to_string(p.fullness));
			}
			else
			{
				pet_name_texts[i].change_text("-");
				pet_level_texts[i].change_text("-");
			}
		}

		// 坐骑（backgrnd5 下半：种类/等级/经验值/疲劳度 四个烘焙标签，两列两行）
		// 原生四格（orange-wz 导 PNG 实测）：左列 种类/等级、右列 经验值/疲劳度。
		// 旧代码把 种类+等级 拼一行、经验+疲劳 拼一行且都画 x=110（压标签），改为四格纯值/空态。
		if (data.mount.id != 0)
		{
			const ItemData& mount_item = ItemData::get(data.mount.id);
			mount_info_text.change_text(mount_item ? mount_item.get_name() : std::to_string(data.mount.id)); // 种类
			mount_exinfo_text.change_text(std::to_string(data.mount.level));   // 等级
			mount_exp_text.change_text(std::to_string(data.mount.exp));        // 经验值
			mount_tired_text.change_text(std::to_string(data.mount.tiredness)); // 疲劳度
		}
		else
		{
			mount_info_text.change_text("-");
			mount_exinfo_text.change_text("-");
			mount_exp_text.change_text("-");
			mount_tired_text.change_text("-");
		}

		// 心愿单（backgrnd3 三空槽）：itemid → 道具名 + 图标；空槽显示占位。
		auto build_view = [](int32_t itemid, int16_t left, int16_t top) -> ItemSlotView
		{
			ItemSlotView v;
			if (itemid != 0)
			{
				const ItemData& idata = ItemData::get(itemid);
				v.itemid = itemid;
				if (idata)
				{
					v.icon = ItemData::get_display_icon(idata.get_id());
					v.name = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, idata.get_name());
				}
				else
				{
					v.name = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, std::to_string(itemid));
				}
			}
		else
		{
			v.name = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::DARKGREY, "-"); // 2026-12-06
		}
			// 命中矩形：图标框 x≈5..45、整行 y=top..top+40（相对面板左上角）
			v.hit = Rectangle<int16_t>(left, static_cast<int16_t>(left + 230),
				top, static_cast<int16_t>(top + 40));
			return v;
		};

		wish_views.clear();
		for (size_t i = 0; i < 3; i++)
		{
			int32_t iid = i < data.wishlist.size() ? data.wishlist[i] : 0;
			wish_views.push_back(build_view(iid, 5, static_cast<int16_t>(24 + i * 44)));
			// 兼容旧文本成员（draw 仍可能用到）
			wish_item_texts[i].change_text(iid ? (std::to_string(iid)) : "");
		}

		// 道具子窗（backgrnd4 三空槽）：他人装备 itemid → 图标 + 名称 + tooltip
		item_views.clear();
		for (size_t i = 0; i < 3; i++)
		{
			int32_t iid = i < data.equips.size() ? data.equips[i].itemid : 0;
			item_views.push_back(build_view(iid, 5, static_cast<int16_t>(24 + i * 44)));
			item_slot_texts[i].change_text(iid ? std::to_string(iid) : "");
		}

		// 图鉴 / 勋章（backgrnd7：标签由资源烘焙，这里只填数值，避免英文串压在中文标签上）
		book_info_text.change_text(std::to_string(data.book.level) + " / "
			+ std::to_string(data.book.normal) + " / " + std::to_string(data.book.special)
			+ " / " + std::to_string(data.book.total));
		medal_info_text.change_text((data.medalId ? std::to_string(data.medalId) : std::string("-")));
		for (size_t i = 0; i < medal_quest_texts.size(); i++)
		{
			if (i < data.medalQuests.size())
				medal_quest_texts[i].change_text(std::to_string(data.medalQuests[i]));
			else
				medal_quest_texts[i].change_text("");
		}

		// 2026-12-02 按原生083还原（SetMultiPetInfo@0x903ce7 末尾 SetState(this,1)）：
		// 收到宠物数据且有宠 → 默认展开宠物子窗（仅首次/当前无子窗时，不覆盖玩家手动切换）。
		const bool has_pet = !data.pets.empty() && data.pets[0].itemid != 0;
		if (has_pet && active_panel == SubPanel::NONE)
			active_panel = SubPanel::PET;

		// 2026-12-02：宠物/坐骑按钮按"有无"置灰（WZ四态帧齐备，原生sub_8FFE3B判据）。
		auto set_btn_state = [&](uint16_t id, Button::State st) {
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second) it->second->set_state(st);
		};
		const Button::State pet_st = has_pet ? Button::State::NORMAL : Button::State::DISABLED;
		const Button::State ride_st = (data.mount.id != 0) ? Button::State::NORMAL : Button::State::DISABLED;
		set_btn_state(Buttons::BtPet, pet_st);
		set_btn_state(Buttons::BtRide, ride_st);

		// 2026-12-02：道具子窗与宠物子窗并存（原生 OnCreate@0x8ff1ae 用独立CUIWnd子对象）。
		// show_right_window(:953) 定义了从未调用→item_enabled恒false→道具浮层永不显示。
		// 道具数据到位即显示（右侧浮层，与 active_panel 独立，不互斥）。
		if (!data.equips.empty())
			item_enabled = true;
	}

	void UICharInfo::show_subpanel(SubPanel panel)
	{
		// toggle：点当前已开的子窗则收起
		active_panel = (active_panel == panel) ? SubPanel::NONE : panel;
		hovered_slot = -1;
		UI::get().clear_tooltip(Tooltip::Parent::ITEMINVENTORY);
	}

	void UICharInfo::draw_pet_panel(float inter) const
	{
		if (panel_bg_pet.width() > 0) panel_bg_pet.draw(position, inter);
		// 2026-11-30：改为三只宠物 tab 切换——一次只画 pet_tab_index 选中的那只
		// （原生 BtPet1/2/3，MinMS UIUserInfo 同款单套显示）。右侧信息 y=210 起，
		// 避开顶部 tab 按钮 y=179..206 的交叠带。
		const size_t i = pet_tab_index < pet_name_texts.size() ? pet_tab_index : 0;
		const bool has_pet = i < full_data.pets.size() && full_data.pets[i].itemid != 0;
		if (has_pet)
		{
			Point<int16_t> base = position + Point<int16_t>(110, 210);
			pet_name_texts[i].draw(base);
			pet_level_texts[i].draw(base + Point<int16_t>(0, 15));
			const ItemData& pdata = ItemData::get(full_data.pets[i].itemid);
			if (pdata)
			{
				Texture picon = pdata.get_icon(false);
				if (picon.width() > 0)
					picon.draw(DrawArgument(position + Point<int16_t>(40, 210)));
			}
			// 2026-12-02：宠物装备图标（数据 full_data.pets[i].equipItemid 已解析，
			// 原生 CUIUserInfo SetPetInfo 有渲染，本端此前仅用本体icon）。叠在本体右下。
			const int32_t equip = full_data.pets[i].equipItemid;
			if (equip > 0)
			{
				const ItemData& edata = ItemData::get(equip);
				Texture eicon = edata.get_icon(false);
				if (eicon.width() > 0)
					eicon.draw(DrawArgument(position + Point<int16_t>(62, 232)));
			}
		}
		else
		{
			// 空态：该 tab 对应的宠物不存在时保持可见"-"，不整片空白。
			Text empty(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::DARKGREY, "-");
			empty.draw(position + Point<int16_t>(110, 210));
		}
	}

	void UICharInfo::draw_mount_panel(float inter) const
	{
		if (panel_bg_mount.width() > 0) panel_bg_mount.draw(position, inter);
		// backgrnd5(275x361) 下半：「种类/等级/经验值/疲劳度」标签烘焙在 y≈290/310，
		// 值画右侧空栏：种类值 x≈110,y≈290；经验值 x≈270,y≈290；等级值 x≈110,y≈310；疲劳度 x≈270,y≈310。
		// 有坐骑时在左侧预览区画道具图标（非完整骑乘合并）。
		if (full_data.mount.id != 0)
		{
			const ItemData& mid = ItemData::get(full_data.mount.id);
			if (mid)
			{
				Texture icon = mid.get_icon(false);
				if (icon.width() > 0)
					icon.draw(DrawArgument(position + Point<int16_t>(40, 220)));
			}
		}
		// 原生 backgrnd5(275x361) 底部四个烘焙标签（orange-wz 导 PNG 实测，见
		// ui/_ref/backgrnd5_native.png）：种类(6-53,y292-307) / 等级(6-53,y310-325)
		// 在左列，经验值(138-185,y292-307) / 疲劳度(138-185,y310-325) 在右列。
		// 值必须画在各标签右侧空栏：种类/等级 x≈56、经验/疲劳 x≈188；
		// 旧代码把两行都画在 x=110（压在标签/空白分界），且把 种类+等级 并一行、
		// 经验+疲劳 并一行 → 与四标签两列布局不符。按原生四格拆开对齐。
		mount_info_text.draw(position + Point<int16_t>(56, 293));   // 种类（值）
		mount_exinfo_text.draw(position + Point<int16_t>(56, 311)); // 等级（值）
		mount_exp_text.draw(position + Point<int16_t>(188, 293));   // 经验值（值）
		mount_tired_text.draw(position + Point<int16_t>(188, 311)); // 疲劳度（值）
	}

	void UICharInfo::draw_wish_panel(float inter) const
	{
		Point<int16_t> org = position + panel_offset;
		if (panel_bg_wish.width() > 0) panel_bg_wish.draw(org, inter);
		// backgrnd3 三空槽：图标(x≈8) + 名称(x≈52)；悬浮由 send_cursor 弹 tooltip。
		for (size_t i = 0; i < wish_views.size(); i++)
		{
			const ItemSlotView& v = wish_views[i];
			int16_t y = static_cast<int16_t>(24 + i * 44);
			if (v.icon.width() > 0) v.icon.draw(DrawArgument(org + Point<int16_t>(8, y)));
			v.name.draw(org + Point<int16_t>(52, y + 2));
		}
	}

	void UICharInfo::draw_item_panel(float inter) const
	{
		Point<int16_t> org = position + panel_offset;
		if (panel_bg_item.width() > 0) panel_bg_item.draw(org, inter);
		// backgrnd4 三空槽：他人装备图标(x≈8) + 名称(x≈52)；悬浮弹 item tooltip。
		for (size_t i = 0; i < item_views.size(); i++)
		{
			const ItemSlotView& v = item_views[i];
			int16_t y = static_cast<int16_t>(24 + i * 44);
			if (v.icon.width() > 0) v.icon.draw(DrawArgument(org + Point<int16_t>(8, y)));
			v.name.draw(org + Point<int16_t>(52, y + 2));
		}
	}

	void UICharInfo::draw_medal_panel(float inter) const
	{
		if (panel_bg_medal.width() > 0) panel_bg_medal.draw(position, inter);
		// backgrnd7(275x404) 下半：「手册名/总卡片/一般/特殊/佩戴中/总勋章数/获得过的勋章」标签由资源烘焙。
		// 旧值 book_info_text@(150,205) 压在中文标签上（用户图5「一般 .I Nor 特殊 Special」重叠即此）→
		// 改为把数值画在标签右侧空栏：手册名/总卡片值 x≈150,y≈210/225；佩戴中/总勋章数 x≈150,y≈310/330。
		book_info_text.draw(position + Point<int16_t>(150, 210));
		medal_info_text.draw(position + Point<int16_t>(150, 330));
		for (size_t i = 0; i < medal_quest_texts.size() && i < 12; i++)
			medal_quest_texts[i].draw(position + Point<int16_t>(110, static_cast<int16_t>(350 + i * 15)));
		// 空态（Admin 无勋章任务）：避免列表整片空白
		if (full_data.medalQuests.empty())
		{
			Text empty(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::DARKGREY, "-");
			empty.draw(position + Point<int16_t>(110, 350));
		}
	}

	void UICharInfo::draw_fame_arrows() const
	{
		// 运行时 IMG 无独立人气箭头节点，程序化绘制两个灰框按钮（↑加人气/↓减人气）。
		// 正确端（个人请报框.png，r04 量取权威）：按钮 x=232..246 / x=249..263，人气行 y=113..127（14×14）。
		// 旧值 x=158 偏左约 74px；上轮 x=239 又与参照左边界差 7px。本轮对齐 r04 权威值 232/249。
		// 浅灰底 + 深灰描边 + 黑色 ▲/▼ 字形，保证浅色字段底上清晰可见且语义正确（非纯色块）。
		const int16_t ay = 113;
		Point<int16_t> b1 = position + Point<int16_t>(232, ay);
		Point<int16_t> b2 = position + Point<int16_t>(249, ay);
		// 边框（深灰）+ 内底（浅灰）
		ColorBox(14, 14, Color(0x808080FFu), 1.0f).draw(DrawArgument(b1));
		ColorBox(14, 14, Color(0x808080FFu), 1.0f).draw(DrawArgument(b2));
		ColorBox(12, 12, Color(0xE8E8E8FFu), 1.0f).draw(DrawArgument(b1 + Point<int16_t>(1, 1)));
		ColorBox(12, 12, Color(0xE8E8E8FFu), 1.0f).draw(DrawArgument(b2 + Point<int16_t>(1, 1)));
		// ▲ / ▼ 三角（程序化像素三角，居中于按钮）
		Text up(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::BLACK, "^");
		Text dn(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::BLACK, "v");
		up.draw(position + Point<int16_t>(232 + 7, ay + 1));
		dn.draw(position + Point<int16_t>(249 + 7, ay + 1));
	}

	void UICharInfo::draw_subpanel(float inter) const
	{
		if (!has_full_data) return;
		switch (active_panel)
		{
			case SubPanel::PET:    draw_pet_panel(inter); break;
			case SubPanel::MOUNT:  draw_mount_panel(inter); break;
			case SubPanel::WISH:   draw_wish_panel(inter); break;
			case SubPanel::ITEM:   draw_item_panel(inter); break;
			case SubPanel::MEDAL:  draw_medal_panel(inter); break;
			case SubPanel::EXCLUDE:
				draw_exclude_panel(inter);
				break;
			default: break;
		}
	}

	void UICharInfo::store_excluded_items(int32_t cid, const std::vector<int32_t>& itemids)
	{
		// 按 cid 覆盖暂存（同一角色的多只宠物列表累积）。
		auto& store = excluded_store();
		auto& dst = store[cid];
		dst.insert(dst.end(), itemids.begin(), itemids.end());
	}

	std::vector<int32_t> UICharInfo::excluded_items(int32_t cid)
	{
		auto& store = excluded_store();
		auto it = store.find(cid);
		return it == store.end() ? std::vector<int32_t>() : it->second;
	}

	std::unordered_map<int32_t, std::vector<int32_t>>& UICharInfo::excluded_store()
	{
		static std::unordered_map<int32_t, std::vector<int32_t>> s_store;
		return s_store;
	}

	bool UICharInfo::send_icon(const Icon& icon, Point<int16_t> cursor_position)
	{
		// 2026-12-09: 排除道具子窗可编辑——把道具图标拖进来即加入自己宠物的排除表。
		// 原生 MinMS UIEquipInventory.cpp:486-493 是点屏添加，本端个人情报窗改为拖入。
		// 只对 EXCLUDE 子窗激活 + 真实道具图标(itemId>0, tab!=NONE)生效，其它情况
		// 交回基类（return true 吞掉，保持原拖拽路由不变）。
		if (active_panel != SubPanel::EXCLUDE)
			return true;
		const int32_t item_id = icon.get_item_id();
		if (item_id <= 0 || icon.get_inventory_tab() == InventoryType::Id::NONE)
			return true;
		const Point<int16_t> hit = icon.get_drag() ? icon.get_drag_drop_point(cursor_position) : cursor_position;
		if (!is_in_range(hit))
			return true;

		// 目标cid必须是自己（排除表是自己的宠物设置，不能替他人设置）。
		const Player& self = Stage::get().get_player();
		if (target_cid != self.get_oid())
			return true;
		int32_t pet_uid = 0;
		for (uint8_t i = 0; i < 3; ++i)
		{
			const PetLook& pet = self.get_pet(i);
			if (pet.get_itemid() > 0 && pet.get_uniqueid() > 0)
			{
				pet_uid = pet.get_uniqueid();
				break;
			}
		}
		if (pet_uid <= 0)
			return true;

		std::vector<int32_t> list = excluded_items(target_cid);
		if (std::find(list.begin(), list.end(), item_id) != list.end())
			return true; // 已排除，不重复添加
		list.push_back(item_id);
		PetExcludeItemsPacket(pet_uid, list).dispatch();
		store_excluded_items(target_cid, list); // 本地即时回显
		return true;
	}

	void UICharInfo::draw_exclude_panel(float inter) const
	{
		if (panel_bg_exclude.width() > 0) panel_bg_exclude.draw(position + panel_offset, inter);
		// 排除道具列表（backgrnd6 159x147 仅标题+空框）：动态行，每行显示 itemid/名称；无数据显示空态。
		Point<int16_t> org = position + panel_offset;
		std::vector<int32_t> items = excluded_items(target_cid);
		if (items.empty())
		{
			Text empty(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::DARKGREY, "无排除道具");
			empty.draw(org + Point<int16_t>(12, 30));
			return;
		}
		for (size_t i = 0; i < items.size() && i < 6; i++)
		{
			const ItemData& idata = ItemData::get(items[i]);
			Text line(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
				idata ? idata.get_name() : std::to_string(items[i]));
			line.draw(org + Point<int16_t>(12, static_cast<int16_t>(24 + i * 18)));
		}
	}
}