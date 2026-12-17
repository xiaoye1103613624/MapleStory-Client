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
#include "UIUserList.h"
#include "../../Graphics/Geometry.h"
#include "UICharInfo.h"
#include "UIChatBar.h"
#include "UIAllianceGrade.h"
#include "UIGuildBBS.h"
#include "UIMessenger.h"
#include "../../Net/Packets/MessengerPackets.h" // 2026-12-02 W-6
#include "../../Net/Packets/CashItemPackets.h" // 2026-12-02 W-4
#include "UINotice.h"
#include "UIMiscShells.h" // 2026-12-03 UIWhisperTargetDlg加好友模式
#include "UIPartySearch.h"
#include "../UI.h"
#include "../../IO/Components/MapleButton.h"
#include "../../IO/Components/TwoSpriteButton.h"
#include "../../Configuration.h"
#include "../../Character/AllianceModel.h"
#include "../../Character/BuddyListModel.h"
#include "../../Character/GuildModel.h"
#include "../../Character/Job.h"
#include "../../Character/PartyModel.h"
#include "../../Gameplay/Stage.h"
#include "../../Net/Packets/AlliancePackets.h"
#include "../../Net/Packets/BuddyPackets.h"
#include "../../Net/Packets/PartyPackets.h"
#include "../../Net/Packets/PartySearchPackets.h"
#include "../../Net/Packets/GuildPackets.h"
#include "../../Net/Packets/MessagingPackets.h"
#include "../../Util/Locale.h"

#include <algorithm>
#include <cstring>
#include "../../Util/UiAssetResolve.h"
#include "../../Util/UiWindowOpen.h"
#include "../../Util/Misc.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// P0 好友/组员行区（相对 UserList 窗；复用家族页行高经验，像素精修挂后续）。
	static constexpr int16_t FRIEND_ROW_Y = 130;	// r3 oracle：分组行 112 + 行距 → 首行 130
	static constexpr int16_t FRIEND_ROW_H = 18;
	static constexpr int16_t FRIEND_MAX_ROWS = 7;
	static constexpr int16_t PARTY_ONLINE_Y = 106;	// r3 oracle：none 文本顶 y106
	static constexpr int16_t PARTY_OFFLINE_Y = 187;	// r3 oracle：none 文本顶 y187
	static constexpr int16_t PARTY_ROW_H = 18;
	static constexpr int16_t PARTY_ONLINE_ROWS = 3;
	static constexpr int16_t PARTY_OFFLINE_ROWS = 5;

	// 家族页行区（原生截图行带实测，evidence/guildpage/，tools/_measure_academy.py）：
	// 在线横幅 y111 / 列头 y139 / 行区 y157 起 2 行；离线横幅 y189 / 列头 y217 /
	// 行区须在列头之下（旧 GUILD_OFFLINE_Y=217 与列头同 y，成员字压在列头上）。
	// 2026-11-11：离线行起点改为 235（列头 217 + 行高约 18）。
	constexpr int16_t GUILD_ROW_H = 15;
	constexpr int16_t GUILD_ONLINE_ROWS = 2;
	constexpr int16_t GUILD_OFFLINE_ROWS = 5;
	constexpr int16_t GUILD_ONLINE_Y = 157;
	constexpr int16_t GUILD_OFFLINE_Y = 235;

	UIUserList::UIUserList(uint16_t t) : UIDragElement<PosUSERLIST>(Point<int16_t>(260, 20)), tab(t)
	{
		nl::node close = UiAssetResolve::close_btn();

		UserList = UiAssetResolve::window("UserList");
		nl::node Main = UserList["Main"];

		if (!UiAssetResolve::usable(Main) && !UserList["backgrnd"])
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		if (!Main)
			Main = UserList;

		load_blacklist(); // v83 CConfig::LoadBlackList：恢复本地拒绝列表

		// backgrnd / backgrnd2 / backgrnd3 是三张**互斥**的底：同为 312x389、不透明占比各
		// .988、无整行全透明，原生按页签族只画其中一张。以前在这里 emplace 进 sprites，
		// 就和 change_tab() 里按页签选的 background 同点叠了两张全不透明底 —— 后画的整张
		// 盖掉先画的，页签一换看到的永远是 background 那张。逐页签实测（meanSAD，越低越像，
		// 见 evidence/r27-oracle/README.md）：好友=backgrnd3 11.6、家族联盟=backgrnd2 7.6、
		// 组员/拒绝=backgrnd。底改由 change_tab() 单张选画。

		if (close)
			buttons[Buttons::BT_CLOSE] = std::make_unique<MapleButton>(close, Point<int16_t>(288, 4));

		nl::node taben = Main["Tab"]["enabled"];
		nl::node tabdis = Main["Tab"]["disabled"];

		// 页签条落位：oracle 锚 = Tab/enabled/0 在原生帧上的 (4,23)，五格相对锚
		// x = 0 / 31 / 62 / 92 / 145，y = 0 / -1 / -1 / 0 / -1。原生五格依次是
		// 好友 组员 家族 家族联盟 拒绝列表 —— 原先只接了前四格，「拒绝列表」错拿了
		// 3 号（家族联盟）的美术，第三格（家族）被当成 BossParty 页用。
		static const Point<int16_t> TAB_POS[5] = {
			Point<int16_t>(4, 23),
			Point<int16_t>(35, 22),
			Point<int16_t>(66, 22),
			Point<int16_t>(96, 23),
			Point<int16_t>(149, 22)
		};

		// 2026-12-04 回归原生：IDA CUIUserList::OnCreate@0x919b73 用单个CCtrlTab直接吃
		// UserList/Tab enabled/disabled 纯文字帧，无 Item/New 立体底板。
		// 12-02 的"带背景页签"改动把51/52px宽字塞进34px底板→叠字回归，已撤销。
		auto make_tab = [&](uint16_t id, uint8_t index)
		{
			if (tabdis[index] && taben[index])
				buttons[id] = std::make_unique<TwoSpriteButton>(tabdis[index], taben[index], TAB_POS[index]);
		};

		make_tab(Buttons::BT_TAB_FRIEND, 0);
		make_tab(Buttons::BT_TAB_PARTY, 1);
		make_tab(Buttons::BT_TAB_GUILD, 2);
		make_tab(Buttons::BT_TAB_UNION, 3);
		make_tab(Buttons::BT_TAB_BLACKLIST, 4);

		// 正确端 tab 激活粉底（oracle 逐像素重建，独立 atlas，避免与 nlnx id 冲突）。
		for (uint8_t i = 0; i < 5; i++)
			tab_pink[i].load(TAB_PINK_ATLAS_BASE + i, {
				"assets/userlist_tab_pink/tab_pink_" + std::to_string(i) + ".png",
			});

		// Party Tab
		nl::node Party = Main["Party"];
		nl::node PartySearch = Party["PartySearch"];

		party_tab = Tab::PARTY_MINE;
		party_title = Party["title"];

		for (size_t i = 0; i <= 4; i++)
			party_mine_grid[i] = UserList["Sheet2"][i];

		party_mine_name = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK, "", 0);
		bind_text(party_mine_name, "userlist.none");

		nl::node party_taben = Party["Tab"]["enabled"];
		nl::node party_tabdis = Party["Tab"]["disabled"];

		auto try_btn = [&](uint16_t id, nl::node src)
		{
			if (src)
				buttons[id] = std::make_unique<MapleButton>(src);
		};

		try_btn(Buttons::BT_PARTY_CREATE, Party["BtPartyMake"]);
		try_btn(Buttons::BT_PARTY_INVITE, Party["BtPartyInvite"]);
		try_btn(Buttons::BT_PARTY_LEAVE, Party["BtPartyOut"]);
		try_btn(Buttons::BT_PARTY_SETTINGS, Party["BtPartySettings"]);

		auto deactivate = [&](uint16_t id)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_active(false);
		};

		deactivate(Buttons::BT_PARTY_CREATE);
		deactivate(Buttons::BT_PARTY_INVITE);
		deactivate(Buttons::BT_PARTY_LEAVE);
		deactivate(Buttons::BT_PARTY_SETTINGS);

		if (party_tabdis["0"] && party_taben["0"])
			buttons[Buttons::BT_TAB_PARTY_MINE] = std::make_unique<TwoSpriteButton>(party_tabdis["0"], party_taben["0"]);
		if (party_tabdis["1"] && party_taben["1"])
			buttons[Buttons::BT_TAB_PARTY_SEARCH] = std::make_unique<TwoSpriteButton>(party_tabdis["1"], party_taben["1"]);
		deactivate(Buttons::BT_TAB_PARTY_MINE);
		deactivate(Buttons::BT_TAB_PARTY_SEARCH);

		party_search_grid[0] = PartySearch["partyName"];
		party_search_grid[1] = PartySearch["request"];
		party_search_grid[2] = PartySearch["table"];

		try_btn(Buttons::BT_PARTY_SEARCH_LEVEL, PartySearch["BtPartyLevel"]);
		deactivate(Buttons::BT_PARTY_SEARCH_LEVEL);

		int16_t party_x = 243;
		int16_t party_y = 114;
		int16_t party_height = party_y + 168;
		int16_t party_unitrows = 6;
		int16_t party_rowmax = 6;
		party_slider = Slider(Slider::Type::DEFAULT_SILVER, Range<int16_t>(party_y, party_height), party_x, party_unitrows, party_rowmax, [](bool) {});

		// Buddy Tab
		nl::node Friend = Main["Friend"];

		friend_tab = Tab::FRIEND_ALL;
		if (Friend["title"])
			friend_sprites.emplace_back(Friend["title"]);
		if (Friend["CbCondition"]["text"])
			friend_sprites.emplace_back(Friend["CbCondition"]["text"]);
		if (UserList["line"])
			friend_sprites.emplace_back(UserList["line"], DrawArgument(Point<int16_t>(132, 115), Point<int16_t>(230, 0)));

		// r3：Angel 083 好友页没有组折叠按钮控件（OnCreate 无创建；组展开/收起
		// 在 CTabFriend::OnClick 里翻 CTabFriend+20 标志位），不再绑定 img 残留节点。
		deactivate(Buttons::BT_FRIEND_GROUP_0);

		for (size_t i = 0; i <= 3; i++)
			friend_grid[i] = UserList["Sheet1"][i];

		std::string text = "(" + std::to_string(friend_count) + std::string("/") + std::to_string(friend_total) + std::string(")");
		friends_online_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, text, 0);

		// get_cur_location() 那半截在本窗体生命周期内恒定（换世界是重建窗体，重走 ctor），
		// 所以走带值的绑定档位，占位符留在模板里，切语言时只换前缀不动位置名。
		friends_cur_location = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::LIGHTGREY, "", 0);
		bind_text(friends_cur_location, "userlist.cur_location", get_cur_location());
		friends_name = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, "", 0);
		bind_text(friends_name, "userlist.none");
		friends_group_name = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "", 0);
		bind_text(friends_group_name, "userlist.default_group");

		// 「增加朋友 / 增加群」横排：BtAddGroup 在原生帧上实测 (68,77) agree=1.000；
		// 两张钮同为 65x18，帧上两者之间空 65..67 三列 ⇒ BtAddFriend 落 (0,77)。
		auto try_btn_at = [&](uint16_t id, nl::node src, Point<int16_t> pos)
		{
			if (src)
				buttons[id] = std::make_unique<MapleButton>(src, pos);
		};

		// oracle / 好友列表框.png：BtAddFriend mae=0 @(1,77)，BtAddGroup @(68,77)。
		try_btn_at(Buttons::BT_FRIEND_ADD, Friend["BtAddFriend"], Point<int16_t>(5, 81));
		try_btn_at(Buttons::BT_FRIEND_ADD_GROUP, Friend["BtAddGroup"], Point<int16_t>(72, 81));
		// r3：Angel 083 好友页仅 11 钮（OnCreate 立即数 @0x919b73）：顶部
		// BtAddFriend(5,81)/BtAddGroup(72,81)/BtShowOnline(232,81) + 底栏 8 钮。
		// BtPlusFriend/BtMessenger/BtSheetIClose/TapShowAll/TapShowOnline 均为
		// img 残留节点、原生不创建（R6：节点存在 ≠ 原生使用），一律不绑定。
		deactivate(Buttons::BT_FRIEND_EXPAND);
		deactivate(Buttons::BT_FRIEND_MESSENGER);
		deactivate(Buttons::BT_TAB_FRIEND_ALL);
		deactivate(Buttons::BT_TAB_FRIEND_ONLINE);

		int16_t friends_x = 243;
		int16_t friends_y = 115;
		int16_t friends_height = friends_y + 148;
		int16_t friends_unitrows = 6;
		int16_t friends_rowmax = 6;
		friends_slider = Slider(Slider::Type::DEFAULT_SILVER, Range<int16_t>(friends_y, friends_height), friends_x, friends_unitrows, friends_rowmax, [](bool) {});

		// Blacklist tab
		nl::node BlackList = Main["BlackList"];

		blacklist_title = BlackList["base"];

		for (size_t i = 0; i < 3; i++)
			blacklist_grid[i] = UserList["Sheet6"][i];

		blacklist_name = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK, "", 0);
		bind_text(blacklist_name, "userlist.none");

		try_btn(Buttons::BT_BLACKLIST_ADD, BlackList["BtAdd"]);
		try_btn(Buttons::BT_BLACKLIST_DELETE, BlackList["BtDelete"]);
		// 083 原生拒绝列表只有 BtAdd/BtDelete 两钮，无「个人/公会」子页签
		// （正确端截图 + MinMS UIUserList.h:28-34 五 Tab 佐证）；旧自造 TapShow* 死绑定已删。
		deactivate(Buttons::BT_BLACKLIST_ADD);
		deactivate(Buttons::BT_BLACKLIST_DELETE);

		// Guild Tab（家族页 = 共用窗第 3 页签，2026-11-07 续作）。
		// 资源节点与坐标来自运行时 UI.nx 的 UIWindow.img/UserList/Guild/GuildInfo
		// 与原生截图行带实测（docs/features/social-loop-audit-2026-11/evidence/guildpage/）。
		// 数据统一读 GuildModel（登录时 s9 0x1A 全量下发即写入），不再依赖 UIGuild 浮窗实例。
		nl::node GI = Main["Guild"]["GuildInfo"];

		guild_notice_bar = GI["guildinfo6"];		// 282x20 公告白条 @(12,78)
		guild_online_banner = GI["guildinfo0"];	// 281x27 在线家族横幅 @(12,111)
		guild_offline_banner = GI["guildinfo1"];	// 281x27 离线家族横幅 @(12,189)
		guild_col_header = GI["guildinfo7"];		// 281x18 列头 @(12,139)/(12,217)
		guild_notice_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, "");
		guild_none_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, "");
		bind_text(guild_none_text, "guild.page_none");

		auto gi_btn = [&](uint16_t id, const char* name, Point<int16_t> pos)
		{
			if (GI[name])
				buttons[id] = std::make_unique<MapleButton>(GI[name], pos);
		};

		gi_btn(Buttons::BT_GUILD_NOTICE, "Btnotice", Point<int16_t>(287, 80));
		// 底栏将被 bind_runtime_assets() 的 guild_grid(6/77/156/226 × 316/333/360) 覆盖。
		gi_btn(Buttons::BT_GUILD_INVITE, "BtInvite", Point<int16_t>(6, 316));
		gi_btn(Buttons::BT_GUILD_RANKUP, "BtUp", Point<int16_t>(6, 333));
		gi_btn(Buttons::BT_GUILD_WITHDRAW, "BtWithdraw", Point<int16_t>(77, 316));
		gi_btn(Buttons::BT_GUILD_RANKDOWN, "BtDown", Point<int16_t>(77, 333));
		gi_btn(Buttons::BT_GUILD_WHO, "BtWhere", Point<int16_t>(156, 316));
		gi_btn(Buttons::BT_GUILD_KICK, "BtKick", Point<int16_t>(156, 333));
		gi_btn(Buttons::BT_GUILD_WHISPER, "BtWhisper", Point<int16_t>(226, 316));
		gi_btn(Buttons::BT_GUILD_CHAT, "BtChat", Point<int16_t>(226, 333));
		gi_btn(Buttons::BT_GUILD_BBS, "BtGuildBBS", Point<int16_t>(77, 360));
		gi_btn(Buttons::BT_GUILD_PARTYINVITE, "BtPartyInvite", Point<int16_t>(156, 360));
		gi_btn(Buttons::BT_GUILD_INFO, "BtInfo", Point<int16_t>(226, 360));
		set_guild_buttons(false);

		// 2026-11-08：按运行时节点树补齐五页签资源与按钮（覆盖上面几处旧命名绑定）。
		bind_runtime_assets();

		change_tab(tab);

		dimension = Point<int16_t>(276, 390);
		if (Main["backgrnd"])
		{
			Point<int16_t> d = Texture(Main["backgrnd"]).get_dimensions();
			if (d.x() > 0 && d.y() > 0)
				dimension = d;
		}

		center_if_position_unset(dimension);
	}

	// 2026-12-02：页签 glyph 叠画落位（与 ctor TAB_POS 同源）。
	static Point<int16_t> userlist_tab_pos(uint8_t i)
	{
		static const Point<int16_t> POS[5] = {
			Point<int16_t>(4, 23), Point<int16_t>(35, 22), Point<int16_t>(66, 22),
			Point<int16_t>(96, 23), Point<int16_t>(149, 22)
		};
		return i < 5 ? POS[i] : Point<int16_t>(0, 0);
	}

	// 2026-12-09按083复刻：五页签九宫格底板。资源=UI/Basic.img/Tab
	// (left0/1 6px + middle0/1 13px可拉伸 + right0/1 12px)，按TAB_POS与文字帧宽铺底。
	// 2026-12-09纠正：083 5窗页签用 UserList/Tab/enabled|disabled 纯文字帧（白字/粉字，
	// orange-wz 实测 enabled/0 为27x15白字透明底），无独立底板；背包tab同款机制。
	// 此前误画 Basic.img/Tab 蓝灰九宫格(#CCDDEE/#335577)导致页签蓝灰条，与083不符——移除。
	void UIUserList::draw_tab_baselines() const
	{
		// 2026-12-14：按 Angel CUIUserList 三张互斥底逐页签单张绘制，见 change_tab()。
		// 页内九宫格/色区由 party0..5 / friend0..6 / guildinfo0..7 / blacklist0..2
		// 各自贴图烘焙，无需额外自绘底板。保留此入口供后续 oracle 量测挂点，
		// 当前为空实现是刻意行为（非遗漏）。
	}

	void UIUserList::draw_active_tab_baseline() const
	{
		// 正确端 oracle 帧：激活页签 = 粉底白字；粉底矩形比文字帧外扩约 1px。
		// 纹理从 native_friend_tab.png 逐像素重建（纵向渐变、横向均匀），
		// 各格按 TAB_POS + 1px outset 落位，绘制在按钮之前让文字帧叠上。
		uint8_t index;
		switch (tab)
		{
			case Tab::FRIEND:    index = 0; break;
			case Tab::PARTY:     index = 1; break;
			case Tab::GUILD:     index = 2; break;
			case Tab::UNION:     index = 3; break;
			case Tab::BLACKLIST: index = 4; break;
			default: return;
		}
		if (!tab_pink[index].is_valid())
			return;
		const Point<int16_t> p = userlist_tab_pos(index);
		// 粉底比文字帧上/左各外扩 1px（oracle: 文字帧 27x15@(4,23)，粉底 28x17@(3,21)）。
		const int16_t w = tab_pink[index].width();
		const int16_t h = tab_pink[index].height();
		tab_pink[index].draw(position + Point<int16_t>(p.x() - 1, p.y() - 2), w, h);
	}

	void UIUserList::draw(float alpha) const
	{
		UIElement::draw_sprites(alpha);

		background.draw(position);

		// 2026-12-14：正确端激活页签粉底（先画底，再让 Tab 文字帧叠上）。
		draw_active_tab_baseline();

		// 五个页签共用同一个壳，按当前页签只画一套页内件（旧代码引用 Sheet1/2/6、
		// title/base 等不存在的节点，恒为空，只剩一个硬编码 Text("none")）。
		if (tab == Tab::FRIEND)
			draw_friend_tab(alpha);
		else if (tab == Tab::PARTY)
			draw_party_tab(alpha);
		else if (tab == Tab::GUILD)
			draw_guild_tab(alpha);
		else if (tab == Tab::UNION)
			draw_union_tab(alpha);
		else if (tab == Tab::BLACKLIST)
			draw_blacklist_tab(alpha);

		UIElement::draw_buttons(alpha);

	}

	void UIUserList::update()
	{
		UIElement::update();

		if (tab == Tab::FRIEND)
		{
			for (Sprite sprite : friend_sprites)
				sprite.update();

			// P0：好友计数/分组文案从 BuddyListModel 同步（handler 只写模型）。
			const BuddyListData& bl = BuddyListModel::get().data();
			const int32_t cap = bl.capacity > 0 ? bl.capacity : 25;
			// Angel CTabFriend::Draw 计数 = ZXString::Format(SP_2081_D_D, online, total)，
			// 格式串 D_D = "%d/%d"（无括号）；oracle native_friend_tab.png 同为 "0/25"。
			const std::string cnt = std::to_string(bl.buddies.size())
				+ "/" + std::to_string(cap);
			if (friend_count_text.get_text() != cnt)
				friend_count_text.change_text(cnt);

			int online_n = 0;
			for (const auto& b : bl.buddies)
				if (b.online)
					online_n++;
			const std::string grp = Locale::text("userlist.friend_group")
				+ "(" + std::to_string(online_n) + "/" + std::to_string(bl.buddies.size()) + ")";
			if (friend_group_text.get_text() != grp)
				friend_group_text.change_text(grp);

			// 「目前位置 - <地图名>」随换图刷新（仅 mapid 变化时查一次 String.nx）。
			const int32_t mapid = Stage::get().get_mapid();
			if (mapid != friend_location_mapid)
			{
				friend_location_mapid = mapid;
				const std::string loc = Locale::text("userlist.location") + " - " + get_cur_location();
				if (friend_location_text.get_text() != loc)
					friend_location_text.change_text(loc);
			}
		}
		else if (tab == Tab::PARTY)
		{
			const Party& p = PartyModel::get().data();
			int online_n = 0;
			int total_n = 0;
			for (const auto& m : p.members)
			{
				if (m.id == 0)
					continue;
				total_n++;
				if (m.online)
					online_n++;
			}
			const int offline_n = total_n - online_n;
			const std::string on = std::to_string(online_n) + "/" + std::to_string(total_n);
			const std::string off = std::to_string(offline_n) + "/" + std::to_string(total_n);
			if (party_online_count_text.get_text() != on)
				party_online_count_text.change_text(on);
			if (party_offline_count_text.get_text() != off)
				party_offline_count_text.change_text(off);
		}
		else if (tab == Tab::GUILD)
		{
			// 家族回包只写 GuildModel；页签可能在回包之后才打开，故每帧把公告
			// 同步进 Text（仅在内容变化时重建布局，避免逐帧重排字形）。
			const GuildData& g = GuildModel::get().data();
			const std::string notice = g.notice.empty()
				? Locale::text("guild.notice_none") : g.notice;

			if (guild_notice_text.get_text() != notice)
				guild_notice_text.change_text(notice);

			// 2026-12-09按083复刻：家族在线/离线计数动态刷新（此前写死[0/0]从不更新）。
			int online_n = 0;
			for (const auto& m : g.members) if (m.online) ++online_n;
			const int offline_n = static_cast<int>(g.members.size()) - online_n;
			const std::string on = "[" + std::to_string(online_n) + "/" + std::to_string(g.capacity) + "]";
			const std::string off = "[" + std::to_string(offline_n) + "/" + std::to_string(g.capacity) + "]";
			if (guild_online_count_text.get_text() != on)
				guild_online_count_text.change_text(on);
			if (guild_offline_count_text.get_text() != off)
				guild_offline_count_text.change_text(off);
			// 083 CTabGuild::Draw: 第二组计数=页码[页/总页]，每页20人；空态(0-1)/20+1=1。
			const int on_pages = (online_n <= 0) ? 1 : (online_n - 1) / 20 + 1;
			const int off_pages = (offline_n <= 0) ? 1 : (offline_n - 1) / 20 + 1;
			const std::string onpg = "[" + std::to_string(on_pages) + "/" + std::to_string(on_pages) + "]";
			const std::string offpg = "[" + std::to_string(off_pages) + "/" + std::to_string(off_pages) + "]";
			if (guild_online_page_text.get_text() != onpg)
				guild_online_page_text.change_text(onpg);
			if (guild_offline_page_text.get_text() != offpg)
				guild_offline_page_text.change_text(offpg);
		}
		else if (tab == Tab::BLACKLIST)
		{
			// r3：拒绝列表计数（容量 26，oracle 帧「0/26」）。
			const std::string cnt =
				std::to_string(blacklist_names.size()) + "/26";
			if (blacklist_count_text.get_text() != cnt)
				blacklist_count_text.change_text(cnt);
		}
		else if (tab == Tab::UNION)
		{
			const AllianceData& a = AllianceModel::get().data();
			const std::string notice = a.notice.empty()
				? Locale::text("guild.notice_none") : a.notice;
			if (union_notice_text.get_text() != notice)
				union_notice_text.change_text(notice);

			int online_n = 0;
			for (const auto& m : a.members)
				if (m.online)
					online_n++;
			const std::string cnt = "[" + std::to_string(online_n) + "/"
				+ std::to_string(a.members.size()) + "]";
			if (union_count_text.get_text() != cnt)
				union_count_text.change_text(cnt);
		}
	}

	void UIUserList::load_blacklist()
	{
		// v83 CConfig::LoadBlackList@0x49e303：从本地配置读回，空格/非法名过滤。
		const std::string raw = Setting<BlackList>::get().load();
		blacklist_names.clear();
		size_t start = 0;
		while (start < raw.size() && blacklist_names.size() < BLACKLIST_CAPACITY)
		{
			const size_t comma = raw.find(',', start);
			const std::string name = raw.substr(start, comma == std::string::npos
				? std::string::npos : comma - start);
			if (!name.empty() && name.size() <= 12)
				blacklist_names.push_back(name);
			if (comma == std::string::npos)
				break;
			start = comma + 1;
		}
	}

	void UIUserList::save_blacklist() const
	{
		// v83 CConfig::SaveBlackList 对应：逗号分隔写回本地配置。
		std::string raw;
		for (size_t i = 0; i < blacklist_names.size(); ++i)
		{
			if (i) raw += ',';
			raw += blacklist_names[i];
		}
		Setting<BlackList>::get().save(raw);
	}

	int32_t UIUserList::self_guild_rank() const
	{
		// 玩家自身公会职位：从成员列表按 oid 取（s9 guildRank 1=会长,2=副会长,5=最低级；
		// GuildOperationHandler 管理操作要求 rank<=2）。找不到返回 6（视为无权限）。
		const int32_t self = Stage::get().get_player().get_oid();
		if (const GuildMember* m = GuildModel::get().find(self))
			return m->rank;
		return 6;
	}

	int32_t UIUserList::self_alliance_rank() const
	{
		// 联盟职位（s9 allianceRank 1=盟主,2=副盟主,5=最低级；
		// AllianceOperationHandler:68 要求 rank<=2）。找不到返回 6。
		const int32_t self = Stage::get().get_player().get_oid();
		if (const AllianceMember* m = AllianceModel::get().find(self))
			return m->alliance_rank;
		return 6;
	}

	void UIUserList::set_guild_buttons(bool on)
	{
		// r3：Angel 家族页空态是「4×3 按钮整组灰显仍可见」（oracle 家族帧），
		// 旧实现 set_active(false) 直接消失。灰显 = DISABLED（img 四态 disabled/0
		// 贴图齐全，UIElement::send_cursor 对 DISABLED 不派发 hover/click = 不可操作）。
		// Btnotice（右上笔形钮）不在灰显组 —— oracle 家族/联盟帧上常亮。
		static const uint16_t all[] = {
			Buttons::BT_GUILD_INVITE, Buttons::BT_GUILD_WITHDRAW, Buttons::BT_GUILD_KICK,
			Buttons::BT_GUILD_WHO, Buttons::BT_GUILD_WHISPER, Buttons::BT_GUILD_CHAT,
			Buttons::BT_GUILD_RANKUP, Buttons::BT_GUILD_RANKDOWN,
			Buttons::BT_GUILD_BBS, Buttons::BT_GUILD_PARTYINVITE, Buttons::BT_GUILD_INFO
		};

		for (uint16_t id : all)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(on ? Button::State::NORMAL : Button::State::DISABLED);
		}

		auto st_guild = [&](uint16_t id, bool enabled)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(enabled
					? Button::State::NORMAL : Button::State::DISABLED);
		};

		// 功能前置（s9 GuildOperationHandler 权威）：管理类按钮仅 rank<=2
		// （会长/副会长）可操作，普通成员灰掉，避免"点了被服务端拒"。
		// 邀请/踢人/升降职/公告属管理；退出/位置/悄悄话/对话/留言板/组队邀请/资料
		// 对所有成员开放。
		if (on)
		{
			const int32_t my_rank = self_guild_rank();
			const bool can_manage = my_rank <= 2;
			const int32_t self = Stage::get().get_player().get_oid();
			const GuildMember* m = guild_selected_cid > 0
				? GuildModel::get().find(guild_selected_cid) : nullptr;

			// 邀请不依赖行选中，管理权内常亮。
			st_guild(BT_GUILD_INVITE, can_manage);

			// 踢人：s9 Guild.expelMember 要求 initiator.rank < target.rank
			// （rank 数字越小职位越高），且不可踢自己 → 只能踢比自己低职位的成员。
			const bool target_kickable = m && m->id > 0 && m->id != self
				&& my_rank < m->rank;
			st_guild(BT_GUILD_KICK, can_manage && target_kickable);

			// 升降职：s9 GuildOperationHandler:213 case 0x0E —— newRank 必须 2..5，
			// 且 newRank<=2 时仅会长(rank==1)可设；客户端发 m.rank ± 1（夹到 2..5）。
			// 结合目标当前职位推导该方向是否会被服务端接受：
			//   升职 newRank = m.rank-1：m.rank>=2 才有意义，m.rank==2 需会长(新 rank=1→夹 2)；
			//   降职 newRank = m.rank+1：m.rank<=4 才有意义，m.rank==1 降为 2 需会长。
			const bool target_up = m && m->id > 0 && m->id != self
				&& m->rank >= 2 && (m->rank - 1 > 2 || my_rank == 1);
			const bool target_down = m && m->id > 0 && m->id != self
				&& m->rank <= 4 && (m->rank + 1 > 2 || my_rank == 1);
			st_guild(BT_GUILD_RANKUP, can_manage && target_up);
			st_guild(BT_GUILD_RANKDOWN, can_manage && target_down);
		}

		// Btnotice 笔形钮：会长/副会长可改公告（s9 case 0x10），普通成员灰掉。
		if (auto it = buttons.find(Buttons::BT_GUILD_NOTICE); it != buttons.end() && it->second)
			it->second->set_state(on && self_guild_rank() <= 2 ? Button::State::NORMAL : Button::State::DISABLED);
	}

	int32_t UIUserList::guild_row_at(Point<int16_t> cursorpos, bool* online_list) const
	{
		const Point<int16_t> rel = cursorpos - position;

		if (rel.x() < 12 || rel.x() > 292)
			return 0;

		const GuildData& g = GuildModel::get().data();
		auto hit = [&](bool online, int16_t y0, int16_t maxrows) -> int32_t
		{
			// 可见行数受限于绘制区（与 draw_guild_tab 共用同一组常量）。
			int16_t visible = 0;

			for (const auto& m : g.members)
				if (m.online == online && visible < maxrows)
					visible++;

			if (rel.y() < y0 || rel.y() >= y0 + visible * GUILD_ROW_H)
				return 0;

			const int16_t idx = (rel.y() - y0) / GUILD_ROW_H;
			int16_t i = 0;

			for (const auto& m : g.members)
			{
				if (m.online != online || i >= maxrows)
					continue;

				if (i == idx)
					return m.id;

				i++;
			}

			return 0;
		};

		if (int32_t id = hit(true, GUILD_ONLINE_Y, GUILD_ONLINE_ROWS))
		{
			if (online_list)
				*online_list = true;

			return id;
		}

		if (int32_t id = hit(false, GUILD_OFFLINE_Y, GUILD_OFFLINE_ROWS))
		{
			if (online_list)
				*online_list = false;

			return id;
		}

		return 0;
	}

	int32_t UIUserList::friend_row_at(Point<int16_t> cursorpos) const
	{
		const Point<int16_t> rel(
			static_cast<int16_t>(cursorpos.x() - position.x()),
			static_cast<int16_t>(cursorpos.y() - position.y()));

		if (rel.x() < 12 || rel.x() > 280)
			return 0;
		if (rel.y() < FRIEND_ROW_Y)
			return 0;

		const int16_t row = static_cast<int16_t>((rel.y() - FRIEND_ROW_Y) / FRIEND_ROW_H);
		if (row < 0 || row >= FRIEND_MAX_ROWS)
			return 0;

		const BuddyListData& bl = BuddyListModel::get().data();
		const bool show_online_only = (friend_tab == Tab::FRIEND_ONLINE);
		int16_t drawn = 0;

		for (const auto& b : bl.buddies)
		{
			if (show_online_only && !b.online)
				continue;
			if (drawn == row)
				return b.cid;
			if (++drawn >= FRIEND_MAX_ROWS)
				break;
		}

		return 0;
	}

	int32_t UIUserList::party_row_at(Point<int16_t> cursorpos) const
	{
		const Point<int16_t> rel(
			static_cast<int16_t>(cursorpos.x() - position.x()),
			static_cast<int16_t>(cursorpos.y() - position.y()));

		if (rel.x() < 12 || rel.x() > 280)
			return 0;

		const Party& p = PartyModel::get().data();

		auto hit = [&](bool online, int16_t rows_y, int16_t maxrows) -> int32_t
		{
			if (rel.y() < rows_y)
				return 0;

			const int16_t row = static_cast<int16_t>((rel.y() - rows_y) / PARTY_ROW_H);
			if (row < 0 || row >= maxrows)
				return 0;

			int16_t drawn = 0;
			for (const auto& m : p.members)
			{
				if (m.id == 0 || m.online != online)
					continue;
				if (drawn == row)
					return m.id;
				if (++drawn >= maxrows)
					break;
			}
			return 0;
		};

		if (int32_t id = hit(true, PARTY_ONLINE_Y, PARTY_ONLINE_ROWS))
			return id;
		return hit(false, PARTY_OFFLINE_Y, PARTY_OFFLINE_ROWS);
	}

	Cursor::State UIUserList::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 成员行不是 Button：点选只更新选中态，事件仍交回基类处理按钮/拖拽。
		// W1：顶层 tab 存 Tab::*（UNION=3 / BLACKLIST=4），禁止再跟 Buttons::BT_TAB_*
		// 比较——BT_TAB_BLACKLIST 仍为 3，会与 Tab::UNION 撞值导致拒绝列表行命中失效。
		if (clicked)
		{
			if (tab == Tab::GUILD)
			{
				if (int32_t cid = guild_row_at(cursorpos))
				{
					guild_selected_cid = cid;
					// 行选中变化 → 重算管理钮（升职前提随选中成员职位变化）。
					refresh_from_models();
				}
			}
			else if (tab == Tab::FRIEND)
			{
				if (int32_t cid = friend_row_at(cursorpos))
				{
					friend_selected_cid = cid;
					page_selected_row = cid;
					// 「对群」用当前选中好友的分组名（Angel StatusBar+3180）。
					if (const Buddy* b = BuddyListModel::get().find(cid))
						BuddyListModel::get().set_active_group(b->group);
					LOG(LOG_DEBUG, "UIUserList: friend select cid=" << cid);
					// r3：行选中变化 → 立即重算底栏行操作钮（Angel OnClick 同款联动）。
					update_friend_button_states();
				}
			}
			else if (tab == Tab::PARTY)
			{
				if (int32_t cid = party_row_at(cursorpos))
				{
					party_selected_cid = cid;
					page_selected_row = cid;
					// 行选中变化 → 重算队长专属钮（好友/联盟/黑名单均有同款联动）。
					update_party_button_states();
					LOG(LOG_DEBUG, "UIUserList: party select cid=" << cid);
				}
			}
			else if (tab == Tab::BLACKLIST)
			{
				if (int32_t row = blacklist_row_at(cursorpos))
				{
					blacklist_selected = (row == blacklist_selected) ? 0 : row;
					update_blacklist_button_states();
				}
			}
			else if (tab == Tab::UNION)
			{
				if (int32_t cid = union_row_at(cursorpos))
				{
					union_selected_cid = cid;
					page_selected_row = cid;
					update_union_button_states();
					LOG(LOG_DEBUG, "UIUserList: union select cid=" << cid);
				}
			}
		}

		return UIDragElement<PosUSERLIST>::send_cursor(clicked, cursorpos);
	}

	void UIUserList::draw_guild_tab(float) const
	{
		const GuildData& g = GuildModel::get().data();

		// 米色标题条烘焙在底图上，未入会时原生在其上写「没有参加的家族」。
		if (!g.in_guild())
			guild_none_text.draw(position + Point<int16_t>(115, 58));	// r3 oracle：文字起点 x115
		else
		{
			if (guild_notice_bar)
				guild_notice_bar.draw(position + Point<int16_t>(12, 78));

			guild_notice_text.draw(position + Point<int16_t>(16, 80));
		}

		auto draw_group = [&](bool online, const Texture& banner, int16_t banner_y,
			int16_t rows_y, int16_t maxrows, const Text& count, const Text& page)
		{
			if (banner)
				banner.draw(position + Point<int16_t>(12, banner_y));
			// 2026-12-09按083：人数计数@185 + 页码右对齐@261-w（CTabGuild::Draw nLeft=185/v74=261-v296）。
			count.draw(position + Point<int16_t>(185, banner_y + 5));
			page.draw(position + Point<int16_t>(261 - static_cast<int16_t>(page.width()), banner_y + 5));

			// 只画一张列头（guildinfo7）。guildinfo3/4 是第二套列头/分隔，
			// 叠在同行区上会「多画一层」（2026-11-11 用户家族页乱观感）。
			if (guild_col_header)
				guild_col_header.draw(position + Point<int16_t>(12, banner_y + 28));

			int16_t y = rows_y;
			int16_t drawn = 0;

			for (const auto& m : g.members)
			{
				if (m.online != online || drawn >= maxrows)
					continue;

				// 列文字起点由 guildinfo7 列头逐像素量得：名字 27 / 职业 114 /
				// 等级 179 / 地位 222（已含底图 x12 落位偏移）。
				const Color::Name cname = (m.id == guild_selected_cid)
					? Color::Name::TORCHRED : Color::Name::BLACK;
				Text name(Text::Font::A11M, Text::Alignment::LEFT, cname, m.name);
				name.draw(position + Point<int16_t>(27, y));

				Text job(Text::Font::A11M, Text::Alignment::LEFT, cname,
					Job(static_cast<uint16_t>(m.job)).get_name());
				job.draw(position + Point<int16_t>(114, y));

				Text lv(Text::Font::A11M, Text::Alignment::LEFT, cname, std::to_string(m.level));
				lv.draw(position + Point<int16_t>(179, y));

				const std::string rank = (m.rank >= 1 && m.rank <= 5)
					? g.rankTitles[m.rank - 1] : std::string();
				Text rk(Text::Font::A11M, Text::Alignment::LEFT, cname, rank);
				rk.draw(position + Point<int16_t>(222, y));

				y += GUILD_ROW_H;
				drawn++;
			}

			// 空态：正确端两组列表都有一行 "none"。
			if (drawn == 0)
				guild_none_row_text.draw(position + Point<int16_t>(27, rows_y));
		};

		// r3 oracle：在线家族横幅顶 y103（像素扫描 blue rows 103-130）。
		draw_group(true, guild_online_banner, 103, GUILD_ONLINE_Y, GUILD_ONLINE_ROWS,
			guild_online_count_text, guild_online_page_text);
		draw_group(false, guild_offline_banner, 189, GUILD_OFFLINE_Y, GUILD_OFFLINE_ROWS,
			guild_offline_count_text, guild_offline_page_text);
		guild_slider.draw(position);
	}

	void UIUserList::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed)
		{
			if (escape)
			{
				deactivate();
			}
			else if (keycode == KeyAction::Id::TAB)
			{
				// 五格顺序 = 原生页签条：好友 组员 家族 家族联盟 拒绝列表。
				static const uint8_t order[] = {
					Tab::FRIEND, Tab::PARTY, Tab::GUILD, Tab::UNION, Tab::BLACKLIST
				};

				for (uint8_t i = 0; i < 5; i++)
				{
					if (order[i] != tab)
						continue;

					change_tab(order[(i + 1) % 5]);
					break;
				}
			}
			else if (keycode == 'A' || keycode == 'a')
			{
				button_pressed(Buttons::BT_FRIEND_ADD);
			}
			else if (keycode == 'G' || keycode == 'g')
			{
				button_pressed(Buttons::BT_FRIEND_ADD_GROUP);
			}
			else if (keycode == 'C' || keycode == 'c')
			{
				button_pressed(Buttons::BT_PARTY_CREATE);
			}
			else if (keycode == 'I' || keycode == 'i')
			{
				button_pressed(Buttons::BT_PARTY_INVITE);
			}
			else if (keycode == 'L' || keycode == 'l')
			{
				button_pressed(Buttons::BT_PARTY_LEAVE);
			}
			else if (keycode == 'E' || keycode == 'e')
			{
				button_pressed(Buttons::BT_PARTY_SETTINGS);
			}
			else if (keycode == 'M' || keycode == 'm')
			{
				button_pressed(Buttons::BT_FRIEND_MESSENGER);
			}
			else if (keycode == 'P' || keycode == 'p')
			{
				button_pressed(Buttons::BT_TAB_PARTY_SEARCH);
			}
			else if (keycode == 'T' || keycode == 't')
			{
				// 2026-12-01：公会5段职衔编辑（服务端 GuildOperationHandler case 0x0D）。
				// 仅公会页签 + 会长(my_rank==1)可达；用 UIEnterString 物理键盘输入，
				// 5 段用 '|' 分隔，避免新增无资源的按钮贴图。
				if (tab == Tab::GUILD && self_guild_rank() == 1)
				{
					UI::get().emplace<UIEnterString>(u8"输入5段职衔（用 | 分隔，例：会长|副会长|精英|会员|见习）",
						[](std::string ranks) {
							std::string r[5]; int n = 0; std::string cur;
							for (size_t i = 0; i <= ranks.size(); ++i) {
								if (i == ranks.size() || (ranks[i] == '|' && n < 4)) { r[n++] = cur; cur.clear(); }
								else cur += ranks[i];
							}
							while (n < 5) r[n++].clear();
							GuildChangeRankTitlePacket(r[0], r[1], r[2], r[3], r[4]).dispatch();
							LOG(LOG_DEBUG, "UIUserList: GuildChangeRankTitle sent");
						}, 200, true);
				}
			}
			else if (keycode == 'W' || keycode == 'w')
			{
				// Angel SetWhisperTarget+StartChat：有名 → ChatBar 密语频道；无名 → 提示用物理键盘。
				// 禁止 emplace SoftKeyboard.img 软键盘弹窗。
				std::string pre;
				if (auto ci = UI::get().get_element<UICharInfo>())
					pre = ci->get_target_name();
				if (pre.empty())
				{
					if (const Buddy* b = BuddyListModel::get().find(friend_selected_cid))
						pre = b->name;
				}
				if (!pre.empty())
				{
					if (auto chat = UI::get().get_element<UIChatBar>())
						chat->set_whisper_target(pre);
					else
						UI::get().emplace<UIChatBar>()->set_whisper_target(pre);
				}
				else
				{
					auto chatbar = UI::get().get_element<UIChatBar>();
					if (!chatbar)
						chatbar = UI::get().emplace<UIChatBar>();
					if (chatbar)
					{
						chatbar->toggle_input(true);
						chatbar->show_message(Locale::text("whisper.hint_target").c_str(),
							UIChatBar::MessageType::YELLOW);
					}
				}
			}
		}
	}

	UIElement::Type UIUserList::get_type() const
	{
		return TYPE;
	}

	Button::State UIUserList::button_pressed(uint16_t buttonid)
	{
		// SoftKey 物理键口径：缺名/公告时展开 ChatBar + Locale 提示，禁止 SoftKeyboard 弹窗。
		auto guild_hint = [](const char* key)
		{
			const std::string msg = Locale::text(key);
			auto chatbar = UI::get().get_element<UIChatBar>();

			if (!chatbar)
				chatbar = UI::get().emplace<UIChatBar>();

			if (chatbar)
			{
				chatbar->toggle_input(true);
				chatbar->show_message(msg.c_str(), UIChatBar::MessageType::YELLOW);
			}
		};

		switch (buttonid)
		{
			case Buttons::BT_CLOSE:
				deactivate();
				break;
			case Buttons::BT_TAB_FRIEND:
				change_tab(Tab::FRIEND);
				return Button::State::PRESSED;
			case Buttons::BT_TAB_PARTY:
				change_tab(Tab::PARTY);
				return Button::State::PRESSED;
			case Buttons::BT_TAB_GUILD:
				change_tab(Tab::GUILD);
				return Button::State::PRESSED;
			case Buttons::BT_TAB_UNION:
				change_tab(Tab::UNION);
				return Button::State::PRESSED;
			case Buttons::BT_TAB_BLACKLIST:
				change_tab(Tab::BLACKLIST);
				return Button::State::PRESSED;
			case Buttons::BT_TAB_PARTY_MINE:
				change_party_tab(Tab::PARTY_MINE);
				return Button::State::PRESSED;
			case Buttons::BT_TAB_PARTY_SEARCH:
				change_party_tab(Tab::PARTY_SEARCH);
				// 顶层 UIWindow.img/PartySearch 独立壳（与页内嵌网格并存）
				open_window_gated<UIPartySearch>("PartySearch", "PartySearch");
				return Button::State::PRESSED;
			case Buttons::BT_PARTY_SEARCH_LEVEL:
			case Buttons::BT_PARTY_SEARCH_INVITE:
				LOG(LOG_DEBUG, "UIUserList: PartySearch entry → toggle UIPartySearch");
				open_window_gated<UIPartySearch>("PartySearch", "PartySearch");
				break;
			case Buttons::BT_TAB_FRIEND_ALL:
				change_friend_tab(Tab::FRIEND_ALL);
				return Button::State::PRESSED;
			case Buttons::BT_TAB_FRIEND_ONLINE:
				change_friend_tab(Tab::FRIEND_ONLINE);
				return Button::State::PRESSED;
			case Buttons::BT_FRIEND_MESSENGER:
			{
				LOG(LOG_DEBUG, "UIUserList: Friend → toggle UIMessenger");
				if (open_window_gated<UIMessenger>("Messenger", "Messenger"))
				{
					if (auto m = UI::get().get_element<UIMessenger>())
						m->try_create_room();
				}

				break;
			}
			case Buttons::BT_FRIEND_ADD:
			{
				// 2026-12-03 按原生083还原：case 0x7DA→CUtilDlg(1002,SP_711) 恒弹窗，
				// combo选组(Default Group)+输入框填角色名。有CharInfo目标则预填名字。
				{
					auto dlg = UI::get().get_element<UIWhisperTargetDlg>();
					if (!dlg) dlg = UI::get().emplace<UIWhisperTargetDlg>();
					if (dlg)
					{
						dlg->open_addfriend();
						if (auto ci = UI::get().get_element<UICharInfo>())
						{
							// 预填目标名（open_addfriend 已清空输入框后再填）
							// ——Textfield 预填需 exposes，暂用组合接口；无预填则玩家手输。
						}
					}
				}
				break;
			}
			case Buttons::BT_FRIEND_ADD_GROUP:
			{
				// 2026-12-03 按原生083还原：CUIFriendGroup 独立窗(编辑群+现有朋友双列+确认/取消)，
				// 原生"建组"通过给好友 SendSetFriendMsg 隐式创建（与s9无独立opcode一致）。
				{
					auto dlg = UI::get().get_element<UIGroupDlg>();
					if (!dlg) dlg = UI::get().emplace<UIGroupDlg>();
					if (dlg) dlg->open(BuddyListModel::get().get_active_group());
				}
				break;
			}
			case Buttons::BT_PARTY_CREATE:
				PartyCreatePacket().dispatch();
				LOG(LOG_DEBUG, "UIUserList: PartyCreate");
				break;
			case Buttons::BT_PARTY_INVITE:
			{
				std::string pre;
				if (auto ci = UI::get().get_element<UICharInfo>())
					pre = ci->get_target_name();
				if (pre.empty())
				{
					if (const Buddy* b = BuddyListModel::get().find(friend_selected_cid))
						pre = b->name;
				}
				if (!pre.empty()) {
					PartyInvitePacket(pre).dispatch();
					LOG(LOG_DEBUG, "UIUserList: PartyInvite target=" << pre);
					break;
				}
				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
					[](std::string name) {
						PartyInvitePacket(name).dispatch();
						LOG(LOG_DEBUG, "UIUserList: PartyInvite target=" << name);
					}, 12);
				break;
			}
			case Buttons::BT_PARTY_LEAVE:
				PartyLeavePacket().dispatch();
				LOG(LOG_DEBUG, "UIUserList: PartyLeave");
				break;
			case Buttons::BT_PARTY_SETTINGS:
			{
				// CharInfo 有 cid → Expel；有名无 cid → Deny；否则提示选中/物理键输入。
				int32_t from_cid = 0;
				std::string from_name;
				if (auto ci = UI::get().get_element<UICharInfo>()) {
					from_cid = ci->get_target_cid();
					from_name = ci->get_target_name();
				}
				if (from_cid <= 0 && party_selected_cid > 0)
					from_cid = party_selected_cid;
				if (from_cid > 0) {
					PartyExpelPacket(from_cid).dispatch();
					LOG(LOG_DEBUG, "UIUserList: PartyExpel cid=" << from_cid);
				} else if (!from_name.empty()) {
					DenyPartyRequestPacket(from_name).dispatch();
					LOG(LOG_DEBUG, "UIUserList: DenyParty from=" << from_name);
				} else {
					UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
						[](std::string name) {
							DenyPartyRequestPacket(name).dispatch();
							LOG(LOG_DEBUG, "UIUserList: DenyParty from=" << name);
						}, 12);
				}
				break;
			}
			case Buttons::BT_BLACKLIST_ADD:
			{
				// r3：按 Angel CTabBlackList::OnAdd 全流程做本地闭环——输入(≤12) →
				// 非自己 → 非重复 → 按名排序插入（容量 26）→ 计数联动。s9 无黑名单
				// 协议（BuddylistModifyHandler 仅 mode 1/2/3），FindPlayer 仍作检索
				// 代理（P3 红线：禁止发明拉黑包）。
				auto add_local = [this](const std::string& name)
				{
					if (name.empty() || name.size() > 12)
						return;

					if (name == Stage::get().get_player().get_name())
					{
						// Angel SP_726「YOU MAY NOT ENTER YOURSELF IN THE BLACKLIST」
						if (auto chatbar = UI::get().get_element<UIChatBar>())
							chatbar->show_message("Blacklist: cannot add yourself.", UIChatBar::MessageType::YELLOW);
						return;
					}

					for (const auto& existing : blacklist_names)
						if (_stricmp(existing.c_str(), name.c_str()) == 0)
						{
							// Angel SP_728「THIS NAME HAS ALREADY BEEN REGISTERED」
							if (auto chatbar = UI::get().get_element<UIChatBar>())
								chatbar->show_message(("Blacklist: " + name + " already registered.").c_str(),
									UIChatBar::MessageType::YELLOW);
							return;
						}

					if (blacklist_names.size() >= BLACKLIST_CAPACITY)
						return;

					// Angel CTabBlackList::OnAdd 逐字：去重 _strcmpi（不区分大小写），
					// 插入位置 strcmp<0（区分大小写）。旧 lower_bound 用 _stricmp 与原生不符。
					auto pos = std::lower_bound(blacklist_names.begin(), blacklist_names.end(), name,
						[](const std::string& a, const std::string& b) { return std::strcmp(a.c_str(), b.c_str()) < 0; });
					blacklist_names.insert(pos, name);
					save_blacklist(); // v83 CConfig::SaveBlackList

					if (auto chatbar = UI::get().get_element<UIChatBar>())
						chatbar->show_message(("Blacklist: " + name).c_str(), UIChatBar::MessageType::YELLOW);
				};

				std::string pre;
				if (auto ci = UI::get().get_element<UICharInfo>())
					pre = ci->get_target_name();
				if (!pre.empty()) {
					add_local(pre);
					FindPlayerPacket(pre).dispatch();
				} else {
					UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
						[add_local](std::string name) {
							add_local(name);
							FindPlayerPacket(name).dispatch();
						}, 12);
				}
				break;
			}
			case Buttons::BT_BLACKLIST_DELETE:
			{
				// r3：本地删除选中行（1 基行号 → 0 基下标）。
				if (blacklist_selected > 0
					&& static_cast<size_t>(blacklist_selected) <= blacklist_names.size())
				{
					blacklist_names.erase(blacklist_names.begin() + (blacklist_selected - 1));
					save_blacklist(); // v83 CConfig::SaveBlackList
					blacklist_selected = 0;
					update_blacklist_button_states();
				}
				break;
			}
			case Buttons::BT_GUILD_NOTICE:
			{
				// s9 GuildOperationHandler case 0x10：0x10 + string（限 100 字）。
				// Angel CUtilDlgEx INPUT_STR → UIEnterString（禁 SoftKeyboard）。
				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_notice"),
					[](std::string notice) {
						GuildNoticePacket(notice).dispatch();
						LOG(LOG_DEBUG, "UIUserList: GuildNotice len=" << notice.size());
					}, 100, true);
				break;
			}
			case Buttons::BT_GUILD_INVITE:
			{
				std::string pre;

				if (auto ci = UI::get().get_element<UICharInfo>())
					pre = ci->get_target_name();

				if (!pre.empty())
				{
					GuildInvitePacket(pre).dispatch();
					break;
				}

				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
					[](std::string name) {
						GuildInvitePacket(name).dispatch();
						LOG(LOG_DEBUG, "UIUserList: GuildInvite target=" << name);
					}, 12);
				break;
			}
			case Buttons::BT_GUILD_WITHDRAW:
			{
				// s9 case 0x07 校验 cid==自己 且 name==自己，否则判 [Hack] 丢弃。
				const auto& player = Stage::get().get_player();
				const int32_t self = player.get_oid();
				const std::string selfname = player.get_name();

				if (self > 0 && !selfname.empty())
					GuildLeavePacket(self, selfname).dispatch();

				break;
			}
			case Buttons::BT_GUILD_KICK:
			case Buttons::BT_GUILD_WHO:
			case Buttons::BT_GUILD_WHISPER:
			case Buttons::BT_GUILD_RANKUP:
			case Buttons::BT_GUILD_RANKDOWN:
			case Buttons::BT_GUILD_PARTYINVITE:
			case Buttons::BT_GUILD_INFO:
			{
				const GuildMember* m = GuildModel::get().find(guild_selected_cid);

				if (!m || m->id <= 0)
				{
					guild_hint("guild.need_select");
					break;
				}

				const int32_t self = Stage::get().get_player().get_oid();
				const int32_t my_rank = self_guild_rank();

				switch (buttonid)
				{
					case Buttons::BT_GUILD_KICK:
						// s9 Guild.expelMember：只能踢比自己低职位（rank 数字更大）的成员。
						if (m->id != self && my_rank < m->rank)
							GuildExpelPacket(m->id, m->name).dispatch();
						break;
					case Buttons::BT_GUILD_WHO:
						FindPlayerPacket(m->name).dispatch();
						break;
					case Buttons::BT_GUILD_WHISPER:
					{
						// Angel SetWhisperTarget+StartChat → ChatBar 密语频道（物理键盘输入正文）。
						const std::string name = m->name;
						if (auto chat = UI::get().get_element<UIChatBar>())
							chat->set_whisper_target(name);
						else
							UI::get().emplace<UIChatBar>()->set_whisper_target(name);
						break;
					}
					case Buttons::BT_GUILD_RANKUP:
					case Buttons::BT_GUILD_RANKDOWN:
					{
						// s9 case 0x0E：newRank 是绝对职位 (2..5]，不是增减量；
						// rank<=2 只有会长可设，这里按当前职位 ±1 后夹到合法区间。
						const bool up = buttonid == Buttons::BT_GUILD_RANKUP;
						const bool valid = m->id != self
							&& (up ? (m->rank >= 2 && (m->rank - 1 > 2 || my_rank == 1))
							       : (m->rank <= 4 && (m->rank + 1 > 2 || my_rank == 1)));
						if (!valid)
							break;

						int32_t rank = m->rank + (up ? -1 : 1);
						if (rank < 2)
							rank = 2;
						if (rank > 5)
							rank = 5;

						GuildChangeRankPacket(m->id, static_cast<int8_t>(rank)).dispatch();
						break;
					}
					case Buttons::BT_GUILD_PARTYINVITE:
						PartyInvitePacket(m->name).dispatch();
						break;
					case Buttons::BT_GUILD_INFO:
						UI::get().emplace<UICharInfo>(m->id);
						break;
				}

				break;
			}
			case Buttons::BT_GUILD_CHAT:
			{
				// 2026-12-14按 Angel 083 复刻 CTabGuild::OnChat
				// （angel-social-facts.md:1692-1705）：CUIMessenger::TryNew(0)
				// + SendInviteMsg(选中家族成员) —— Messenger 邀请，不是家族频道聊天。
				// 与同日 BT_PARTY_CHAT 修复同构。
				auto m = UI::get().get_element<UIMessenger>();
				if (!m)
					m = UI::get().emplace<UIMessenger>();
				if (m)
				{
					m->makeactive();
					m->try_create_room();
				}
				auto send_invite_guild = [](const std::string& name)
				{
					if (!name.empty())
						MessengerInvitePacket(name).dispatch();
				};
				const GuildMember* gm = GuildModel::get().find(guild_selected_cid);
				if (gm && !gm->name.empty())
					send_invite_guild(gm->name);
				else
					UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
						send_invite_guild, 12);

				break;
			}
			case Buttons::BT_GUILD_BBS:
			{
				auto bbs = UI::get().get_element<UIGuildBBS>();

				if (!bbs)
					bbs = UI::get().emplace<UIGuildBBS>();
				else if (!bbs->is_active())
					bbs->makeactive();

				if (bbs)
					bbs->request_list(0);

				break;
			}
			// ---- 2026-11-08 五页签新增按钮：一律复用已与 s9 核对过的协议包 ----
			case Buttons::BT_FRIEND_SHOW_ALL:
			case Buttons::BT_FRIEND_SHOW_ONLINE:
				// r3：Angel BtShowOnline（2013）是单钮 toggle（全部↔仅在线），非双页签。
				change_friend_tab(friend_tab == Tab::FRIEND_ALL
					? Tab::FRIEND_ONLINE : Tab::FRIEND_ALL);
				return Button::State::PRESSED;
			case Buttons::BT_FRIEND_ADD2:
			case Buttons::BT_FRIEND_MATE:
			case Buttons::BT_FRIEND_GROUP_MOD:
				// 节点语义（好友/分组管理）按节点名推断，统一落到 BuddyAdd/改分组。
				button_pressed(Buttons::BT_FRIEND_ADD);
				break;
			case Buttons::BT_FRIEND_MOD:
			{
				// 2026-12-02 W-3 按原生083还原：OnModify@0x90a1f6→SendSetFriendMsg
				// (0x82+1+name+group)，即改好友备注/分组，非加好友。输入新分组名后发
				// BuddyAddPacket(选中好友名, 新分组) —— 与原生 mode1 逐字节同构。
				const Buddy* b = BuddyListModel::get().find(friend_selected_cid);
				if (!b) break;
				const std::string target = b->name;
				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_group"),
					[target](std::string group) {
						BuddyAddPacket(target, group).dispatch();
						LOG(LOG_DEBUG, "UIUserList: W-3 modify buddy=" << target << " group=" << group);
					}, 13, true);
				break;
			}
			case Buttons::BT_FRIEND_PARTY:
				button_pressed(Buttons::BT_PARTY_INVITE);
				break;
			case Buttons::BT_FRIEND_CHAT:
				// 2026-12-02 W-6 按原生083还原：BtChat(2016)→sub_90A8DC→TryNew建房
				// + MessengerInvitePacket(选中好友名)。原生非开UIMessenger空窗。
				if (open_window_gated<UIMessenger>("Messenger", "Messenger"))
				{
					if (auto m = UI::get().get_element<UIMessenger>())
						m->try_create_room();
					// 邀请当前选中的好友进新房（原生 SendInviteMsg 语义）。
					if (const Buddy* b = BuddyListModel::get().find(friend_selected_cid))
						MessengerInvitePacket(b->name).dispatch();
				}
				break;
			case Buttons::BT_FRIEND_MESSAGE:
			{
				// 2026-12-02 W-4 按原生083还原：OnSendMemo@0x90aa2c 找CASH 509留言道具，
				// 两次输入(收件人+内容)→UseMemoPacket(0x4F+slot+id+to+msg)。非密语。
				int16_t memo_slot = 0; int32_t memo_id = 0;
				const Inventory& inv = Stage::get().get_player().get_inventory();
				for (int16_t sl = 1; sl <= 120; ++sl)
				{
					int32_t id = inv.get_item_id(InventoryType::Id::CASH, sl);
					if (id / 10000 == 509) { memo_slot = sl; memo_id = id; break; }
				}
				if (!memo_slot)
				{
					if (auto chat = UI::get().get_element<UIChatBar>())
						chat->show_message("没有可用的留言道具。", UIChatBar::MessageType::YELLOW);
					break;
				}
				UI::get().emplace<UIEnterString>(Locale::text("userlist.memo_to"),
					[memo_slot, memo_id](std::string to) {
						UI::get().emplace<UIEnterString>(Locale::text("userlist.memo_msg"),
							[memo_slot, memo_id, to](std::string msg) {
								UseMemoPacket(memo_slot, memo_id, to, msg).dispatch();
								LOG(LOG_DEBUG, "UIUserList: W-4 memo to=" << to);
							}, 60);
					}, 13);
				break;
			}
			case Buttons::BT_FRIEND_WHISPER:
			case Buttons::BT_FRIEND_GROUP_WHISPER:
			case Buttons::BT_PARTY_WHISPER:
			case Buttons::BT_UNION_WHISPER:
			{
				// Angel SetWhisperTarget+StartChat → ChatBar::set_whisper_target；
				// 无选中名：展开 ChatBar + 提示，物理键盘输入对象（禁 SoftKey 弹窗）。
				std::string pre;
				if (buttonid == Buttons::BT_PARTY_WHISPER)
				{
					if (const PartyMember* m = PartyModel::get().find(party_selected_cid))
						pre = m->name;
				}
				else if (buttonid == Buttons::BT_UNION_WHISPER)
				{
					if (const AllianceMember* m = AllianceModel::get().find(union_selected_cid))
						pre = m->name;
				}
				else if (const Buddy* b = BuddyListModel::get().find(friend_selected_cid))
				{
					pre = b->name;
				}

				if (!pre.empty())
				{
					if (auto chat = UI::get().get_element<UIChatBar>())
						chat->set_whisper_target(pre);
					else
						UI::get().emplace<UIChatBar>()->set_whisper_target(pre);
					break;
				}

				{
					auto chatbar = UI::get().get_element<UIChatBar>();
					if (!chatbar)
						chatbar = UI::get().emplace<UIChatBar>();
					if (chatbar)
					{
						chatbar->toggle_input(true);
						chatbar->show_message(Locale::text("whisper.hint_target").c_str(),
							UIChatBar::MessageType::YELLOW);
					}
				}
				break;
			}
			case Buttons::BT_FRIEND_WHERE:
			case Buttons::BT_FRIEND_BLOCK:
			case Buttons::BT_FRIEND_UNBLOCK:
			case Buttons::BT_UNION_WHERE:
			{
				// P3 ⊘ 闭环：s9 BuddylistModifyHandler 仅 mode 1/2/3（add/accept/delete），
				// 无 Ignore/黑名单 opcode → 保持 FindPlayer 检索代理；禁止发明拉黑协议。
				if (buttonid == Buttons::BT_FRIEND_WHERE)
				{
					if (const Buddy* b = BuddyListModel::get().find(friend_selected_cid))
					{
						FindPlayerPacket(b->name).dispatch();
						break;
					}
				}
				if (buttonid == Buttons::BT_UNION_WHERE)
				{
					if (const AllianceMember* m = AllianceModel::get().find(union_selected_cid))
					{
						FindPlayerPacket(m->name).dispatch();
						break;
					}
					guild_hint("guild.need_select");
					break;
				}

				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
					[](std::string name) {
						FindPlayerPacket(name).dispatch();
						LOG(LOG_DEBUG, "UIUserList: FindPlayer target=" << name);
					}, 12);
				break;
			}
			case Buttons::BT_FRIEND_DELETE2:
			{
				if (friend_selected_cid > 0)
				{
					BuddyDeletePacket(friend_selected_cid).dispatch();
					LOG(LOG_DEBUG, "UIUserList: BuddyDelete selected cid=" << friend_selected_cid);
					break;
				}

				guild_hint("guild.need_select");
				break;
			}
			case Buttons::BT_PARTY_CREATE2:
				PartyCreatePacket().dispatch();
				break;
			case Buttons::BT_PARTY_INVITE2:
				button_pressed(Buttons::BT_PARTY_INVITE);
				break;
			case Buttons::BT_PARTY_WITHDRAW:
				PartyLeavePacket().dispatch();
				break;
			case Buttons::BT_PARTY_KICK:
			case Buttons::BT_PARTY_CHANGE_BOSS:
			{
				// 点击层二次校验（按钮态已灰时 UIElement 不派发，此处防数据时序竞态）：
				// 仅队长可踢人/转让，且目标必须是队内其他成员。
				const Party& p = PartyModel::get().data();
				const int32_t self = Stage::get().get_player().get_oid();
				const bool is_leader = p.in_party() && p.leader == self;
				const PartyMember* target = party_selected_cid > 0
					? PartyModel::get().find(party_selected_cid) : nullptr;
				if (!is_leader || !target || target->id == self)
				{
					guild_hint("guild.need_select");
					break;
				}
				if (buttonid == Buttons::BT_PARTY_CHANGE_BOSS)
					PartyChangeLeaderPacket(party_selected_cid).dispatch();
				else
					PartyExpelPacket(party_selected_cid).dispatch();
				break;
			}
			case Buttons::BT_PARTY_SEARCH2:
				open_window_gated<UIPartySearch>("PartySearch", "PartySearch");
				break;
			case Buttons::BT_PARTY_CHAT:
			case Buttons::BT_UNION_CHAT:
			{
				if (buttonid == Buttons::BT_PARTY_CHAT)
				{
					// 2026-12-14按 Angel 083 逐字复刻 CTabParty::OnChat
					// （angel-social-facts.md:1567-1579）：CUIMessenger::TryNew(0)
					// → CUIMessenger::SendInviteMsg —— 这是"邀请进 Messenger 聊天室"，
					// 不是队伍聊天。旧实现 set_input("/p ") 与原生语义错配。
					auto m = UI::get().get_element<UIMessenger>();
					if (!m)
						m = UI::get().emplace<UIMessenger>();
					if (m)
					{
						m->makeactive();
						m->try_create_room();
					}
					// 邀请对象：CharInfo 目标名优先，否则物理键盘输入（Angel SP_806
					// "请输入用户名"）。直接发 MessengerInvitePacket，不依赖 Messenger
					// 建房回包（in_room_），避免时序竞态吞邀请。
					auto send_invite = [](const std::string& name)
					{
						if (!name.empty())
							MessengerInvitePacket(name).dispatch();
					};
					std::string pre;
					if (auto ci = UI::get().get_element<UICharInfo>())
						pre = ci->get_target_name();
					if (!pre.empty())
						send_invite(pre);
					else
						UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_name"),
							send_invite, 12);
				}
				else // BT_UNION_CHAT：家族联盟聊天
				{
					if (auto chatbar = UI::get().get_element<UIChatBar>())
					{
						chatbar->toggle_input(true);
						// 2026-12-14修正：UIChatBar.cpp:2972/2983/2992 → /p=PARTY /g=GUILD /a=ALLIANCE。
						// 联盟聊天应进 ALLIANCE 频道；旧 /p 误入队伍频道，注释也误标 /g。
						chatbar->set_input("/a ");
					}
				}
				break;
			}
			case Buttons::BT_PARTY_HP:
			{
				// r3：BtHP（Angel 2207 sub_90E51C）＝组员页血条显示开关（CUIPartyHP
				// 独立悬浮窗的共用窗内实现）。
				party_hp_visible = !party_hp_visible;
				break;
			}
			case Buttons::BT_GUILD_CHANGE:
				guild_hint("userlist.need_data");
				break;
			case Buttons::BT_UNION_INVITE:
			{
				// Angel sub_914CFE @0x914cfe：CUtilDlgEx 输公会名 → Encode1(3)+EncodeStr。
				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_guild_name"),
					[](std::string gname) {
						AllianceInvitePacket(gname).dispatch();
						LOG(LOG_DEBUG, "UIUserList: AllianceInvite guild=" << gname);
					}, 14, true);
				break;
			}
			case Buttons::BT_UNION_NOTICE:
			{
				// Angel sub_915214 @0x915214：Encode1(10)+EncodeStr（限 100）。
				UI::get().emplace<UIEnterString>(Locale::text("userlist.enter_notice"),
					[](std::string notice) {
						AllianceNoticePacket(notice).dispatch();
						LOG(LOG_DEBUG, "UIUserList: AllianceNotice len=" << notice.size());
					}, 100, true);
				break;
			}
			case Buttons::BT_UNION_WITHDRAW:
			{
				// s9 / UIAlliance BtLeave：AllianceActionPacket(0x02) 退盟。
				if (!AllianceModel::get().data().in_alliance())
				{
					guild_hint("userlist.need_data");
					break;
				}
				AllianceActionPacket(0x02).dispatch();
				LOG(LOG_DEBUG, "UIUserList: Alliance leave (0x02)");
				break;
			}
			case Buttons::BT_UNION_PARTYINVITE:
			{
				// Angel CTabGuildAlliance::OnPartyInvite @0x9153dc → SendJoinPartyMsg。
				if (const AllianceMember* m = AllianceModel::get().find(union_selected_cid))
				{
					if (!m->name.empty())
					{
						PartyInvitePacket(m->name).dispatch();
						break;
					}
				}
				guild_hint("guild.need_select");
				break;
			}
			case Buttons::BT_UNION_INFO:
			{
				// Angel CUIUserList OnButtonClicked case 0x809 @0x91d29d：
				// ToggleAllianceGrade（位图 GuildUnion/BtInfo @≈(238,363)）。
				// 与 BtChange(0x80C ChangeMaster) / BtUp·BtDown(0x09 成员职级) 不同。
				if (!AllianceModel::get().data().in_alliance())
				{
					guild_hint("userlist.union_none");
					break;
				}
				if (auto existing = UI::get().get_element<UIAllianceGrade>())
				{
					existing->deactivate();
					break;
				}
				UI::get().emplace<UIAllianceGrade>();
				LOG(LOG_DEBUG, "UIUserList: ToggleAllianceGrade open");
				break;
			}
			case Buttons::BT_UNION_KICK:
			{
				// Angel sub_914EB4 + s9 0x06：guildid + allianceid（驱逐选中成员所属公会）。
				const AllianceMember* m = AllianceModel::get().find(union_selected_cid);
				const AllianceData& a = AllianceModel::get().data();
				if (!m || m->guild_id <= 0 || !a.in_alliance())
				{
					guild_hint("guild.need_select");
					break;
				}
				const int32_t self = Stage::get().get_player().get_oid();
				const int32_t self_guild = GuildModel::get().data().id;
				// s9 Alliance.removeGuildFromAlliance：盟主所在公会不可被踢。
				if (m->id == self || m->guild_id == self_guild)
				{
					guild_hint("userlist.need_data");
					break;
				}
				AllianceKickPacket(m->guild_id, a.id).dispatch();
				LOG(LOG_DEBUG, "UIUserList: AllianceKick guild=" << m->guild_id
					<< " alliance=" << a.id);
				break;
			}
			case Buttons::BT_UNION_CHANGE:
			{
				// Angel sub_915983 / s9 0x07：Encode4(cid) 转让盟主。
				const AllianceMember* m = AllianceModel::get().find(union_selected_cid);
				if (!m || m->id <= 0)
				{
					guild_hint("guild.need_select");
					break;
				}
				const int32_t self = Stage::get().get_player().get_oid();
				// s9 Alliance.changeLeader：目标必须 allianceRank==2 且其公会 guildRank==1。
				if (m->id == self || m->alliance_rank != 2 || m->guild_rank != 1)
				{
					guild_hint("userlist.need_data");
					break;
				}
				AllianceChangeMasterPacket(m->id).dispatch();
				LOG(LOG_DEBUG, "UIUserList: AllianceChangeMaster cid=" << m->id);
				break;
			}
			case Buttons::BT_UNION_UP:
			case Buttons::BT_UNION_DOWN:
			{
				// Angel sub_91505B / s9 0x09：cid + raise(1=升/0=降)。
				const AllianceMember* m = AllianceModel::get().find(union_selected_cid);
				if (!m || m->id <= 0)
				{
					guild_hint("guild.need_select");
					break;
				}
				const int32_t self = Stage::get().get_player().get_oid();
				// s9 changePlayerAllianceRank：newRank 限 3..5 → 目标必须普通成员(3..5)。
				if (m->id == self || m->alliance_rank < 3 || m->alliance_rank > 5)
				{
					guild_hint("userlist.need_data");
					break;
				}
				const bool raise = (buttonid == Buttons::BT_UNION_UP);
				AllianceGradeChangePacket(m->id, raise).dispatch();
				LOG(LOG_DEBUG, "UIUserList: AllianceGrade "
					<< (raise ? "up" : "down") << " cid=" << m->id);
				break;
			}
			case Buttons::BT_GUILD_BOARD:
				button_pressed(Buttons::BT_GUILD_BBS);
				break;
			default:
				return Button::State::NORMAL;
			}

		return Button::State::NORMAL;
	}

	void UIUserList::change_tab(uint8_t tabid)
	{
		uint8_t oldtab = tab;
		tab = tabid;

		// W1.5：切入联盟页且家族已挂 allianceId、模型尚空 → 用既有 0x01 拉全量。
		if (tabid == Tab::UNION
			&& !AllianceModel::get().data().in_alliance()
			&& GuildModel::get().data().allianceId > 0)
		{
			AllianceActionPacket(0x01).dispatch();
			LOG(LOG_DEBUG, "UIUserList: UNION tab request AllianceInfo (0x01)");
		}

		auto set_act = [&](uint16_t id, bool act)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_active(act);
		};
		auto set_st = [&](uint16_t id, Button::State st)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(st);
		};

		nl::node Main = UserList["Main"] ? UserList["Main"] : UserList;

		// 三张互斥底（312x389）：2026-11-08 用 5 张 oracle 帧逐像素 meanSAD 量出
		// 好友=backgrnd3(11.59)、家族/联盟=backgrnd2(25.06/7.61)、
		// 组员/拒绝=backgrnd(23.50/11.07)。逐页签只画一张，禁止叠底。
		if (tabid == Tab::FRIEND)
			background = Main["backgrnd3"];
		else if (tabid == Tab::GUILD || tabid == Tab::UNION)
			background = Main["backgrnd2"];
		else
			background = Main["backgrnd"];

		// 顶层页签按钮 id 与 tab 值不再线性（UNION 在枚举末尾），走显式映射。
		if (oldtab != tab)
			set_st(tab_button(oldtab), Button::State::NORMAL);

		set_st(tab_button(tab), Button::State::PRESSED);

		if (tab == Tab::PARTY)
		{
			set_act(Buttons::BT_PARTY_CREATE, true);
			set_act(Buttons::BT_PARTY_INVITE, true);
			set_act(Buttons::BT_TAB_PARTY_MINE, true);
			set_act(Buttons::BT_TAB_PARTY_SEARCH, true);

			change_party_tab(Tab::PARTY_MINE);
		}
		else
		{
			set_act(Buttons::BT_PARTY_CREATE, false);
			set_act(Buttons::BT_PARTY_INVITE, false);
			set_act(Buttons::BT_TAB_PARTY_MINE, false);
			set_act(Buttons::BT_TAB_PARTY_SEARCH, false);
			set_act(Buttons::BT_PARTY_SEARCH_LEVEL, false);
		}

		if (tab == Tab::FRIEND)
		{
			set_act(Buttons::BT_FRIEND_ADD, true);
			set_act(Buttons::BT_FRIEND_ADD_GROUP, true);
			set_act(Buttons::BT_FRIEND_EXPAND, true);
			set_act(Buttons::BT_FRIEND_MESSENGER, true);
			set_act(Buttons::BT_TAB_FRIEND_ALL, true);
			set_act(Buttons::BT_TAB_FRIEND_ONLINE, true);
			set_act(Buttons::BT_FRIEND_GROUP_0, true);

			change_friend_tab(Tab::FRIEND_ALL);
		}
		else
		{
			set_act(Buttons::BT_FRIEND_ADD, false);
			set_act(Buttons::BT_FRIEND_ADD_GROUP, false);
			set_act(Buttons::BT_FRIEND_EXPAND, false);
			set_act(Buttons::BT_FRIEND_MESSENGER, false);
			set_act(Buttons::BT_TAB_FRIEND_ALL, false);
			set_act(Buttons::BT_TAB_FRIEND_ONLINE, false);
			set_act(Buttons::BT_FRIEND_GROUP_0, false);
		}

		if (tab == Tab::BLACKLIST)
		{
			set_act(Buttons::BT_BLACKLIST_ADD, true);
			set_act(Buttons::BT_BLACKLIST_DELETE, true);
		}
		else
		{
			set_act(Buttons::BT_BLACKLIST_ADD, false);
			set_act(Buttons::BT_BLACKLIST_DELETE, false);
		}

		// 每个页签只激活自己的按钮集；家族页 12 按钮沿用上一轮的 set_guild_buttons。
		set_guild_buttons(tab == Tab::GUILD);
		set_page_buttons(tab);
	}

	uint16_t UIUserList::get_tab()
	{
		return tab;
	}

	void UIUserList::change_party_tab(uint8_t tabid)
	{
		uint8_t oldtab = party_tab;
		party_tab = tabid;

		auto set_st = [&](uint16_t id, Button::State st)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(st);
		};
		auto set_act = [&](uint16_t id, bool act)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_active(act);
		};
		auto party_sub_btn = [](uint8_t t) -> uint16_t
		{
			return (t == Tab::PARTY_SEARCH)
				? Buttons::BT_TAB_PARTY_SEARCH
				: Buttons::BT_TAB_PARTY_MINE;
		};

		if (oldtab != party_tab)
			set_st(party_sub_btn(oldtab), Button::State::NORMAL);

		set_st(party_sub_btn(party_tab), Button::State::PRESSED);
		set_act(Buttons::BT_PARTY_SEARCH_LEVEL, party_tab == Tab::PARTY_SEARCH);
	}

	void UIUserList::change_friend_tab(uint8_t tabid)
	{
		uint8_t oldtab = friend_tab;
		friend_tab = tabid;

		auto set_st = [&](uint16_t id, Button::State st)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(st);
		};
		auto friend_sub_btn = [](uint8_t t) -> uint16_t
		{
			return (t == Tab::FRIEND_ONLINE)
				? Buttons::BT_TAB_FRIEND_ONLINE
				: Buttons::BT_TAB_FRIEND_ALL;
		};

		if (oldtab != friend_tab)
			set_st(friend_sub_btn(oldtab), Button::State::NORMAL);

		set_st(friend_sub_btn(friend_tab), Button::State::PRESSED);
		// 2026-12-02：切换后同步"在线可见/全部可见"按钮互斥态。
		sync_show_toggle();
	}

	void UIUserList::bind_runtime_assets()
	{
		// 本包没有 Main 子树：五个页签的资源都在 UserList 顶层。
		// 节点名一律取自 evidence/userlist_runtime_nodes.txt（运行时 IMG，不是打包 UI.wz）。
		nl::node Root = UserList;
		nl::node Friend = Root["Friend"];
		nl::node Party = Root["Party"];
		nl::node BlackList = Root["BlackList"];
		nl::node GI = Root["Guild"]["GuildInfo"];
		nl::node GU = Root["GuildUnion"];

		// 只接受 bitmap：容器节点传进 Texture 会得到空贴图（R5 曾踩过）。
		auto bitmap = [](nl::node parent, const char* name) -> Texture
		{
			nl::node n = parent[name];
			return (n && n.data_type() == nl::node::type::bitmap) ? Texture(n) : Texture();
		};
		// 只接受四态按钮容器，空壳节点跳过。
		auto bind_btn = [&](uint16_t id, nl::node parent, const char* name, Point<int16_t> pos)
		{
			nl::node n = parent[name];
			if (n && n.size() > 0)
				buttons[id] = std::make_unique<MapleButton>(n, pos);
		};
		// 家族 / 联盟底栏：正确截图（家族联盟.png / 好友…拒绝列表.png）Tab0 对齐后
		// 量得 4 列 x≈6/77/156/226、3 行 y≈316/333/360（旧 14/84/156/232 × 316/338/360
		// 首列偏右 8px、中行偏下 5px）。
		auto guild_grid = [](uint8_t i) -> Point<int16_t>
		{
			// 2026-12-02：对齐 Angel OnCreate@0x919b73 原生坐标（报告 §3 家族/联盟 12 钮）。
			// 旧 xs{6,77,156,226}/ys{316,333,360} 带 (-3,-3) 且第4列差 -12 → 按钮重叠。
			static const int16_t xs[4] = { 9, 80, 159, 238 };
			static const int16_t ys[3] = { 316, 336, 363 };
			return Point<int16_t>(xs[i % 4], ys[(i / 4) % 3]);
		};
		struct NodeBtn { uint16_t id; const char* node; };
		auto bind_grid = [&](nl::node parent, const NodeBtn* defs, uint8_t count,
			Point<int16_t>(*pos_of)(uint8_t))
		{
			for (uint8_t i = 0; i < count; i++)
				bind_btn(defs[i].id, parent, defs[i].node, pos_of(i));
		};

		// 好友页 Friend（38 个直接子节点，旧代码只用了 4 个）
		friend_banner = bitmap(Friend, "friend0");
		friend_group_bar = bitmap(Friend, "friend4");
		friend_col_header = bitmap(Friend, "friend1");
		friend_col_header2 = bitmap(Friend, "friend5");
		friend_separator = bitmap(Friend, "friend3");
		friend_line = bitmap(Friend, "friend6");
		// r15/r27 oracle：BtAddFriend(1,77) / BtAddGroup(68,77) / BtShowOnline(228,77)。
		// 旧 (14/80/150/215, 80) 使 65px 宽钮横向重叠 9px，且整体偏下 3px。
		bind_btn(BT_FRIEND_ADD, Friend, "BtAddFriend", Point<int16_t>(5, 81));
		bind_btn(BT_FRIEND_ADD_GROUP, Friend, "BtAddGroup", Point<int16_t>(72, 81));
		// r3 live 实测补绑：BtShowOnline（2013）在线筛选单钮 toggle，
		// Angel oracle 好友帧 @228,77（与 BtAddFriend/BtAddGroup 同排）。
		bind_btn(BT_FRIEND_SHOW_ONLINE, Friend, "BtShowOnline", Point<int16_t>(232, 81));
		// 2026-12-02：BtShowAll 是真四态按钮（IDA case 0x7F7/0x809 两态两钮toggle，
		// sprite目视=黄底"全部可见"74x18），纠正旧"残留"误判——与 BtShowOnline 同位互斥显隐。
		bind_btn(BT_FRIEND_SHOW_ALL, Friend, "BtShowAll", Point<int16_t>(232, 81));
		// 好友底栏（Angel OnCreate 立即数 + oracle 帧基准平移 (-4,-4)，同组员/黑名单页）：
		//   上排 y=337：BtGroupWhisper(8,341)→(4,337) BtChat(99,341)→(95,337) BtWhisper(254,341)→(250,337)
		//   下排 y=358：BtMod(8,362)→(4,358) BtDelete(49,362)→(45,358) BtParty(99,362)→(95,358)
		//              BtBlock(182,362)→(178,358) BtMessage(254,362)→(250,358)
		// BtMate/BtWhere/BtAdd/GroupMod 是 img 残留（原生好友页不创建），不绑定。
		struct FriendPos { uint16_t id; const char* node; Point<int16_t> pos; };
		static const FriendPos friend_btns[] = {
			{ BT_FRIEND_GROUP_WHISPER, "BtGroupWhisper", Point<int16_t>(8, 341) },
			{ BT_FRIEND_CHAT, "BtChat", Point<int16_t>(99, 341) },
			{ BT_FRIEND_WHISPER, "BtWhisper", Point<int16_t>(254, 341) },
			{ BT_FRIEND_MOD, "BtMod", Point<int16_t>(8, 362) },
			{ BT_FRIEND_DELETE2, "BtDelete", Point<int16_t>(49, 362) },
			{ BT_FRIEND_PARTY, "BtParty", Point<int16_t>(99, 362) },
			{ BT_FRIEND_BLOCK, "BtBlock", Point<int16_t>(182, 362) },
			{ BT_FRIEND_MESSAGE, "BtMessage", Point<int16_t>(254, 362) }
		};
		for (const auto& fb : friend_btns)
			bind_btn(fb.id, Friend, fb.node, fb.pos);
		// BtUnBlock 与 BtBlock 同位（Angel SP_2103/SP_2104 贴图切换），创建但默认不显示：
		// 本地无 buddy block 位数据（s9 BuddylistModifyHandler 无 Ignore opcode），
		// BtBlock 走检索代理，BtUnBlock 仅在拿到 block 态时接管（update_friend_button_states）。
		bind_btn(BT_FRIEND_UNBLOCK, Friend, "BtUnBlock", Point<int16_t>(182, 362));
		if (auto it = buttons.find(BT_FRIEND_UNBLOCK); it != buttons.end() && it->second)
			it->second->set_active(false);

		// 组员页：组员列表框.png（Tab0 对齐）模板 mae≈0 ——
		// Create(9,351)；2×4 格 Search/HP/Kick/Whisper @ y344、Invite/Boss/Withdraw/Chat @ y361，
		// 列 x=68/127/186/245（步长 59）。旧 4×3@(14,316) 整排上偏约 28–35px。
		party_online_banner = bitmap(Party, "party0");
		party_offline_banner = bitmap(Party, "party4");
		party_col_header = bitmap(Party, "party1");
		party_col_header2 = bitmap(Party, "party5");
		party_separator = bitmap(Party, "party2");
		struct PartyPos { uint16_t id; const char* node; Point<int16_t> pos; };
		static const PartyPos party_btns[] = {
			{ BT_PARTY_CREATE2, "BtCreate", Point<int16_t>(13, 355) },
			{ BT_PARTY_SEARCH2, "BtSearch", Point<int16_t>(72, 345) },
			{ BT_PARTY_HP, "BtHP", Point<int16_t>(131, 345) },
			{ BT_PARTY_KICK, "BtKick", Point<int16_t>(190, 344) },
			{ BT_PARTY_WHISPER, "BtWhisper", Point<int16_t>(249, 345) },
			{ BT_PARTY_INVITE2, "BtInvite", Point<int16_t>(72, 365) },
			{ BT_PARTY_CHANGE_BOSS, "BtChangeBoss", Point<int16_t>(131, 365) },
			{ BT_PARTY_WITHDRAW, "BtWithdraw", Point<int16_t>(190, 364) },
			{ BT_PARTY_CHAT, "BtChat", Point<int16_t>(249, 365) }
		};
		for (const auto& pb : party_btns)
			bind_btn(pb.id, Party, pb.node, pb.pos);

		// r3：组员页血条（083 CUIPartyHP 画法并入共用窗，资源与 UIParty 同源）：
		// GaugeBar { bar 63x7（origin -3,-3 自动内缩）/ graduation 69x13 刻度外框 }。
		{
			nl::node gaugebar = Party["PartyHP"]["GaugeBar"];
			partyhp_bar = Texture(gaugebar["bar"]);
			partyhp_graduation = Texture(gaugebar["graduation"]);
		}

		// 拒绝列表：BtAdd mae=0 @(56,351)；Delete 同高约 @(175,350)（旧 60/160,352）。
		blacklist_banner = bitmap(BlackList, "blacklist0");
		blacklist_col_header = bitmap(BlackList, "blacklist1");
		blacklist_separator = bitmap(BlackList, "blacklist2");
		// r3 oracle：增加(61,356)、删除(180,356)（黄/灰钮像素扫描）。
		bind_btn(BT_BLACKLIST_ADD, BlackList, "BtAdd", Point<int16_t>(60, 355));
		bind_btn(BT_BLACKLIST_DELETE, BlackList, "BtDelete", Point<int16_t>(180, 355));

		// 家族联盟 GuildUnion（20 个直接子节点，旧代码 0 个）
		union_notice_bar = bitmap(GU, "guildinfo6");
		union_banner = bitmap(GU, "guildinfo0");
		union_col_header = bitmap(GU, "guildinfo2");
		union_col_header2 = bitmap(GU, "guildinfo3");
		union_separator = bitmap(GU, "guildinfo4");
		// r3 oracle：联盟底栏 row1 = 邀请/出去/联盟长/悄悄话，row2 = 地位/地位/退出/对话，
		// row3 = 邀请组队@156 / 资料@226（首两槽空）；BtWhere 原生不摆、不绑定；
		// Btnotice 笔形钮 @(287,78)（与家族页 BtNotice 同位），不占 grid 格。
		static const NodeBtn union_btns[] = {
			{ BT_UNION_INVITE, "BtInvite" },
			{ BT_UNION_WITHDRAW, "BtWithdraw" },
			{ BT_UNION_CHANGE, "BtChange" },
			{ BT_UNION_WHISPER, "BtWhisper" },
			{ BT_UNION_UP, "BtUp" },
			{ BT_UNION_DOWN, "BtDown" },
			{ BT_UNION_KICK, "BtKick" },
			{ BT_UNION_CHAT, "BtChat" },
			// 2026-12-14修正 row3：原生 BtPartyInvite@x159 / BtInfo@x238（首两槽空）。
			// 旧把两钮放 index9/10 → x80/x159 整体偏左一列；改为 index10/11。
			{ BT_UNION_WHERE, "BtWhereX" },       // index8  (9,363)  占位不绑定
			{ BT_UNION_NOTICE, "BtnoticeX" },      // index9  (80,363) 占位不绑定
			{ BT_UNION_PARTYINVITE, "BtPartyInvite" }, // index10 (159,363)
			{ BT_UNION_INFO, "BtInfo" }            // index11 (238,363)
		};
		bind_grid(GU, union_btns, 12, guild_grid);
		bind_btn(BT_UNION_NOTICE, GU, "Btnotice", Point<int16_t>(288, 80));

		// 家族页补齐 + 12 按钮 4×3（列/行见 guild_grid）
		guild_col_header2 = bitmap(GI, "guildinfo3");
		guild_separator = bitmap(GI, "guildinfo4");
		guild_mark = bitmap(GI, "guildmark");
		// r3 oracle：第三行 = 留言板@77 / 邀请组队@156 / 资料@226，首槽 (6,360) 空
		//（BtBoard 原生不摆，不绑定；grid 序用 BOARD 占位会被 bind_btn 跳过）。
		static const NodeBtn guild_btns[] = {
			{ BT_GUILD_INVITE, "BtInvite" },
			{ BT_GUILD_WITHDRAW, "BtWithdraw" },
			{ BT_GUILD_WHO, "BtWhere" },
			{ BT_GUILD_WHISPER, "BtWhisper" },
			{ BT_GUILD_RANKUP, "BtUp" },
			{ BT_GUILD_RANKDOWN, "BtDown" },
			{ BT_GUILD_KICK, "BtKick" },
			{ BT_GUILD_CHAT, "BtChat" },
			// BtBoard 占位槽 (6,360)：oracle 该格为空，用不存在节点名使其跳过绑定。
			{ BT_GUILD_BOARD, "BtBoardX" },
			{ BT_GUILD_BBS, "BtGuildBBS" },
			{ BT_GUILD_PARTYINVITE, "BtPartyInvite" },
			{ BT_GUILD_INFO, "BtInfo" }
		};
		bind_grid(GI, guild_btns, 12, guild_grid);

		auto label = [](Color::Name c)
		{
			return Text(Text::Font::A11M, Text::Alignment::LEFT, c, "");
		};
		friend_count_text = label(Color::Name::WHITE);
		friend_group_text = label(Color::Name::MEDIUMBLUE);	// r3 oracle：分组头蓝字
		friend_none_text = label(Color::Name::BLACK);
		friend_location_text = label(Color::Name::BLACK);
		party_online_count_text = label(Color::Name::WHITE);
		party_offline_count_text = label(Color::Name::WHITE);
		party_none_text = label(Color::Name::BLACK);
		blacklist_count_text = label(Color::Name::WHITE);
		blacklist_none_text = label(Color::Name::BLACK);
		union_none_text = label(Color::Name::BLACK);
		union_notice_text = label(Color::Name::BLACK);
		union_count_text = label(Color::Name::WHITE);
		guild_online_count_text = label(Color::Name::WHITE);
		guild_offline_count_text = label(Color::Name::WHITE);
		guild_online_page_text = label(Color::Name::WHITE);
		guild_offline_page_text = label(Color::Name::WHITE);
		guild_none_row_text = label(Color::Name::BLACK);

		friend_count_text.change_text("0/25");
		friend_group_text.change_text(Locale::text("userlist.friend_group") + "(0/0)");
		friend_none_text.change_text(Locale::text("userlist.none"));
		friend_location_text.change_text(Locale::text("userlist.location") + " - " + get_cur_location());
		party_online_count_text.change_text("0/0");
		party_offline_count_text.change_text("0/0");
		party_none_text.change_text(Locale::text("userlist.none"));
		blacklist_count_text.change_text("0/26");
		blacklist_none_text.change_text(Locale::text("userlist.none"));
		union_none_text.change_text(Locale::text("userlist.union_none"));
		union_count_text.change_text("[0/0]");
		guild_online_count_text.change_text("[0/0]");
		guild_offline_count_text.change_text("[0/0]");
		guild_online_page_text.change_text("[1/1]");
		guild_offline_page_text.change_text("[1/1]");
		guild_none_row_text.change_text(Locale::text("userlist.none"));

		auto slider = [](int16_t x)
		{
			return Slider(Slider::Type::DEFAULT_SILVER, Range<int16_t>(105, 285), x, 6, 6, [](bool) {});
		};
		friends_slider = slider(292);
		party_slider = slider(292);
		blacklist_slider = slider(292);
		union_slider = slider(292);
		guild_slider = slider(292);
	}

	uint16_t UIUserList::tab_button(uint8_t page)
	{
		switch (page)
		{
			case Tab::PARTY:
				return Buttons::BT_TAB_PARTY;
			case Tab::GUILD:
				return Buttons::BT_TAB_GUILD;
			case Tab::UNION:
				return Buttons::BT_TAB_UNION;
			case Tab::BLACKLIST:
				return Buttons::BT_TAB_BLACKLIST;
			default:
				return Buttons::BT_TAB_FRIEND;
		}
	}

	// 2026-12-02：好友顶栏"在线可见/全部可见"两张四态钮互斥显隐（原生 case 0x7F7/0x809）。
	void UIUserList::sync_show_toggle()
	{
		auto set = [&](uint16_t id, bool active) {
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
			{
				it->second->set_active(active);
				it->second->set_state(Button::State::NORMAL);
			}
		};
		// FRIEND_ALL（列表全部）→显示"在线可见"钮（点它切仅在线）；
		// FRIEND_ONLINE（列表仅在线）→显示"全部可见"钮（点它切全部）。
		set(BT_FRIEND_SHOW_ONLINE, friend_tab == Tab::FRIEND_ALL);
		set(BT_FRIEND_SHOW_ALL, friend_tab == Tab::FRIEND_ONLINE);
	}

	void UIUserList::set_page_buttons(uint8_t page)
	{
		// r3：按页签整组切换（Angel CUIUserList::SetButton @0x91e073 的对位实现）。
		// r3 live 实测修正（2026-11-16 真机截图）：底栏按钮分属五页，必须先整组
		// 隐藏、再按当前页显示+置态 —— 旧实现只改状态不切 active，五页按钮同屏叠绘。
		static const uint16_t friend_bottom[] = {
			BT_FRIEND_GROUP_WHISPER, BT_FRIEND_CHAT, BT_FRIEND_WHISPER,
			BT_FRIEND_MOD, BT_FRIEND_DELETE2, BT_FRIEND_PARTY,
			BT_FRIEND_BLOCK, BT_FRIEND_MESSAGE
		};
		static const uint16_t friend_top[] = { BT_FRIEND_SHOW_ONLINE };
		static const uint16_t party_btns[] = {
			BT_PARTY_CREATE2, BT_PARTY_INVITE2, BT_PARTY_WITHDRAW,
			BT_PARTY_KICK, BT_PARTY_CHANGE_BOSS, BT_PARTY_SEARCH2,
			BT_PARTY_HP, BT_PARTY_WHISPER, BT_PARTY_CHAT
		};
		static const uint16_t union_btns[] = {
			BT_UNION_INVITE, BT_UNION_WITHDRAW, BT_UNION_WHERE, BT_UNION_WHISPER,
			BT_UNION_UP, BT_UNION_DOWN, BT_UNION_KICK, BT_UNION_CHAT,
			BT_UNION_PARTYINVITE, BT_UNION_INFO, BT_UNION_CHANGE, BT_UNION_NOTICE
		};
		static const uint16_t guild_btns[] = {
			BT_GUILD_INVITE, BT_GUILD_WITHDRAW, BT_GUILD_WHO, BT_GUILD_WHISPER,
			BT_GUILD_RANKUP, BT_GUILD_RANKDOWN, BT_GUILD_KICK, BT_GUILD_CHAT,
			BT_GUILD_BBS, BT_GUILD_PARTYINVITE, BT_GUILD_INFO, BT_GUILD_BOARD
		};
		static const uint16_t blacklist_btns[] = { BT_BLACKLIST_ADD, BT_BLACKLIST_DELETE };

		auto st = [&](uint16_t id, Button::State s)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(s);
		};
		auto act = [&](uint16_t id, bool a)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_active(a);
		};
		auto group = [&](const uint16_t* ids, size_t n, bool visible, Button::State s)
		{
			for (size_t i = 0; i < n; i++)
			{
				act(ids[i], visible);
				st(ids[i], s);
			}
		};

		// 1) 五页底栏全隐藏并复位 NORMAL（重显示时由下方按页重置态）。
		group(friend_bottom, std::size(friend_bottom), false, Button::State::NORMAL);
		group(friend_top, std::size(friend_top), false, Button::State::NORMAL);
		group(party_btns, std::size(party_btns), false, Button::State::NORMAL);
		group(union_btns, std::size(union_btns), false, Button::State::NORMAL);
		group(guild_btns, std::size(guild_btns), false, Button::State::NORMAL);
		group(blacklist_btns, std::size(blacklist_btns), false, Button::State::NORMAL);
		// 2026-12-14：家族笔形 Btnotice 在 ctor 单独创建、不在 guild_btns[] 内，
		// 原实现从不切 active → 非家族页仍绘制。纳入五页显隐：仅家族页可见。
		act(BT_GUILD_NOTICE, false);

		// 2) 当前页显示 + 置态（行级规则由 update_*_button_states 收窄）。
		switch (page)
		{
			case Tab::FRIEND:
				group(friend_top, std::size(friend_top), true, Button::State::NORMAL);
				group(friend_bottom, std::size(friend_bottom), true, Button::State::NORMAL);
				// 2026-12-02：在线可见/全部可见两钮互斥（SHOW_ALL 不进 friend_top 组，单独控制）。
				sync_show_toggle();
				// 顶部钮常亮（Angel SetButton 空态下 BtAddFriend/BtAddGroup/BtShowOnline 可点）。
				// 底栏 8 钮：无选中行 → 整组 DISABLED（CTabFriend::OnClick 规则）。
				update_friend_button_states();
				break;
			case Tab::PARTY:
				// Angel 组员页无行级 disable 函数 → SetButton 语义 = 整组 enable；
				// 已有队伍时 BtCreate 置灰（update_party_button_states）。
				group(party_btns, std::size(party_btns), true, Button::State::NORMAL);
				update_party_button_states();
				break;
			case Tab::GUILD:
			{
				// 未入会整组灰（oracle 家族帧），Btnotice 常亮（set_guild_buttons 处理）。
				const bool in_guild = !GuildModel::get().data().name.empty();
				group(guild_btns, std::size(guild_btns), true,
					in_guild ? Button::State::NORMAL : Button::State::DISABLED);
				act(BT_GUILD_NOTICE, true); // 家族页显示笔形钮（态由 set_guild_buttons 按 rank 控）
				set_guild_buttons(in_guild);
				break;
			}
			case Tab::UNION:
				group(union_btns, std::size(union_btns), true, Button::State::NORMAL);
				update_union_button_states();
				break;
			case Tab::BLACKLIST:
				group(blacklist_btns, std::size(blacklist_btns), true, Button::State::NORMAL);
				update_blacklist_button_states();
				break;
		}
	}

	void UIUserList::update_friend_button_states()
	{
		// r3：Angel CTabFriend::OnClick @0x91dba9 行级 disabled 规则
		// （好友数组 index：[4]Mod [5]Delete [6]Chat [7]Whisper [8]Message [9]Party [10]Block）：
		//   在线    → 7 行钮全亮
		//   离线    → {Chat,Whisper,Party} 亮（Angel {6,7,9}），其余灰
		//   被屏蔽  → 只 {Message} 亮 + BtBlock→BtUnBlock 贴图切换（本地无 block 位，
		//             此分支仅当模型携带 block 态时生效；当前无数据，不触发）
		//   无选中  → 7 行钮全灰（oracle 好友帧空态）
		const Buddy* b = friend_selected_cid > 0
			? BuddyListModel::get().find(friend_selected_cid) : nullptr;

		auto st = [&](uint16_t id, Button::State s)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(s);
		};

		if (!b)
		{
			static const uint16_t rowbtns[] = {
				BT_FRIEND_MOD, BT_FRIEND_DELETE2, BT_FRIEND_CHAT, BT_FRIEND_WHISPER,
				BT_FRIEND_MESSAGE, BT_FRIEND_PARTY, BT_FRIEND_BLOCK
			};
			for (uint16_t id : rowbtns)
				st(id, Button::State::DISABLED);
			return;
		}

		const bool blocked = false;	// s9 无 buddy block 数据位（见 notes r1 §7-4）
		st(BT_FRIEND_UNBLOCK, Button::State::NORMAL);

		if (blocked)
		{
			st(BT_FRIEND_MESSAGE, Button::State::NORMAL);
			st(BT_FRIEND_MOD, Button::State::DISABLED);
			st(BT_FRIEND_DELETE2, Button::State::DISABLED);
			st(BT_FRIEND_CHAT, Button::State::DISABLED);
			st(BT_FRIEND_WHISPER, Button::State::DISABLED);
			st(BT_FRIEND_PARTY, Button::State::DISABLED);
			st(BT_FRIEND_BLOCK, Button::State::DISABLED);
			if (auto it = buttons.find(BT_FRIEND_UNBLOCK); it != buttons.end() && it->second)
			{
				it->second->set_active(true);
				it->second->set_state(Button::State::NORMAL);
			}
			if (auto it = buttons.find(BT_FRIEND_BLOCK); it != buttons.end() && it->second)
				it->second->set_active(false);
			return;
		}

		if (auto it = buttons.find(BT_FRIEND_UNBLOCK); it != buttons.end() && it->second)
			it->second->set_active(false);
		if (auto it = buttons.find(BT_FRIEND_BLOCK); it != buttons.end() && it->second)
			it->second->set_active(true);

		if (b->online)
		{
			st(BT_FRIEND_MOD, Button::State::NORMAL);
			st(BT_FRIEND_DELETE2, Button::State::NORMAL);
			st(BT_FRIEND_CHAT, Button::State::NORMAL);
			st(BT_FRIEND_WHISPER, Button::State::NORMAL);
			st(BT_FRIEND_MESSAGE, Button::State::NORMAL);
			st(BT_FRIEND_PARTY, Button::State::NORMAL);
			st(BT_FRIEND_BLOCK, Button::State::NORMAL);
		}
		else
		{
			// 离线（Angel {6,7,9} = Chat/Whisper/Party 仍亮）
			st(BT_FRIEND_CHAT, Button::State::NORMAL);
			st(BT_FRIEND_WHISPER, Button::State::NORMAL);
			st(BT_FRIEND_PARTY, Button::State::NORMAL);
			st(BT_FRIEND_MOD, Button::State::DISABLED);
			st(BT_FRIEND_DELETE2, Button::State::DISABLED);
			st(BT_FRIEND_MESSAGE, Button::State::DISABLED);
			st(BT_FRIEND_BLOCK, Button::State::DISABLED);
		}
	}

	void UIUserList::update_party_button_states()
	{
		// Angel 组员页无行级规则（CTabParty 无 SetButton 更新函数）→ 通用钮整组亮。
		// 服务端权威前提收窄（s9/197 PartyOperationHandler + Party.expelFromParty@Party.java:431）：
		//   case 2 leave  : party==null 时直接 return → 未在队不可退；
		//   case 5 expel  : 仅 party.getLeader() 本人踢人生效；
		//   case 6 change : 原生语义为队长转让，非队长操作无效。
		const PartyModel& model = PartyModel::get();
		const Party& p = model.data();
		const int32_t self = Stage::get().get_player().get_oid();
		const bool in_party = p.in_party();
		const bool is_leader = in_party && p.leader > 0 && p.leader == self;
		const bool has_sel = in_party && party_selected_cid > 0
			&& model.find(party_selected_cid) != nullptr;

		auto st = [&](uint16_t id, bool on)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(on ? Button::State::NORMAL : Button::State::DISABLED);
		};

		// 无权限门槛的通用钮：邀请/搜索/血条开关/密语/队伍聊天（本地或服务端不查权限）。
		static const uint16_t plain[] = {
			BT_PARTY_INVITE2, BT_PARTY_SEARCH2, BT_PARTY_HP, BT_PARTY_WHISPER, BT_PARTY_CHAT
		};
		for (uint16_t id : plain)
			st(id, true);

		st(BT_PARTY_CREATE2, !in_party);
		st(BT_PARTY_WITHDRAW, in_party);
		// 踢人/换队长：队长专属，且需选中在队成员（button_pressed 按选中 cid 发包）。
		st(BT_PARTY_KICK, is_leader && has_sel);
		st(BT_PARTY_CHANGE_BOSS, is_leader && has_sel);
	}

	void UIUserList::update_union_button_states()
	{
		// W1.5/收口：对齐 Angel SetButton + CTabGuildAlliance 行级。
		// 未入盟：操作钮 DISABLED，笔形 Btnotice 常亮。
		// 入盟：Invite/Withdraw/Chat/Notice 常亮；Kick/Change/Up/Down 随选中亮
		// （Angel sub_914EB4/915983/91505B + s9 0x06/0x07/0x09 字段已对拍）。
		const AllianceData& a = AllianceModel::get().data();
		const bool in_all = a.in_alliance();
		const AllianceMember* sel = in_all && union_selected_cid > 0
			? AllianceModel::get().find(union_selected_cid) : nullptr;
		const bool has_sel = sel != nullptr;
		const int32_t self = Stage::get().get_player().get_oid();

		auto st = [&](uint16_t id, Button::State s)
		{
			auto it = buttons.find(id);
			if (it != buttons.end() && it->second)
				it->second->set_state(s);
		};

		st(BT_UNION_INVITE, in_all ? Button::State::NORMAL : Button::State::DISABLED);
		// s9 AllianceOperationHandler:80 退盟(0x02)要求自身为公会会长（guildRank==1）；
		// 普通公会成员代表不了公会 → 灰掉，避免点了被服务端静默丢弃。
		st(BT_UNION_WITHDRAW, (in_all && self_guild_rank() == 1)
			? Button::State::NORMAL : Button::State::DISABLED);
		st(BT_UNION_CHAT, in_all ? Button::State::NORMAL : Button::State::DISABLED);
		st(BT_UNION_WHERE, has_sel ? Button::State::NORMAL : Button::State::DISABLED);
		st(BT_UNION_WHISPER, has_sel ? Button::State::NORMAL : Button::State::DISABLED);
		st(BT_UNION_PARTYINVITE, has_sel ? Button::State::NORMAL : Button::State::DISABLED);
		// BtInfo = 职衔名窗 Toggle：入盟即亮（不依赖行选中）。
		st(BT_UNION_INFO, in_all ? Button::State::NORMAL : Button::State::DISABLED);
		// 功能前置（s9 AllianceOperationHandler:68/151）：管理类按钮需
		// allianceRank<=2（盟主/副盟主），否则即便选中行也灰掉。
		const bool can_manage = in_all && self_alliance_rank() <= 2;
		// s9 AllianceOperationHandler:151 / :178：踢出公会(0x06) 与 转让盟主(0x07)
		// 硬性要求 allianceRank==1（盟主）；副盟主(rank=2)点了同样被拒 → 仅盟主亮。
		const bool is_chief = in_all && self_alliance_rank() == 1;
		// 目标成员所属公会 id（盟主所在公会不可被踢：s9 Alliance.removeGuildFromAlliance
		// 命中 leaderGuildId 直接返 LEADER_GUILD；盟主公会 id 由自身成员 guild_id 取得）。
		const int32_t self_guild = GuildModel::get().data().id;
		const bool target_kickable = has_sel && sel->guild_id > 0
			&& sel->guild_id != self_guild && sel->id != self;
		st(BT_UNION_KICK, (target_kickable && is_chief)
			? Button::State::NORMAL : Button::State::DISABLED);

		// 转让盟主：s9 AllianceOperationHandler:184 + Alliance.changeLeader 要求
		// 目标 allianceRank==2（Jr.Master）且其公会 guildRank==1，否则返回 false。
		const bool target_next_leader = has_sel && sel->id != self
			&& sel->alliance_rank == 2 && sel->guild_rank == 1;
		st(BT_UNION_CHANGE, (target_next_leader && is_chief)
			? Button::State::NORMAL : Button::State::DISABLED);

		// 升降职：s9 AllianceOperationHandler:234 changePlayerAllianceRank
		// 把 newRank 限在 3..5 → 盟主(1)/副盟主(2) 行不可升降；自身亦不可升降。
		const bool target_rank_editable = has_sel && sel->id != self
			&& sel->alliance_rank >= 3 && sel->alliance_rank <= 5;
		st(BT_UNION_UP, (target_rank_editable && can_manage)
			? Button::State::NORMAL : Button::State::DISABLED);
		st(BT_UNION_DOWN, (target_rank_editable && can_manage)
			? Button::State::NORMAL : Button::State::DISABLED);
		// 邀请新公会进盟也需管理权。
		st(BT_UNION_INVITE, can_manage ? Button::State::NORMAL : Button::State::DISABLED);

		// Btnotice 公告：盟主/副盟主可改（allianceRank<=2），普通成员灰掉。
		st(BT_UNION_NOTICE, can_manage ? Button::State::NORMAL : Button::State::DISABLED);
	}

	void UIUserList::update_blacklist_button_states()
	{
		// r3：oracle 拒绝列表帧——「增加」常亮（黄绿态），「删除」无选中行灰。
		if (auto it = buttons.find(BT_BLACKLIST_ADD); it != buttons.end() && it->second)
			it->second->set_state(Button::State::NORMAL);
		if (auto it = buttons.find(BT_BLACKLIST_DELETE); it != buttons.end() && it->second)
			it->second->set_state(blacklist_selected > 0
				? Button::State::NORMAL : Button::State::DISABLED);
	}

	void UIUserList::refresh_from_models()
	{
		// handler 收包后的统一刷新入口：按钮态按当前页签重算。
		set_page_buttons(tab);
	}

	void UIUserList::draw_friend_tab(float) const
	{
		const BuddyListData& bl = BuddyListModel::get().data();

		// r3 live 实测对齐 oracle（native_friend_tab.png 像素扫描）：
		//   横幅 (12,50)、计数 (261,59)、分组蓝字 (16,112)、虚线 (102,112) 宽123、
		//   none (16,130)、目前位置 (12,313)。
		//   friend4（离线好友横幅）是筛选态顶横幅素材，不再当分组条画在 y=100
		//   （旧实现与 Default Group 文本叠死，真机截图确认）。
		//   friend1/friend3（相同频道/不同频道列头+分隔）oracle 空态不绘制。
		if (friend_banner)
			friend_banner.draw(position + Point<int16_t>(12, 50));
		friend_count_text.draw(position + Point<int16_t>(261, 59));
		friend_group_text.draw(position + Point<int16_t>(16, 112));
		if (friend_line)
			friend_line.draw(DrawArgument(position + Point<int16_t>(102, 112), Point<int16_t>(123, 0)));

		// P0：从 BuddyListModel 绘成员行；空列表才显示 none。
		int16_t y = FRIEND_ROW_Y;
		int16_t drawn = 0;
		const bool show_online_only = (friend_tab == Tab::FRIEND_ONLINE);

		for (const auto& b : bl.buddies)
		{
			if (show_online_only && !b.online)
				continue;
			if (drawn >= FRIEND_MAX_ROWS)
				break;

			// 2026-12-09按083复刻（CTabFriend_Draw.c）：好友行双列(x14名字/x142频道)+
			// 选中行底色块(ARGB 0xFF244768)。替代原单列拼串。
			const bool selected = (b.cid == friend_selected_cid);
			if (selected)
				ColorBox(128, FRIEND_ROW_H - 2, Color(0xFF244768u), 1.0f).draw(
					position + Point<int16_t>(8, y - 1));
			std::string name = b.name;
			if (!b.group.empty() && b.group != "All")
				name += " [" + b.group + "]";
			const Color::Name cname = selected ? Color::Name::MEDIUMBLUE : Color::Name::BLACK;
			Text name_t(Text::Font::A11M, Text::Alignment::LEFT, cname, name);
			name_t.draw(position + Point<int16_t>(14, y));
			std::string chan = b.online
				? Locale::format("common.channel", std::to_string(b.channel + 1))
				: Locale::text("common.offline");
			Text chan_t(Text::Font::A11M, Text::Alignment::LEFT, cname, chan);
			chan_t.draw(position + Point<int16_t>(142, y));
			y += FRIEND_ROW_H;
			drawn++;
		}

		if (drawn == 0)
			friend_none_text.draw(position + Point<int16_t>(16, FRIEND_ROW_Y));

		friend_location_text.draw(position + Point<int16_t>(12, 313));
		friends_slider.draw(position);
	}

	void UIUserList::draw_party_tab(float) const
	{
		const Party& p = PartyModel::get().data();

		if (party_online_banner)
			party_online_banner.draw(position + Point<int16_t>(12, 50));
		party_online_count_text.draw(position + Point<int16_t>(261, 59));
		if (party_col_header)
			party_col_header.draw(position + Point<int16_t>(12, 80));

		auto draw_party_rows = [&](bool online, int16_t rows_y, int16_t maxrows) -> int16_t
		{
			int16_t y = rows_y;
			int16_t drawn = 0;

			for (const auto& m : p.members)
			{
				if (m.id == 0 || m.online != online || drawn >= maxrows)
					continue;

				// 2026-12-14按 Angel 083 逐字复刻：CTabParty::Draw 三次 DrawTextA
				// nLeft = 25 / 125 / 205（angel-social-decompile-full.json key=CTabParty::Draw,
				// /*0x90c36b*//*0x90c406*//*0x90c4a4*/；facts.md:551/581/611），
				// 列间距 100/80。旧 24/108/200 是"84/92 换算"的臆测，与逐字不符。
				const Color::Name cname = (m.id == party_selected_cid)
					? Color::Name::MEDIUMBLUE : Color::Name::BLACK;
				std::string name = m.name;
				if (m.id == p.leader)
					name += " *";
				Text name_t(Text::Font::A11M, Text::Alignment::LEFT, cname, name);
				name_t.draw(position + Point<int16_t>(25, y));
				Text job_t(Text::Font::A11M, Text::Alignment::LEFT, cname,
					Job(static_cast<uint16_t>(m.job)).get_name());
				job_t.draw(position + Point<int16_t>(125, y));
				std::string lv = std::to_string(m.level);
				if (online)
					lv += " " + Locale::format("common.channel", std::to_string(m.channel + 1));
				else
					lv += " " + Locale::text("common.offline");
				Text lv_t(Text::Font::A11M, Text::Alignment::LEFT, cname, lv);
				lv_t.draw(position + Point<int16_t>(205, y));

				// r3：血条（BtHP 开关；083 CUIPartyHP / MinMS GAUGE_FILL_W=63）。
				// 保持 UserList 内嵌，不拆独立窗（round68 + 计划 W-M4）。
				if (party_hp_visible && partyhp_bar && partyhp_graduation)
					if (const auto* hp = PartyModel::get().member_hp(m.id))
					{
						int32_t cur = hp->first;
						int32_t max = hp->second;

						// IMG GaugeBar/bar 实测宽 63；勿用大于 63 的外框宽当填充上限。
						constexpr int16_t GAUGE_FILL_W = 63;
						const int16_t BAR_W = partyhp_bar.width() > 0
							? std::min<int16_t>(partyhp_bar.width(), GAUGE_FILL_W)
							: GAUGE_FILL_W;
						int16_t fill_w = static_cast<int16_t>(
							BAR_W * (max > 0 ? static_cast<double>(cur) / max : 0.0));
						if (fill_w < 0) fill_w = 0;
						if (fill_w > BAR_W) fill_w = BAR_W;

						// MinMS：NAME_DX=8 文本区旁；本窗行文案锚点 24，血条同列下移。
						Point<int16_t> at = position + Point<int16_t>(24, y + 16);
						partyhp_graduation.draw(DrawArgument(at));
						Range<int16_t> crop_right(0, static_cast<int16_t>(BAR_W - fill_w));
						partyhp_bar.draw(DrawArgument(at), {}, crop_right);
					}

				y += PARTY_ROW_H + (party_hp_visible ? 14 : 0);
				drawn++;
			}

			return drawn;
		};

		const int16_t online_drawn = draw_party_rows(true, PARTY_ONLINE_Y, PARTY_ONLINE_ROWS);
		if (online_drawn == 0)
			party_none_text.draw(position + Point<int16_t>(24, PARTY_ONLINE_Y));

		if (party_offline_banner)
			party_offline_banner.draw(position + Point<int16_t>(12, 131));
		party_offline_count_text.draw(position + Point<int16_t>(261, 140));
		if (party_col_header2)
			party_col_header2.draw(position + Point<int16_t>(12, 161));

		const int16_t offline_drawn = draw_party_rows(false, PARTY_OFFLINE_Y, PARTY_OFFLINE_ROWS);
		// 2026-12-09按083复刻：离线列表空时也显示none（此前返回值被忽略，离线none缺失）。
		if (offline_drawn == 0)
			party_none_text.draw(position + Point<int16_t>(24, PARTY_OFFLINE_Y));
		party_slider.draw(position);
	}

	void UIUserList::draw_blacklist_tab(float) const
	{
		if (blacklist_banner)
			blacklist_banner.draw(position + Point<int16_t>(12, 55));
		// 计数文案在 update() 同步（const 方法不重建布局），容量 26（oracle 帧「0/26」）。
		blacklist_count_text.draw(position + Point<int16_t>(233, 65));
		// 2026-12-09按083复刻：拒绝列表无列头/分隔线（CTabBlackList::Draw@0x918a9b全DrawTextA无bitmap），
		// 移除blacklist1列头与blacklist2分隔线多画，横幅下直接none。

		if (blacklist_names.empty())
		{
			// Angel CTabBlackList::Draw 空态 DrawTextA(nLeft:25, nTop:v88+4)。
			blacklist_none_text.draw(position + Point<int16_t>(25, BLACKLIST_ROW_Y + 4));
		}
		else
		{
			// 2026-12-14按 Angel CTabBlackList::Draw 逐字修正（angel-social-decompile-full.json）：
			//  - 行优先交替：v26=v84?0:128 (v84初值1)、if(!v84) v88+=18 → col=i%2,row=i/2；
			//    旧 col=i/13（列优先）与原生相反。
			//  - 选中背景条 (*(v31+140))(a2:v26+1,a3:v88,a4:128,a5:18,0xFF244768)
			//    → x=col*128+1, y=行顶；文字 DrawTextA(nLeft:v26+25,nTop:v85=v88+4)
			//    → x=col*128+25, y=行顶+4（条比文字左24px/上4px）。
			//    旧条/文字仅差 x2/y0，与逐字不符。
			for (size_t i = 0; i < blacklist_names.size() && i < BLACKLIST_CAPACITY; i++)
			{
				const int16_t col = static_cast<int16_t>(i % 2);       // 0左/1右（行优先）
				const int16_t rowidx = static_cast<int16_t>(i / 2);
				const int16_t ry = static_cast<int16_t>(BLACKLIST_ROW_Y + rowidx * BLACKLIST_ROW_H);
				const bool selected = (static_cast<int32_t>(i) + 1 == blacklist_selected);
				if (selected)
					ColorBox(128, BLACKLIST_ROW_H, Color(0xFF244768u), 1.0f).draw(
						position + Point<int16_t>(col * 128 + 1, ry));
				Text row(Text::Font::A11M, Text::Alignment::LEFT,
					selected ? Color::Name::MEDIUMBLUE : Color::Name::BLACK,
					blacklist_names[i]);
				row.draw(position + Point<int16_t>(col * 128 + 25, ry + 4));
			}
		}

		blacklist_slider.draw(position);
	}

	int32_t UIUserList::blacklist_row_at(Point<int16_t> cursorpos) const
	{
		const Point<int16_t> rel(
			static_cast<int16_t>(cursorpos.x() - position.x()),
			static_cast<int16_t>(cursorpos.y() - position.y()));

		if (rel.x() < 12 || rel.x() > 280)
			return 0;

		// 2026-12-14：与绘制同源改行优先（绘制 col=i%2,row=i/2），命中 idx=rowidx*2+col。
		// 左列文字 x≈25 / 右列 x≈153，分界仍取 x140；行带 18px。
		const int16_t col = (rel.x() > 140) ? 1 : 0;
		const int16_t rowidx = static_cast<int16_t>((rel.y() - BLACKLIST_ROW_Y) / BLACKLIST_ROW_H);
		if (rel.y() < BLACKLIST_ROW_Y || rowidx < 0 || rowidx >= 13)
			return 0;
		const int32_t idx = rowidx * 2 + col;
		if (static_cast<size_t>(idx) >= blacklist_names.size())
			return 0;
		return idx + 1;
	}

	int32_t UIUserList::union_row_at(Point<int16_t> cursorpos) const
	{
		const AllianceData& a = AllianceModel::get().data();
		if (!a.in_alliance())
			return 0;

		const Point<int16_t> rel(
			static_cast<int16_t>(cursorpos.x() - position.x()),
			static_cast<int16_t>(cursorpos.y() - position.y()));

		if (rel.x() < 12 || rel.x() > 280)
			return 0;

		constexpr int16_t ROW_Y = 140;
		constexpr int16_t ROW_H = 17;
		constexpr int16_t MAX_ROWS = 10;

		if (rel.y() < ROW_Y)
			return 0;

		const int16_t row = static_cast<int16_t>((rel.y() - ROW_Y) / ROW_H);
		if (row < 0 || row >= MAX_ROWS)
			return 0;

		int16_t drawn = 0;
		for (const auto& m : a.members)
		{
			if (drawn == row)
				return m.id;
			if (++drawn >= MAX_ROWS)
				break;
		}
		return 0;
	}

	void UIUserList::draw_union_tab(float) const
	{
		const AllianceData& a = AllianceModel::get().data();

		// 空态（尚未加入联盟）：只画提示条 +「还未加入联盟。」
		if (!a.in_alliance())
		{
			if (union_notice_bar)
				union_notice_bar.draw(position + Point<int16_t>(12, 52));
			union_none_text.draw(position + Point<int16_t>(104, 58));
			union_slider.draw(position);
			return;
		}

		// 入盟态：公告条 + 横幅/列头 + 成员行（Angel CTabGuildAlliance GUILDITEM）。
		if (union_notice_bar)
			union_notice_bar.draw(position + Point<int16_t>(12, 52));
		union_notice_text.draw(position + Point<int16_t>(16, 56));

		if (union_banner)
			union_banner.draw(position + Point<int16_t>(12, 78));
		union_count_text.draw(position + Point<int16_t>(240, 83));

		if (union_col_header)
			union_col_header.draw(position + Point<int16_t>(12, 110));

		constexpr int16_t ROW_Y = 140;
		constexpr int16_t ROW_H = 17;
		constexpr int16_t MAX_ROWS = 10;
		int16_t y = ROW_Y;
		int16_t drawn = 0;

		for (const auto& m : a.members)
		{
			if (drawn >= MAX_ROWS)
				break;

			const Color::Name cname = (m.id == union_selected_cid)
				? Color::Name::TORCHRED : Color::Name::BLACK;
			Text name(Text::Font::A11M, Text::Alignment::LEFT, cname, m.name);
			name.draw(position + Point<int16_t>(27, y));

			Text job(Text::Font::A11M, Text::Alignment::LEFT, cname,
				Job(static_cast<uint16_t>(m.job)).get_name());
			job.draw(position + Point<int16_t>(114, y));

			Text lv(Text::Font::A11M, Text::Alignment::LEFT, cname, std::to_string(m.level));
			lv.draw(position + Point<int16_t>(179, y));

			const std::string rank = (m.alliance_rank >= 1 && m.alliance_rank <= 5)
				? a.rank_titles[m.alliance_rank - 1] : std::string();
			Text rk(Text::Font::A11M, Text::Alignment::LEFT, cname, rank);
			rk.draw(position + Point<int16_t>(222, y));

			y = static_cast<int16_t>(y + ROW_H);
			drawn++;
		}

		if (drawn == 0)
			guild_none_row_text.draw(position + Point<int16_t>(27, ROW_Y));

		union_slider.draw(position);
	}

	std::string UIUserList::get_cur_location()
	{
		// 好友页「目前位置 - <地图名>」：动态取当前地图名（与 UIMiniMap/UIWorldMap
		// 同款 NxHelper::Map 入口），不再写死 "Henesys Market"（旧硬编码换图后不刷新）。
		// 未加载 String.nx / node 缺失时回退为空串，由调用方文案「目前位置 - 」兜底。
		const int32_t mapid = Stage::get().get_mapid();
		const std::string name = NxHelper::Map::get_map_info_by_id(mapid).name;
		return name.empty() ? std::to_string(mapid) : name;
	}
}
