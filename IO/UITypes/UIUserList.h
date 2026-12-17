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
#include "../Components/Textfield.h"
#include "../../Graphics/LocalPngTexture.h"

namespace ms
{
	class UIUserList : public UIDragElement<PosUSERLIST>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::USERLIST;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIUserList(uint16_t tab);

		void draw(float inter) const override;
		// 2026-12-09: 五页签九宫格底板绘制。
		void draw_tab_baselines() const;
		// 2026-12-14：正确端 tab 激活态是粉底白字；当前资源包 Tab/enabled|disabled
		// 逐像素相同（纯文字帧、无粉底），故从正确端 oracle 帧逐像素重建粉色渐变底，
		// draw() 中先画底再让文字帧叠上（LocalPngTexture，独立 atlas）。
		void draw_active_tab_baseline() const;
		void update() override;

		void send_key(int32_t keycode, bool pressed, bool escape) override;
		// 家族页成员行不是按钮，须在光标事件里自行命中（选中态供底部行操作使用）。
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;

		UIElement::Type get_type() const override;

		// Angel CUIUserList 顶层页签顺序（OnCreate / SetButton @0x91e073）：
		// FRIEND=0 / PARTY=1 / GUILD=2 / GUILD_ALLIANCE=3 / BLACKLIST=4。
		// 子页签（PARTY_MINE 等）数值不再与 Buttons::BT_TAB_* 巧合对齐；
		// change_*_tab / button_pressed 必须显式映射，禁止 change_tab(buttonid)。
		enum Tab
		{
			FRIEND,
			PARTY,
			GUILD,
			UNION,
			BLACKLIST,
			PARTY_MINE,
			PARTY_SEARCH,
			FRIEND_ALL,
			FRIEND_ONLINE
		};

		void change_tab(uint8_t tabid);
		uint16_t get_tab();
		// r3（2026-11-16）：handler 收包后的统一刷新入口（按当前页签重算按钮态）。
		void refresh_from_models();
		// 悄悄话收件人（UIChat/UIChatBar 消费；旧 UIBuddyList::get_selected_cid 退役替代）。
		int32_t get_friend_selected_cid() const { return friend_selected_cid; }
		int32_t get_party_selected_cid() const { return party_selected_cid; }
	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		void change_party_tab(uint8_t tabid);
		void change_friend_tab(uint8_t tabid);
		std::string get_cur_location();
		// 家族页（2026-11-07）：绘制 / 行命中 / 行操作路由
		void draw_guild_tab(float alpha) const;
		int32_t guild_row_at(Point<int16_t> cursorpos, bool* online_list = nullptr) const;
		// r3：灰显语义（DISABLED 贴图仍在绘制，不响应光标）——Angel SetButton
		// 「页签整组 enable/disable」的对位实现。on=false → DISABLED，不再隐藏。
		void set_guild_buttons(bool on);
		// 功能前置：玩家自身公会/联盟职位（rank≤2=会长/副会长，有管理权；
		// rank 5=最低级）。从成员列表按自身 oid 取，无需新协议字段。
		int32_t self_guild_rank() const;
		int32_t self_alliance_rank() const;
		// 2026-11-08 五页签运行时节点还原（evidence/userlist_runtime_nodes.txt 为权威）
		void bind_runtime_assets();
		void draw_friend_tab(float alpha) const;
		void draw_party_tab(float alpha) const;
		void draw_blacklist_tab(float alpha) const;
		void draw_union_tab(float alpha) const;
		// W1.5：联盟成员行命中（cid）；未入盟恒 0。
		int32_t union_row_at(Point<int16_t> cursorpos) const;
		// r3：数据驱动按钮态（Angel CTabFriend::OnClick 行级规则 / 空态整组灰）
		void set_page_buttons(uint8_t page);
		void sync_show_toggle(); // 2026-12-02 在线可见/全部可见互斥
		void update_friend_button_states();
		void update_party_button_states();
		void update_union_button_states();
		void update_blacklist_button_states();
		static uint16_t tab_button(uint8_t page);

		enum Buttons
		{
			BT_TAB_FRIEND,
			BT_TAB_PARTY,
			BT_TAB_GUILD,
			BT_TAB_BLACKLIST,
			BT_TAB_PARTY_MINE,
			BT_TAB_PARTY_SEARCH,
			BT_TAB_FRIEND_ALL,
			BT_TAB_FRIEND_ONLINE,
			BT_CLOSE,
			BT_PARTY_CREATE,
			BT_PARTY_INVITE,
			BT_PARTY_LEAVE,
			BT_PARTY_SETTINGS,
			BT_PARTY_SEARCH_LEVEL,
			BT_PARTY_SEARCH_INVITE,
			BT_FRIEND_ADD,
			BT_FRIEND_ADD_GROUP,
			BT_FRIEND_EXPAND,
			BT_FRIEND_MESSENGER,
			BT_FRIEND_GROUP_0,
			BT_BLACKLIST_ADD,
			BT_BLACKLIST_DELETE,
			// 家族页钮（GuildInfo 子树烘焙件；路由见 cpp）
			BT_GUILD_INVITE,		// BtInvite 邀请
			BT_GUILD_WITHDRAW,		// BtWithdraw 出去（离会）
			BT_GUILD_KICK,			// BtKick 删除
			BT_GUILD_WHO,			// BtWhere 位置
			BT_GUILD_WHISPER,		// BtWhisper 悄悄话
			BT_GUILD_CHAT,			// BtChat 对话（家族频道）
			BT_GUILD_RANKUP,		// BtUp 地位↑
			BT_GUILD_RANKDOWN,		// BtDown 地位↓
			BT_GUILD_NOTICE,		// Btnotice 通知
			BT_GUILD_BBS,			// BtGuildBBS 留言板
			BT_GUILD_PARTYINVITE,	// BtPartyInvite 邀请组队
			BT_GUILD_INFO,			// BtInfo 资料
			// 原生页签条第四格「家族联盟」（Tab3 贴图）：无联盟时画 disabled 态。
			BT_TAB_UNION,
			// ---- 2026-11-08 追加：按运行时 UIWindow.img/UserList 节点树绑定 ----
			// 追加在末尾，保证上面所有既有枚举值不变（旧路由与 BT_TAB_FRIEND + tab 仍可用）。
			// 好友页（Friend 子树）
			BT_FRIEND_SHOW_ALL, BT_FRIEND_SHOW_ONLINE,
			BT_FRIEND_WHISPER, BT_FRIEND_PARTY, BT_FRIEND_WHERE,
			BT_FRIEND_MATE, BT_FRIEND_MOD, BT_FRIEND_MESSAGE,
			BT_FRIEND_BLOCK, BT_FRIEND_UNBLOCK, BT_FRIEND_DELETE2,
			BT_FRIEND_GROUP_WHISPER, BT_FRIEND_GROUP_MOD, BT_FRIEND_ADD2,
			// 组员页（Party 子树）
			BT_PARTY_CREATE2, BT_PARTY_INVITE2, BT_PARTY_WITHDRAW,
			BT_PARTY_KICK, BT_PARTY_CHANGE_BOSS, BT_PARTY_SEARCH2,
			BT_PARTY_HP, BT_PARTY_WHISPER, BT_PARTY_CHAT,
			// 家族联盟页（GuildUnion 子树，与 Guild/GuildInfo 同名不同父）
			BT_UNION_INVITE, BT_UNION_KICK, BT_UNION_CHANGE,
			BT_UNION_NOTICE, BT_UNION_WHISPER, BT_UNION_PARTYINVITE,
			BT_UNION_WHERE, BT_UNION_CHAT, BT_UNION_INFO,
			BT_UNION_UP, BT_UNION_DOWN, BT_UNION_WITHDRAW,
			// 家族页补充（GuildInfo 下此前遗漏的节点）
			BT_GUILD_BOARD, BT_GUILD_CHANGE,
			// r3：好友底栏 BtChat（Angel 2016 (99,341)），此前底栏 12 钮无此 id。
			BT_FRIEND_CHAT,
			BT_PAGE_LAST
		};

		uint16_t tab;
		nl::node UserList;
		Texture background;

		// 正确端 tab 激活粉底（5 格各一张，来自 oracle 帧逐像素重建）。
		static constexpr size_t TAB_PINK_ATLAS_BASE = 0x4D535553ull; // 'MSUS'
		LocalPngTexture tab_pink[5];

		// Party tab
		uint16_t party_tab;
		Texture party_title;
		Texture party_mine_grid[5];
		Texture party_search_grid[3];
		Text party_mine_name;
		Slider party_slider;

		// Buddy tab
		uint16_t friend_tab;
		int friend_count = 0;
		// 083 好友上限 25（正确截图「0/25」；旧 50 是 Journey/v095 残留）。
		int friend_total = 25;
		std::vector<Sprite> friend_sprites;
		Texture friend_grid[4];
		Text friends_online_text;
		Text friends_cur_location;
		Text friends_name;
		Text friends_group_name;
		Slider friends_slider;

		// Blacklist tab（083 无个人/公会子页签，仅单一列表）
		Texture blacklist_title;
		Texture blacklist_grid[3];
		Text blacklist_name;
		// r3：本地拒绝列表（s9 无黑名单协议，Angel OnAdd 是客户端本地列表+广播包，
		// 这里只做本地闭环：增加/删除/选中/行渲染；FindPlayer 仍作检索代理）。
		// 拒绝列表本地持久化（v83 CConfig::LoadBlackList 语义，s9 无下发）。
		void load_blacklist();
		void save_blacklist() const;
		std::vector<std::string> blacklist_names;
		int32_t blacklist_selected = 0;		// 行号（1 基），0 = 无
		static constexpr int16_t BLACKLIST_ROW_Y = 86;	// r3 oracle：none 文本顶 y86
		static constexpr int16_t BLACKLIST_ROW_H = 18; // 2026-12-09按083: CTabBlackList::Draw行步进18
		static constexpr size_t BLACKLIST_CAPACITY = 26;
		int32_t blacklist_row_at(Point<int16_t> cursorpos) const;

		// Guild tab（家族页 = 083 原版「玩家列表 & 家族」共用窗第 3 页签，
		// 2026-11-07 切片；数据源 GuildModel，非 UIGuild 浮窗实例）
		// 布局 = 原生截图「好友、组员、家族、家族联盟、拒绝列表.png」行带实测
		// （tools/_measure_academy.py colband/rowband，evidence/guildpage/）。
		Texture guild_notice_bar;		// guildinfo6 282x20 公告白条 @(12,78)
		Texture guild_online_banner;	// guildinfo0 281x27 「在线家族」 @(12,111)
		Texture guild_offline_banner;	// guildinfo1 281x27 「离线家族」 @(12,189)
		Texture guild_col_header;		// guildinfo7 281x18 列头（名字/职业/等级/地位）@(12,139)
		Text guild_notice_text;			// 公告文字（白条内）
		Text guild_none_text;			// 米色标题条上的「没有参加的家族」
		int32_t guild_selected_cid = 0;
		// P1：好友/组员行选中（cid），供 Whisper/Where/Delete 等钮直接消费，免二次 SoftKey 输名。
		int32_t friend_selected_cid = 0;
		int32_t party_selected_cid = 0;
		int32_t friend_row_at(Point<int16_t> cursorpos) const;	// → cid，0 无
		int32_t party_row_at(Point<int16_t> cursorpos) const;

		// ---- 2026-11-08 五页签运行时资源（全部取自 UIWindow.img/UserList 真实节点） ----
		// 落位为 5 张 oracle 帧的目视初值，后续用 layout.py 逐格校准（见 notes §7）。
		// 好友页：Friend/friend0..6、icon0..5
		Texture friend_banner;			// friend0 281x27 「管理朋友」
		Texture friend_group_bar;		// friend4 281x27 分组横条
		Texture friend_col_header;		// friend1 281x19
		Texture friend_col_header2;		// friend5 281x18
		Texture friend_separator;		// friend3 281x6
		Texture friend_line;			// friend6 306x1
		Text friend_count_text;			// (0/25)
		Text friend_group_text;			// Default Group(0/0)
		Text friend_none_text;			// none
		Text friend_location_text;		// 目前位置 - xx
		int32_t friend_location_mapid = -1;	// 上次写入位置文案的 mapid，换图才重算（避免逐帧 String.nx 查询）
		// 组员页：Party/party0..5、icon0/1
		Texture party_online_banner;	// party0 281x27
		Texture party_offline_banner;	// party4 281x27
		Texture party_col_header;		// party1 279x18
		Texture party_col_header2;		// party5 279x18
		Texture party_separator;		// party2 279x4
		Text party_online_count_text;	// 0/0
		Text party_offline_count_text;	// 0/0
		Text party_none_text;
		// 拒绝列表：BlackList/blacklist0..2
		Texture blacklist_banner;		// blacklist0 281x27
		Texture blacklist_col_header;	// blacklist1 281x18
		Texture blacklist_separator;	// blacklist2 281x6
		Text blacklist_count_text;		// 0/26
		Text blacklist_none_text;
		Slider blacklist_slider;
		// 家族联盟：GuildUnion/guildinfo0,2,3,4,5,6,7 + 独立 backgrnd
		// W1.5：入盟态读 AllianceModel（Angel CTabGuildAlliance GUILDITEM 行）。
		Texture union_notice_bar;		// guildinfo6 282x20
		Texture union_banner;			// guildinfo0 281x27
		Texture union_col_header;		// guildinfo2 281x18
		Texture union_col_header2;		// guildinfo3 281x18
		Texture union_separator;		// guildinfo4 281x1
		Text union_none_text;			// 还未加入联盟。
		Text union_notice_text;			// 入盟公告
		Text union_count_text;			// 在线/总数
		int32_t union_selected_cid = 0;
		Slider union_slider;
		// 家族页补齐
		Texture guild_col_header2;		// guildinfo3 281x18
		Texture guild_separator;		// guildinfo4 280x1
		Texture guild_mark;				// guildmark 20x20
		Text guild_online_count_text;	// [0/0]
		Text guild_offline_count_text;	// [1/1]
		// 2026-12-09: 每组第二枚页码计数 [页/总页]（083 CTabGuild::Draw 每横幅两组）。
		Text guild_online_page_text;
		Text guild_offline_page_text;
		Text guild_none_row_text;		// none
		Slider guild_slider;
		// 当前页签选中行（好友/组队/拒绝/联盟空态下仅占位，行数据待真机联调）
		int32_t page_selected_row = -1;
		// r3：组员页血条（083 CUIPartyHP 画法并入共用窗；资源 GaugeBar bar+graduation）
		Texture partyhp_bar;
		Texture partyhp_graduation;
		bool party_hp_visible = false;
	};
}