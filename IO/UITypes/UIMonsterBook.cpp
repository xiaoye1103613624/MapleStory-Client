////////////////////////////////////////////////////////////////////////////////
//	怪物图鉴 v83 书本双页实现（D2 修复）。坐标三方对齐，见 UIMonsterBook.h 头注。
////////////////////////////////////////////////////////////////////////////////
#include "UIMonsterBook.h"
#include "UISoftKey.h"
#include "../UI.h"
#include "UIMiscShells.h"

#include "../Components/MapleButton.h"
#include "../../Gameplay/Stage.h"
#include "../../Net/Packets/MonsterBookPackets.h"
#include "../../Util/Locale.h"
#include "../../Util/Misc.h"  // 2026-12-01：NxHelper::Map::get_map_info_by_id（地图名）
#include "../../Data/ItemData.h" // 2026-12-01：掉落道具名
#include "../../Util/UiAssetResolve.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <map>
#include <string>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	int32_t UIMonsterBook::mob_id_for_card(int16_t card_suffix)
	{
#ifdef USE_NX
		// 懒建：MonsterBook.img/<mobId>/reward 内 238xxxx → suffix=item%10000。
		// 342 条实测 suffix 无碰撞（_tools/_mb_card_map.py）。
		static std::map<int16_t, int32_t> suffix_to_mob;
		static bool loaded = false;

		if (!loaded)
		{
			loaded = true;
			nl::node root = nl::nx::String["MonsterBook.img"];

			if (root)
			{
				for (const nl::node& mobnode : root)
				{
					const std::string& n = mobnode.name();
					if (n.empty() || n[0] < '0' || n[0] > '9')
						continue;

					const int32_t mobid = static_cast<int32_t>(std::atoi(n.c_str()));
					if (mobid <= 0)
						continue;

					nl::node reward = mobnode["reward"];
					if (!reward)
						continue;

					for (const nl::node& r : reward)
					{
						const int32_t item = static_cast<int32_t>(r.get_integer());
						if (item / 10000 != 238)
							continue;

						suffix_to_mob[static_cast<int16_t>(item % 10000)] = mobid;
						break;
					}
				}

				LOG(LOG_INFO, "UIMonsterBook: card→mob map size=" << suffix_to_mob.size());
			}
			else
			{
				LOG(LOG_WARN, "UIMonsterBook: String/MonsterBook.img missing");
			}
		}

		const auto it = suffix_to_mob.find(card_suffix);
		return it != suffix_to_mob.end() ? it->second : 0;
#else
		(void)card_suffix;
		return 0;
#endif
	}

	std::string UIMonsterBook::mob_name_of(int32_t mob_id)
	{
#ifdef USE_NX
		if (mob_id <= 0)
			return {};

		nl::node n = nl::nx::String["Mob.img"][std::to_string(mob_id)]["name"];
		if (n)
			return n.get_string();
#endif
		(void)mob_id;
		return {};
	}

	UIMonsterBook::MobBookStats UIMonsterBook::mob_book_stats(int32_t mob_id)
	{
		MobBookStats st;
#ifdef USE_NX
		if (mob_id <= 0)
			return st;
		const std::string strid = ms::string_format::extend_id(mob_id, 7);
		nl::node info = ms::entity::node("Mob", strid + ".img")["info"];
		if (info)
		{
			// 与 Mob.cpp:43/52 同数据源：info/level、info/maxHP；maxMP 部分版本缺失→0。
			st.level = static_cast<int32_t>(info["level"].get_integer());
			st.maxhp = static_cast<int32_t>(info["maxHP"].get_integer());
			st.maxmp = static_cast<int32_t>(info["maxMP"].get_integer());
			if (st.level < 0) st.level = 0;
			if (st.maxhp < 0) st.maxhp = 0;
			if (st.maxmp < 0) st.maxmp = 0;
		}
#else
		(void)mob_id;
#endif
		return st;
	}

	// 布局基点：backgrnd(475x349) 在窗内的落点。原生帧里 LeftTab 探出底图
	// 左沿 7px、RightTab 探出右沿 ~27px（怪物手册.png 模板匹配 rel=(-7,131+) /
	// (450,30+)），故窗原点给底图留 (10,0) 左边距、窗宽 516。
	static constexpr int16_t ORG_X = 10;
	static constexpr int16_t ORG_Y = 0;

	UIMonsterBook::UIMonsterBook() :
		// 2026-12-22 蓝军 B0-1/B0-2 收口：083 全部立即数相对 backgrnd 原点
		// （r27-oracle MonsterBook.json 全部 agree≈1.0）。本端把 ORG_X 吸收进
		// position 后，搜索框/按钮/页签/覆盖帧统一用 083 立即数，不再各自 +ORG_X。
		search_field(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
			Rectangle<int16_t>(49, 30, 49 + 120, 30 + 16), 24),
		page_label(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::BLACK, ""),
		status_line(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR, ""),
		// 2026-12-13：右页 tab 内容，maxwidth=196 自动换行（对齐原生 220px 故事板）
		tab_content(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, "", 196)
	{
		dimension = Point<int16_t>(516, 349);
		dragarea = Point<int16_t>(dimension.x(), 20);

		// 2026-12-14：搜索输入文字垂直居中到 16px 槽（Textfield.h:65 center_text_vertically）。
		// FreeType 基线在 y，默认 text_shift=(0,0) 会把墨迹画在白槽上方，与右侧 BtSearch
		// 放大镜钮（中心 y≈槽中央）不在一条水平线——真机反馈"搜索框与右边组件不齐"。
		search_field.center_text_vertically(16);

		for (uint8_t i = 0; i < 3; ++i)
			info_line[i] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, "");

		// 基本情报页数值列：RIGHT 对齐，填在 infoPage 印死标签右侧。
		for (uint8_t i = 0; i < 5; ++i)
			stats_value[i] = Text(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::BLACK, "");


#ifdef USE_NX
		nl::node root = UiAssetResolve::window("MonsterBook");

		if (!UiAssetResolve::usable(root))
		{
			LOG(LOG_WARN, "UIMonsterBook: UIWindow.img/MonsterBook missing — inactive");
			return;
		}

		has_assets = true;

		// ---- 13 节点全绑（orange-wz 实测清单）----
		backgrnd = Texture(root["backgrnd"]);			// 475x349 书本底
		infoPage = Texture(root["infoPage"]);			// 左页 170x231 @(40,35)
		cardSlot = Texture(root["cardSlot"]);			// 右页 174x256 @(261,53)
		has_grid = UiAssetResolve::usable(root["cardSlot"]);
		selectOv = Texture(root["select"]);				// 选中框 31x42 origin(2,40)
		coverOv = Texture(root["cover"]);				// 封面框 31x42 origin(2,40)
		fullMark = Texture(root["fullMark"]);			// 全套标记 7x11

		for (int32_t i = 0; i < 8; ++i)
		{
			if (UiAssetResolve::usable(root["icon"][i]))
				cell_icon.push_back(Texture(root["icon"][i]));	// 卡片占位 22x27
		}

		// 按钮：id 沿用 Angel sub_86256D 立即数（相对底图），全部加 ORG_X 统一坐标系。
		const Point<int16_t> BtClose_pos(ORG_X + 429, 8);
		const Point<int16_t> BtSearch_pos(ORG_X + 175, 29);
		const Point<int16_t> arrow_prev_card(ORG_X + 48, 285);
		const Point<int16_t> arrow_next_card(ORG_X + 185, 285);
		// 右页翻页箭头（Angel 仍建；卡片页主翻页用左组）
		const Point<int16_t> arrow_prev_page(ORG_X + 270, 285);
		const Point<int16_t> arrow_next_page(ORG_X + 407, 285);

		if (UiAssetResolve::usable(root["BtClose"]))
			try_maple_btn(buttons, Buttons::BtClose, root["BtClose"], BtClose_pos, "mb BtClose");
		else if (nl::node close = UiAssetResolve::close_btn())
			buttons[Buttons::BtClose] = std::make_unique<MapleButton>(close, BtClose_pos);

		try_maple_btn(buttons, Buttons::BtSearch, root["BtSearch"], BtSearch_pos, "mb BtSearch");
		try_maple_btn(buttons, Buttons::BtPrevCard, root["arrowLeft"], arrow_prev_card, "mb arrowL card");
		try_maple_btn(buttons, Buttons::BtNextCard, root["arrowRight"], arrow_next_card, "mb arrowR card");
		try_maple_btn(buttons, Buttons::BtPrevPage, root["arrowLeft"], arrow_prev_page, "mb arrowL page");
		try_maple_btn(buttons, Buttons::BtNextPage, root["arrowRight"], arrow_next_page, "mb arrowR page");

		// 9 张便签（LeftTab 0..8，原生 UpdateCheckList @0x867be6 勾选态）
		// 2026-12-14：selected 激活帧独立加载，由 draw 按 active_note 覆盖绘制
		// （对齐 RightTab 范式；MapleButton 状态机无 selected 态）。
		for (int16_t i = 0; i < NOTE_COUNT; ++i)
		{
			const Point<int16_t> p(ORG_X - 7, 131 + 20 * i);	// d2_tab_anchor SAD=0.0 + ORG_X
			if (try_maple_btn(buttons, static_cast<uint16_t>(Buttons::BtNote0 + i),
				root["LeftTab"][i], p, "mb LeftTab"))
			{
				note_icon.push_back(Texture(root["LeftTab"][i]["normal"]["0"]));
			}
			if (UiAssetResolve::usable(root["LeftTab"][i]["selected"]["0"]))
				note_selected.push_back(Texture(root["LeftTab"][i]["selected"]["0"]));
			else
				note_selected.emplace_back(); // 占位保索引对齐
		}

		// 2026-12-14：补原生素材 —— LeftTabInfo/0 信息牌（normal/selected 两帧）
		if (UiAssetResolve::usable(root["LeftTabInfo"]["0"]["normal"]["0"]))
			left_tab_info_normal = Texture(root["LeftTabInfo"]["0"]["normal"]["0"]);
		if (UiAssetResolve::usable(root["LeftTabInfo"]["0"]["selected"]["0"]))
			left_tab_info_selected = Texture(root["LeftTabInfo"]["0"]["selected"]["0"]);

		// 2026-12-14：补原生素材 —— 右键封面菜单 ContextMenu 三切片 + 两按钮。
		// 菜单按钮平时隐藏（rightclick 打开时才 set_active(true)）。
		if (UiAssetResolve::usable(root["ContextMenu"]["t"]))
			cover_menu_top = Texture(root["ContextMenu"]["t"]);
		if (UiAssetResolve::usable(root["ContextMenu"]["c"]))
			cover_menu_center = Texture(root["ContextMenu"]["c"]);
		if (UiAssetResolve::usable(root["ContextMenu"]["s"]))
			cover_menu_bottom = Texture(root["ContextMenu"]["s"]);
		// 按钮位置相对菜单左上（原生 CUIContextMenu 9,5 / 9,20）；用 try_maple_btn
		// 建在 (0,0) 基准，draw 时以 cover_menu_origin 为父位偏移绘制（见 draw）。
		if (UiAssetResolve::usable(root["ContextMenu"]["BtRegister"]))
			try_maple_btn(buttons, Buttons::BtCoverRegister, root["ContextMenu"]["BtRegister"],
				Point<int16_t>(COVER_BT_REGISTER_X, COVER_BT_REGISTER_Y), "mb ContextMenu/BtRegister");
		if (UiAssetResolve::usable(root["ContextMenu"]["BtRelease"]))
			try_maple_btn(buttons, Buttons::BtCoverRelease, root["ContextMenu"]["BtRelease"],
				Point<int16_t>(COVER_BT_RELEASE_X, COVER_BT_RELEASE_Y), "mb ContextMenu/BtRelease");
		if (auto it = buttons.find(Buttons::BtCoverRegister); it != buttons.end() && it->second)
			it->second->set_active(false);
		if (auto it = buttons.find(Buttons::BtCoverRelease); it != buttons.end() && it->second)
			it->second->set_active(false);

		// 右列 4 页签（RightTab 0..3，怪物手册.png 行带 y=30+39i）
		for (int16_t i = 0; i < INFOTAB_COUNT; ++i)
		{
			try_maple_btn(buttons, static_cast<uint16_t>(Buttons::BtInfoTab0 + i),
				root["RightTab"][i], Point<int16_t>(ORG_X + 450, 30 + 39 * i), "mb RightTab");
			// 2026-12-12：selected 激活帧（66×39）MapleButton 状态机用不到，独立加载，
			// 由 draw 按 active_infotab 覆盖绘制在当前签上（对齐原生选中的更宽粉色页签）。
			if (UiAssetResolve::usable(root["RightTab"][i]["selected"]["0"]))
				info_tab_selected.push_back(Texture(root["RightTab"][i]["selected"]["0"]));
			else
				info_tab_selected.emplace_back(); // 占位保索引对齐
		}
#endif

		// 首次打开（用户尚未拖动过）按当前视口居中；拖动后由基类 save(position)
		// 写入 Setting<PosMONSTERBOOK>，再次打开时 center_if_position_unset 不再干预。
		center_if_position_unset(dimension);

		// 2026-12-22 蓝军 B0-2 收口：position 是 UIDragElement 持久化坐标，禁止 shift
		// （否则每次重开累积 +ORG_X）。改为统一以 org=position+(ORG_X,ORG_Y) 为底图原点，
		// 所有 083 立即数控件（搜索框/按钮/页签/覆盖帧/菜单）一律加 ORG_X，与底图同系。
		load_cards();
		sync_infotab_indicators();	// 右标签初始激活态（默认 tab 0 = 基本情报）
		// 2026-12-01 修正：原生首页是"汇总信息页"（无选中卡），不自动选中任何卡。
		// 上轮"优先选中首张已收集卡"导致一打开就显示某只怪（如猪猪），是回归，撤销。
		// 用户点卡片/左分类后才进入卡片详情；右页签 tab0 回到汇总。
		refresh_info();
	}

	int16_t UIMonsterBook::note_category_of(int16_t card_suffix)
	{
		// Angel CMonsterBookMan::LoadCard @0x6848a6：
		//   v11 = (itemId - 2380000) / 1000; *(card+8)=v11; 再按 v11 挂 LeftTab。
		// 本端 card 键为 itemId%10000（= suffix），故 category = suffix/1000 ∈ [0,8]。
		const int32_t suffix = card_suffix < 0 ? -card_suffix : card_suffix;
		int16_t cat = static_cast<int16_t>(suffix / 1000);
		if (cat < 0)
			cat = 0;
		if (cat >= NOTE_COUNT)
			cat = static_cast<int16_t>(NOTE_COUNT - 1);
		return cat;
	}

	void UIMonsterBook::load_cards()
	{
		all_cards.clear();
		const MonsterBook& mb = Stage::get().get_player().get_monsterbook();
		const auto& owned_cards = mb.get_cards();

#ifdef USE_NX
		// 2026-12-01：全量卡片目录（对齐 Angel LoadCard@0x6848a6 / MinMS load_cards_from_nx）。
		// 读 Item/Consume/0238.img 全部 238xxxx 卡，未收集的也建条目（灰显占位）。
		nl::node cardroot = nl::nx::Item["Consume"]["0238.img"];
		if (cardroot)
		{
			std::set<int16_t> seen;
			for (const nl::node& entry : cardroot)
			{
				const std::string idstr = entry.name();
				if (idstr.size() < 7) continue;
				const int32_t itemid = std::atoi(idstr.c_str());
				if (itemid / 10000 != 238) continue;
				const int16_t suffix = static_cast<int16_t>(itemid % 10000);
				if (!seen.insert(suffix).second) continue;
				int32_t mobid = 0;
				if (entry["info"]["mob"])
					mobid = entry["info"]["mob"].get_integer();
				auto it = owned_cards.find(suffix);
				const bool owned = (it != owned_cards.end());
				const int8_t lvl = owned ? static_cast<int8_t>(it->second) : 0;
				all_cards.push_back({ suffix, lvl, mobid, owned });
			}
		}
#endif
		// 兜底：若 WZ 目录为空，至少显示已收集卡（保证不比旧版差）。
		if (all_cards.empty())
		{
			for (const auto& kv : owned_cards)
				all_cards.push_back({ kv.first, static_cast<int8_t>(kv.second), mob_id_for_card(kv.first), true });
		}

		sync_note_indicators();
		apply_note_filter();
	}

	void UIMonsterBook::sync_note_indicators()
	{
		// 2026-12-14：删除 note_checked 死代码——原逻辑把每个有卡分类置 true 后
		// 从不读取（全量目录后 9 签恒有卡、恒 true），且本端协议无"新卡未读表"通道，
		// 无法还原 Angel UpdateCheckList@0x867BE6 的二元态。显式预留，不再维护假状态。
		// LeftTab 便签恒 NORMAL（永远可点），当前筛选签的激活态由 draw 覆盖 selected 帧表达。
		for (int16_t i = 0; i < NOTE_COUNT; ++i)
		{
			const uint16_t bid = static_cast<uint16_t>(Buttons::BtNote0 + i);
			auto it = buttons.find(bid);
			if (it != buttons.end() && it->second)
				it->second->set_state(Button::State::NORMAL);
		}
	}

	void UIMonsterBook::sync_infotab_indicators()
	{
		// 右标签常驻激活态（Angel UpdateUI @0x862527 开头 for(i=3){*(this+2836+2i)=1}
		// 明确设 3 个状态标志）。照 UISkillBook::change_tab（:998-1004）范式：
		// 旧签 NORMAL + active_infotab PRESSED，按钮视觉态直接由 IMG normal/pressed 帧表达。
		// 2026-12-12：四签按钮恒 NORMAL 以保证可反复点击；激活态由 draw 覆盖绘制
		// selected 贴图帧表达（MapleButton 状态机无 selected 态，不能用 set_state）。
		for (int16_t i = 0; i < INFOTAB_COUNT; ++i)
		{
			const uint16_t bid = static_cast<uint16_t>(Buttons::BtInfoTab0 + i);
			auto it = buttons.find(bid);
			if (it != buttons.end() && it->second)
				it->second->set_state(Button::State::NORMAL);
		}
	}

	void UIMonsterBook::apply_note_filter()
	{
		cards.clear();
		if (active_note < 0)
		{
			cards = all_cards;
		}
		else
		{
			for (const auto& c : all_cards)
			{
				if (note_category_of(c.id) == active_note)
					cards.push_back(c);
			}
		}

		if (selected_index >= static_cast<int32_t>(cards.size()))
			selected_index = cards.empty() ? -1 : static_cast<int32_t>(cards.size()) - 1;
		// 从基本情报页（selected_index=-1）点左标签筛出卡时，自动选中首张进入
		// 卡片页，否则重开仍停在统计页，观感就是"标签点了没反应"。
		// active_note>=0 限定为用户主动筛选，避免无卡初始态被误选中。
		if (selected_index < 0 && !cards.empty() && active_note >= 0)
			selected_index = 0;
		if (selected_index >= 0)
			selected_card_id = cards[static_cast<size_t>(selected_index)].id;

		card_page = std::min(card_page, static_cast<int32_t>(page_count() - 1));
		if (card_page < 0)
			card_page = 0;

		refresh_info();
		LOG(LOG_DEBUG, "UIMonsterBook: filter note=" << active_note
			<< " view=" << cards.size() << "/" << all_cards.size());
	}

	int32_t UIMonsterBook::page_count() const
	{
		if (cards.empty())
			return 1;
		return static_cast<int32_t>((cards.size() + CARDS_PER_PAGE - 1) / CARDS_PER_PAGE);
	}

	void UIMonsterBook::refresh_info()
	{
		// 分页箭头激活/禁用态（第 4 点）：首页禁"上一页"、末页禁"下一页"，
		// 中间两态可点。page_count 固定 >=1（见 :317），单页时两侧都禁用。
		{
			const int32_t pc = page_count();
			auto set_arrow = [this](uint16_t bid, Button::State st) {
				auto it = buttons.find(bid);
				if (it != buttons.end() && it->second)
					it->second->set_state(st);
			};
			// 2026-12-23 按 083 sub_863C49：id2001/2002 看 card_page(+364)；
			// id2003/2004 在 tab2(掉落,+910)/tab3(地图,+909) 下按 right_list 长度
			// 驱动条目游标(right_list_offset)，其余 tab 按 selected_index(+365) 选卡。
			set_arrow(Buttons::BtPrevCard, card_page <= 0 ? Button::State::DISABLED : Button::State::NORMAL);
			set_arrow(Buttons::BtNextCard, card_page >= pc - 1 ? Button::State::DISABLED : Button::State::NORMAL);
			const bool list_mode = (active_infotab == 2 || active_infotab == 3);
			if (list_mode)
			{
				set_arrow(Buttons::BtPrevPage,
					right_list_offset <= 0 ? Button::State::DISABLED : Button::State::NORMAL);
				set_arrow(Buttons::BtNextPage,
					right_list_offset + RIGHT_LIST_ROWS >= static_cast<int32_t>(right_list.size())
						? Button::State::DISABLED : Button::State::NORMAL);
			}
			else
			{
				set_arrow(Buttons::BtPrevPage, selected_index <= 0 ? Button::State::DISABLED : Button::State::NORMAL);
				set_arrow(Buttons::BtNextPage,
					selected_index < 0 || selected_index >= static_cast<int32_t>(cards.size()) - 1
						? Button::State::DISABLED : Button::State::NORMAL);
			}
		}

		const MonsterBook& mb = Stage::get().get_player().get_monsterbook();

		// 2026-12-22 蓝军 A7：删除 header（只赋值从不 draw，每次 refresh_info 重建 layout）。
		for (int i = 0; i < 3; ++i)
		{
			info_line[i].change_text("");
			// 从卡片页切回基本情报页时复位配色（卡片页会把 1/2 行染成 HP/MP 色）。
			info_line[i].change_color(Color::Name::BLACK);
		}

		// 无选中卡：图4 基本情报书级统计。infoPage.png 背景已印死 5 个原生标签
		// （手册等级/总登记/特殊/一般/书签），此处只填数值，RIGHT 对齐落在标签右侧，
		// 不再重复画 label——这正是截图里标签与数值叠成"乱码"的根因。
		if (selected_index < 0 || selected_index >= static_cast<int32_t>(cards.size()))
		{
			// 2026-12-01：全量目录后，统计只算已收集（owned），否则总数虚高。
			int32_t total = 0;
			int32_t special = 0;
			for (const auto& c : all_cards)
			{
				if (!c.owned) continue;
				++total;
				if (c.level >= 2) ++special;
			}

			// 手册等级：2026-12-23 已与服务端 BeiDou-Server_s9/.../MonsterBook.java:98-113
			// calculateLevel() 逐字核对一致（collectionExp=normalCard+specialCard,
			// level=0, expToNextlevel=1; do{level++; expToNextlevel+=level*10;}while(exp>=next)）。
			// 本地现算（手册包不含 bookLevel；读服务端 charInfo 会动公共协议）。
			int32_t level = 0;
			int32_t exp_to_next = 1;
			do {
				++level;
				exp_to_next += level * 10;
			} while (total >= exp_to_next);

			stats_value[0].change_text(std::to_string(level));
			stats_value[1].change_text(std::to_string(total));
			stats_value[2].change_text(std::to_string(special));
			stats_value[3].change_text(std::to_string(total - special));
			// 2026-12-14：书签位统一 suffix 口径（与 rightclick/cover 框比较一致），
			// 正确端统计页截图该位显示卡片 suffix（如 0），不是完整 238xxxx。
			stats_value[4].change_text(mb.get_cover() > 0
				? std::to_string(mb.get_cover() % 10000) : std::string("-"));
			page_label.change_text(std::to_string(card_page + 1) + "/" + std::to_string(page_count()));
			// 2026-12-22 蓝军 A4：无选中卡（汇总/统计页）禁用右四签，对齐 083 sub_863C49
			// 与视频 31.0s 全灰态。
			for (int16_t i = 0; i < INFOTAB_COUNT; ++i)
			{
				auto it = buttons.find(static_cast<uint16_t>(Buttons::BtInfoTab0 + i));
				if (it != buttons.end() && it->second)
					it->second->set_state(Button::State::DISABLED);
			}
			return;
		}

		const CardEntry& c = cards[static_cast<size_t>(selected_index)];
		// 2026-12-13：优先用 load_cards 从 Item/0238.img/<id>/info/mob 读到的权威 mobid；
		// mob_id_for_card() 反向 map（reward 中 238xxxx）可能漏卡（如蜗牛 suffix=0）导致 mobid=0。
		const int32_t mobid = c.mob_id > 0 ? c.mob_id : mob_id_for_card(c.id);
		const std::string mname = mob_name_of(mobid);

		// 右页：怪名 + HP/MP。
		// 2026-12-22：083 sub_865782 铁证——"HP : %s"/"MP : %s" 从 MOBINFO +906/+907
		// 显示真值，仅类别<=1 回落 "???"；视频也显示真实 HP/MP。本端从本地
		// Mob/<id>.img/info 读 maxHP/maxMP/level（协议无该字段），有值显真值、无值回落 ???。
		// 同时把 Lv 作为 tab_content（tab1 怪物情报）首行（083 类别统计项之一，视频 Episode 页 Lv. : N）。
		info_line[0].change_text(!mname.empty()
			? mname
			: Locale::format("monsterbook.stub_mob", std::to_string(c.id)));
		const MobBookStats mst = mob_book_stats(mobid);
		info_line[1].change_text(mst.maxhp > 0
			? std::string("HP : ") + std::to_string(mst.maxhp)
			: std::string("HP : ???"));
		info_line[1].change_color(Color::Name::PINK);
		info_line[2].change_text(mst.maxmp > 0
			? std::string("MP : ") + std::to_string(mst.maxmp)
			: std::string("MP : ???"));
		info_line[2].change_color(Color::Name::BLUE);

#ifdef USE_NX
		nl::node mbnode = mobid > 0
			? nl::nx::String["MonsterBook.img"][std::to_string(mobid)]
			: nl::node{};

		// 2026-12-12：右四签业务映射按 083 原生 IDA 重排（子代理 d_863C49.c/d_866c2c.c 铁证）。
		// 原生右侧内容区 switch(tab)：tab0=概要(无列表)、tab1=MOBINFO 描述/故事文本(容器 this+908)、
		// tab2=掉落道具(GetItemSlot，容器 this+910)、tab3=出没地图(GetMapString，容器 this+909)。
		// 旧映射把地图放 tab1、编号放 tab3 是错的；卡片编号在原生无独立 tab。
		// 四签标签（截图确认）：基本情报(0)/怪物情报(1)/战利品(2)/出没地区(3)。
		// 2026-12-13：右侧 tab1/2/3 内容写 tab_content（画在右页内容区），
		// 不再写 status_line（那会被画在左页底部 → 内容跑到书底下的根因）。
		if (active_infotab == 1 && mbnode)
		{
			// tab1「怪物情报」= MOBINFO 故事文本（原生 220px 宽多行，本端 tab_content maxwidth=196 自动换行）。
			// 2026-12-22：083 LoadMobInfo 的 +908 容器是三行彩色文本 + 描述框（字符串ID 960/961/5624），
			// 视频 Episode 页显示 Lv./Form/Special Trait。本端协议无这些字段，仅本地 Mob.img/info
			// 能读到 level；有值时把 Lv 作为首行，其余高版本字段不做想象补齐。
			nl::node ep = mbnode["episode"];
			std::string story = ep ? ep.get_string() : Locale::text("monsterbook.tab_empty");
			if (mst.level > 0)
				story = std::string("Lv : ") + std::to_string(mst.level) + "\n" + story;
			tab_content.change_text(story);
		}
		else if (active_infotab == 2 || active_infotab == 3)
		{
			// 2026-12-23 按 083 sub_866C2C(+910 掉落最多80 / +909 地图最多20)
			// + sub_865782(20px 行距文本列表) + sub_863C49(case2/3 容器长度控右箭头)
			// 实现全量列表 + 右页箭头游标翻页，取代旧版硬截 4/3 条。
			right_list.clear();
			if (mbnode)
			{
				if (active_infotab == 2)
				{
					// 083 sub_866C2C v115[3] 循环：道具名(1729) + 掉率(1730)，去重后最多80条。
					for (const nl::node& r : mbnode["reward"])
					{
						if (static_cast<int32_t>(right_list.size()) >= MAX_REWARD_LINES) break;
						const int32_t itemid = static_cast<int32_t>(r.get_integer());
						std::string in = ItemData::get(itemid).get_name();
						right_list.push_back(in.empty() ? std::to_string(itemid) : in);
					}
				}
				else
				{
					// 083 sub_866C2C v115[4] 循环：GetMapString，最多20条。
					for (const nl::node& m : mbnode["map"])
					{
						if (static_cast<int32_t>(right_list.size()) >= MAX_MAP_LINES) break;
						const int32_t mapid = static_cast<int32_t>(m.get_integer());
						std::string mn = NxHelper::Map::get_map_info_by_id(mapid).name;
						right_list.push_back(mn.empty() ? std::to_string(mapid) : mn);
					}
				}
			}
			// 游标钳制（对齐 sub_863C49 *(this+365) < count-1 的边界语义）
			if (right_list_offset < 0) right_list_offset = 0;
			const int32_t max_off = std::max<int32_t>(0,
				static_cast<int32_t>(right_list.size()) - RIGHT_LIST_ROWS);
			if (right_list_offset > max_off) right_list_offset = max_off;

			std::string page_text;
			for (int32_t i = right_list_offset;
				i < right_list_offset + RIGHT_LIST_ROWS && i < static_cast<int32_t>(right_list.size()); ++i)
			{
				if (!page_text.empty()) page_text += "\n";
				page_text += right_list[static_cast<size_t>(i)];
			}
			tab_content.change_text(page_text.empty()
				? Locale::text("monsterbook.tab_empty")
				: page_text);
		}
		else
		{
			right_list.clear();
			right_list_offset = 0;
			// tab0「基本情报」= 立绘 + HP/MP 概要，故事文本在 tab1，此处内容区留空。
			tab_content.change_text("");
		}
#endif

		page_label.change_text(std::to_string(card_page + 1) + "/" + std::to_string(page_count()));

		// 2026-12-22 蓝军 A4：083 sub_863C49 vtbl+28 set_enable、视频 31.0s 无选中卡时
		// 四签全灰禁用。无选中卡时禁用四签（Button::is_active 会拒绝 DISABLED 点击）；
		// 有选中卡/筛选时恢复 NORMAL。selected 激活帧仍由 draw 按 active_infotab 覆盖。
		const bool can_select = (selected_index >= 0
			&& selected_index < static_cast<int32_t>(cards.size()));
		for (int16_t i = 0; i < INFOTAB_COUNT; ++i)
		{
			auto it = buttons.find(static_cast<uint16_t>(Buttons::BtInfoTab0 + i));
			if (it != buttons.end() && it->second)
				it->second->set_state(can_select ? Button::State::NORMAL : Button::State::DISABLED);
		}
	}

	void UIMonsterBook::select_card_by_index(int32_t index)
	{
		if (index < 0 || index >= static_cast<int32_t>(cards.size()))
			return;

		selected_index = index;
		selected_card_id = cards[static_cast<size_t>(index)].id;
		card_page = index / CARDS_PER_PAGE;
		right_list_offset = 0;	// 换卡重置右页列表游标（对齐 083 LoadMobInfo 重建容器）
		refresh_info();
	}

	// 2026-12-23 按 083 sub_862009 case2000 → sub_867ABD → sub_686368(精确相等)
	// → sub_86793F(自动切分类/页码/卡位) 实现。删除 highver 子串兜底，以 083 铁证为准。
	void UIMonsterBook::do_search()
	{
		const std::string q = search_field.get_text();
		if (q.empty())
			return;

		auto locate = [this](int32_t global_idx) {
			const CardEntry& hit = all_cards[static_cast<size_t>(global_idx)];
			// 083 sub_86793F：切分类(sub_8603DF) + 页码(a3[3]/25 → sub_866AC3) + 页内位(%25 → sub_866B0A)
			active_note = note_category_of(hit.id);
			active_infotab = 0;
			card_page = global_idx / CARDS_PER_PAGE;
			right_list_offset = 0;
			apply_note_filter();
			// apply_note_filter 重建 cards 后，命中卡在分类视图中的位置
			for (int32_t i = 0; i < static_cast<int32_t>(cards.size()); ++i)
			{
				if (cards[static_cast<size_t>(i)].id == hit.id)
				{
					selected_index = i;
					selected_card_id = hit.id;
					card_page = i / CARDS_PER_PAGE;
					break;
				}
			}
			refresh_info();
			const int32_t mid = hit.mob_id > 0 ? hit.mob_id : mob_id_for_card(hit.id);
			status_line.change_text(Locale::format("monsterbook.found", mob_name_of(mid)));
		};

		// 精确匹配怪物名（sub_686368 → sub_474334 ZXString::operator==），遍历全量目录
		for (int32_t i = 0; i < static_cast<int32_t>(all_cards.size()); ++i)
		{
			const CardEntry& entry = all_cards[static_cast<size_t>(i)];
			const int32_t mid = entry.mob_id > 0 ? entry.mob_id : mob_id_for_card(entry.id);
			if (mob_name_of(mid) == q)
			{
				locate(i);
				return;
			}
		}
		// 数字编号精确匹配（locale「输入卡片编号或怪物名」）：238xxxx 或 suffix
		bool all_digits = !q.empty();
		for (char ch : q)
			if (ch < '0' || ch > '9') { all_digits = false; break; }
		if (all_digits)
		{
			const int32_t num = std::atoi(q.c_str());
			const int32_t suffix = (num / 10000 == 238) ? num % 10000 : num;
			for (int32_t i = 0; i < static_cast<int32_t>(all_cards.size()); ++i)
			{
				if (all_cards[static_cast<size_t>(i)].id == suffix)
				{
					locate(i);
					return;
				}
			}
		}
		status_line.change_text(Locale::text("monsterbook.not_found"));
	}

	void UIMonsterBook::page_cards(int8_t delta)
	{
		int32_t np = static_cast<int32_t>(page_count()) - 1;
		card_page = std::max<int32_t>(0, std::min<int32_t>(np, card_page + delta));

		// 2026-12-14：对齐原生 sub_866AC3@0x866AC3（翻页时 +366=0/+365=0/+364=page
		// ——清页内卡位与卡序号，只设页码）。旧实现强制 selected_index=新页首格，
		// 若首格未收集会把未收集卡当选中、错误弹出右页详情；现翻页一律退回无选中态，
		// 由用户在新页主动点选，行为与原生"清卡位"一致。
		selected_index = -1;
		selected_card_id = 0;
		refresh_info();
	}

	int32_t UIMonsterBook::cell_at(Point<int16_t> cursorpos) const
	{
		if (!has_grid)
			return -1;

		// 2026-12-22：统一相对 org（底图原点）。
		const Point<int16_t> rel(
			static_cast<int16_t>(cursorpos.x() - position.x() - ORG_X),
			static_cast<int16_t>(cursorpos.y() - position.y() - ORG_Y));

		// 左页卡片格 GRID_X/Y（5×5）
		const int16_t gx = static_cast<int16_t>(rel.x() - GRID_X);
		const int16_t gy = static_cast<int16_t>(rel.y() - GRID_Y);
		if (gx < 0 || gy < 0)
			return -1;

		int32_t col = gx / CELL_W;
		int32_t row = gy / CELL_H;
		if (col >= GRID_COLS || row >= GRID_ROWS)
			return -1;

		int32_t idx = card_page * CARDS_PER_PAGE + row * GRID_COLS + col;
		if (idx >= static_cast<int32_t>(cards.size()))
			return -1;
		return idx;
	}

	void UIMonsterBook::close_cover_menu()
	{
		// 2026-12-14：关闭右键封面菜单——隐藏两按钮，复位菜单态。
		cover_menu_open = false;
		cover_menu_card = 0;
		for (uint16_t bid : { static_cast<uint16_t>(Buttons::BtCoverRegister),
		                      static_cast<uint16_t>(Buttons::BtCoverRelease) })
		{
			auto it = buttons.find(bid);
			if (it != buttons.end() && it->second)
			{
				it->second->set_active(false);
				it->second->set_state(Button::State::NORMAL);
			}
		}
	}

	void UIMonsterBook::set_note(int16_t index, bool on)
	{
		if (index < 0 || index >= NOTE_COUNT)
			return;
		// P2：LeftTab 作分类筛选（Angel sub_8603DF 切 tab）；再点同签取消 → 全量。
		// 视觉态由 button_pressed 调 sync_note_indicators 统一设：
		// 当前签 PRESSED、有卡签 NORMAL、无卡签 DISABLED（对齐 Angel UpdateCheckList）。
		active_note = on ? index : -1;
		card_page = 0;
		apply_note_filter();
	}

	// 2026-12-03：默认统计页判定（无选中卡/无筛选/基本情报tab）——参考端此页无搜索框。
	bool UIMonsterBook::is_stats_mode() const
	{
		return selected_index < 0 && active_note < 0 && active_infotab == 0;
	}

	void UIMonsterBook::draw(float inter) const
	{
		if (!has_assets)
			return;

		// D3：自绘 Texture/Text 手动乘淡入（GraphicsGL::drawtext/draw 均消费
		// args.get_color() 的 alpha；推进点在 UIElement::draw_buttons 每帧 tick）。
		const float fade = fade_alpha();
		// 2026-12-22：org 是统一底图原点；所有 083 立即数控件均相对 org 绘制。
		const Point<int16_t> org = position + Point<int16_t>(ORG_X, ORG_Y);

		backgrnd.draw(DrawArgument(org) + fade);
		// 2026-12-03：参考端默认统计页无搜索框，仅卡片/标签页显示。
		// 2026-12-14：同步切换 BtSearch 按钮 active 态，避免统计页残留一个
		// 不可见却可点的搜索钮（此前只有 search_field 不画、按钮仍在）。
		const bool book_stats_mode = is_stats_mode();
		if (!book_stats_mode)
			search_field.draw(Point<int16_t>(0, 0));
		if (auto it = buttons.find(Buttons::BtSearch); it != buttons.end() && it->second)
			it->second->set_active(!book_stats_mode);

		// 2026-12-14：左页分类信息牌（LeftTabInfo）——无筛选 normal、筛选中 selected。
		{
			const Texture& inf = (active_note >= 0 && left_tab_info_selected.is_valid())
				? left_tab_info_selected : left_tab_info_normal;
			if (inf.is_valid())
				inf.draw(DrawArgument(org + Point<int16_t>(LEFT_TAB_INFO_X, LEFT_TAB_INFO_Y)) + fade);
		}

		// 便签筛选态（active_note>=0）即便筛出 0 张也留在卡片页（空 5×5 格），
		// 不跳基本情报页——否则切到没有卡的分类就以为卡片丢了。只有"未筛选且无选中卡"
		// 才显示书级统计页。

		if (book_stats_mode)
		{
			// 图4 基本情报：左页书级统计（infoPage），右页空白。
			// infoPage 背景已印死 5 个原生标签，数值用 RIGHT 对齐填在标签右侧
			// 同一行（标签 canvas x≈8..115，数值右缘 canvas x≈158 → 窗内 x=org+198）。
			// y 沿用对齐背景标签的窗内行位，避免重复 label 造成叠字。
			infoPage.draw(DrawArgument(org + Point<int16_t>(40, 35)) + fade);
			// 2026-12-14：统计页不画 header（此前为 "卡片：N"，与搜索框同行，正确端此页无此文字）。
			stats_value[0].draw(DrawArgument(org + Point<int16_t>(198, 113)) + fade);
			stats_value[1].draw(DrawArgument(org + Point<int16_t>(198, 166)) + fade);
			stats_value[2].draw(DrawArgument(org + Point<int16_t>(198, 197)) + fade);
			stats_value[3].draw(DrawArgument(org + Point<int16_t>(198, 218)) + fade);
			stats_value[4].draw(DrawArgument(org + Point<int16_t>(198, 254)) + fade);
		}
		else
		{
			// 图3/5 卡片页：左 5×5 格，右怪名 + HP/MP。
			if (has_grid)
			{
				// 2026-12-12：背景落点与格子基准解耦。cardSlot 顶部 y=0..22 是装饰框，
				// 5×5 格子内容区首格在贴图内 (8,31)、步长 33×45 → 窗内 (GRID_X,GRID_Y)。
				cardSlot.draw(DrawArgument(org + Point<int16_t>(CARD_SLOT_X, CARD_SLOT_Y)) + fade);

				int32_t first = card_page * CARDS_PER_PAGE;
				for (int32_t i = first; i < first + CARDS_PER_PAGE && i < static_cast<int32_t>(cards.size()); ++i)
				{
					int32_t k = i - first;
					// cell = 格子内容区左上角（27×38，恰=iconRaw 尺寸）
					const Point<int16_t> cell = org + Point<int16_t>(
						static_cast<int16_t>(GRID_X + (k % GRID_COLS) * CELL_W),
						static_cast<int16_t>(GRID_Y + (k / GRID_COLS) * CELL_H));

					const CardEntry& entry = cards[static_cast<size_t>(i)];
					const bool owned = entry.owned;
					// 2026-12-01：按卡片取真实怪物图标（Item/Consume/0238.img/iconRaw），
					// 替代旧版 i%8 书封循环——对齐参考端「灰卡占位→收集变彩色怪物卡」。
					const Texture* real_icon = nullptr;
					auto itc = card_icon_cache.find(entry.id);
					if (itc != card_icon_cache.end())
						real_icon = &itc->second;
					else
					{
						int32_t card_itemid = 2380000 + static_cast<int32_t>(entry.id);
						const ItemData& idata = ItemData::get(card_itemid);
						Texture tic = idata.get_icon(true); // iconRaw 真怪物头像
						if (tic.is_valid())
						{
							auto ins = card_icon_cache.emplace(entry.id, tic);
							real_icon = &ins.first->second;
						}
					}
					// 2026-12-12 真机修正：格子内容区 27×38 恰=iconRaw 尺寸。
					// DrawArgument::get_rectangle:134 图像左上 = pos - origin（与 center 无关），
					// 故 pos=cell+origin ⇒ 左上=cell，图标正好填满格子并与选中框共用左上。
					// 旧代码图标左上=cell+(2,3)、选中框左上=cell ⇒ 二者错开2×3px；
					// 更致命的是旧 GRID_Y=55 比格子实际首行84偏上29px。本次一并修正。
					if (real_icon && real_icon->is_valid())
					{
						const Point<int16_t> drawpos = cell + real_icon->get_origin();
						if (owned)
							real_icon->draw(DrawArgument(drawpos) + fade);
						else
							real_icon->draw(DrawArgument(drawpos, 0.30f) + fade); // 未收集灰卡
					}
					else if (!cell_icon.empty()) // 兜底书封
					{
						const Texture& ci = cell_icon[static_cast<size_t>(i % cell_icon.size())];
						ci.draw(DrawArgument(cell + ci.get_origin(), owned ? 1.0f : 0.30f) + fade);
					}

					// 收集张数数字 1-5（参考端卡面数字；未收集不画）。内容区 27×38。
					if (owned && entry.level > 0)
					{
						Text cnt(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE,
							std::to_string(entry.level));
						cnt.draw(DrawArgument(cell + Point<int16_t>(27 - 11, 38 - 15)) + fade);
					}

					// 选中/封面框 31×42 origin(2,40)：pos=cell+origin ⇒ 框覆盖 cell 内容区
					if (i == selected_index && selectOv)
						selectOv.draw(DrawArgument(cell + selectOv.get_origin()) + fade);
					// 2026-12-13 修正：封面 cover 是完整 cardid(238xxxx)，entry.id 是 suffix，
					// 旧比较 entry.id==cover 永远 false → 封面框从不显示。补 2380000 前缀再比较。
					if (2380000 + entry.id == Stage::get().get_player().get_monsterbook().get_cover()
						&& coverOv)
						coverOv.draw(DrawArgument(cell + coverOv.get_origin()) + fade);
					// 满5：奖牌画在格子左下（参考端），非旧版右上。
					if (owned && entry.level >= 5 && fullMark)
						fullMark.draw(DrawArgument(cell + Point<int16_t>(0, 38 - 11)) + fade);
				}
			}

			// 右页详情：怪名（顶部）+ 立绘（中央）+ HP/MP 底栏。
			// 2026-12-13：原生选中卡在右页画 Mob/<id7>.img/stand/0 立绘（IDA LoadMobAction
			// @0x8677cc），本端此前完全没画 → 右页中央大块空白。复用 MapTooltip.cpp:47 范式。
			// 2026-12-14 P0：必须有选中卡才走右页详情。原生 LoadMobInfo@0x866c69
			// 在 a3==0 || 当前页==9 时 Clear+return（不加载立绘）；本端点击右签或点未收集卡
			// 会把 selected_index 置于 -1，若不加守护下一帧 cards[size_t(-1)] 越界 UB。
			const bool has_selection = selected_index >= 0
				&& selected_index < static_cast<int32_t>(cards.size());
			if (has_selection)
			{
			const CardEntry& sel = cards[static_cast<size_t>(selected_index)];
			const int32_t sel_mob = sel.mob_id > 0 ? sel.mob_id : mob_id_for_card(sel.id);
			if (sel_mob != portrait_mob_id)
			{
				portrait_mob_id = sel_mob;
				mob_portrait = Texture();
#ifdef USE_NX
				if (sel_mob > 0)
				{
					const std::string strid = ms::string_format::extend_id(sel_mob, 7);
					nl::node psrc = ms::entity::node("Mob", strid + ".img")["stand"];
					if (psrc)
					{
						if (nl::node z = psrc["0"]) mob_portrait = Texture(z);
						else if (psrc.begin() != psrc.end()) mob_portrait = Texture(*psrc.begin());
					}
				}
#endif
			}
			// 2026-12-14 右页内容归属：原生 sub_8603DF/sub_866B2D 把右内容区分成互斥
			// 子页——tab0=立绘、tab1=故事、tab2=掉落、tab3=地图，同帧只显示一个。
			// 旧实现立绘与 tab_content 无条件同时画，二者在右页重叠。现按 active_infotab
			// 互斥：仅 tab0 画立绘，tab1/2/3 画 tab_content（怪名/HP/MP 仍常驻顶部/底栏，
			// 对齐正确端截图：卡片页右页只有怪名+HP/MP+立绘，故事页只有文本）。
			if (active_infotab == 0 && mob_portrait.is_valid())
			{
				// 2026-12-14 修正：DrawArgument.h:134 左上 = pos - origin。mob stand 的 origin
				// 通常在脚底（非 0），旧实现直接 draw(pos) 会把立绘按 -origin 平移、明显偏位。
				// 对齐 MapTooltip.cpp:88-106 范式：pos = 目标左上 + origin ⇒ 左上落在目标点。
				const Point<int16_t> portrait_tl = org + Point<int16_t>(280, 60);
				mob_portrait.draw(DrawArgument(portrait_tl + mob_portrait.get_origin()) + fade);
			}

			info_line[0].draw(DrawArgument(org + Point<int16_t>(DETAIL_X + 40, DETAIL_NAME_Y)) + fade);
			// 2026-12-14 修正：正确端截图量出 HP(玫红)与 MP(蓝)在**同一行**
			// （相对底图 y≈292~310，HP 在左 x≈276、MP 在右 x≈342），不是旧代码的两行
			// （HP y=280 / MP y=300）。改按原生 HP/MP 同行排布。
			info_line[1].draw(DrawArgument(org + Point<int16_t>(276, 292)) + fade);
			info_line[2].draw(DrawArgument(org + Point<int16_t>(342, 292)) + fade);
			if (active_infotab != 0)
			{
				// 2026-12-13：tab1/2/3 内容画在右页内容区（不再跑到书底下）。
				tab_content.draw(DrawArgument(org + Point<int16_t>(280, 110)) + fade);
			}
			} // if (has_selection)
			// 2026-12-22 蓝军 A8：本端自加页码移出第 5 行格区（格底 y=302），
			// 放到 cardSlot 下缘 y=312（底图高 349，仍在书内安全区）。
			page_label.draw(DrawArgument(org + Point<int16_t>(GRID_X + 70, 312)) + fade);
		}

		// 2026-12-22 蓝军 A8：status_line 同样移出第 5 行格区（原 y=292 压格），
		// 放到 y=318（与 page_label 同行、底图安全区内）。
		status_line.draw(DrawArgument(org + Point<int16_t>(49, 318)) + fade);

		// 普通按钮先画；封面菜单三切片 + 两按钮随后单独覆盖绘制（蓝军 A1）。
		UIElement::draw_buttons(inter);

		// 2026-12-14：左便签选中态覆盖绘制（selected 帧 20x20，与按钮同坐标系）。
		// note 按钮 pos = position + normal origin；selected 帧用同一 position 基准。
		if (active_note >= 0 && active_note < NOTE_COUNT
			&& static_cast<size_t>(active_note) < note_selected.size())
		{
			const Texture& sel = note_selected[static_cast<size_t>(active_note)];
			if (sel.is_valid())
			{
				// 按钮绘制：try_maple_btn 建钮时 anchor=贴图左上+normal origin，
				// Texture::draw 左上=anchor-normal origin=贴图左上。selected 帧要盖住同一格，
				// 故 drawpos = position + 贴图左上 + selected.origin（DrawArgument 左上=drawpos-origin）。
				const Point<int16_t> topleft(ORG_X - 7, 131 + 20 * active_note);
				sel.draw(DrawArgument(position + topleft + sel.get_origin()) + fade);
			}
		}

		// 2026-12-14：右键封面菜单（ContextMenu）——t/c/s 三切片纵向拼在菜单左上，
		// 两按钮由 draw_buttons 以 cover_menu_origin 为父位绘制（按钮 position 已是相对菜单的偏移）。
		if (cover_menu_open)
		{
			const Point<int16_t> mo = cover_menu_origin + Point<int16_t>(ORG_X, ORG_Y); // 相对窗口 position
			if (cover_menu_top.is_valid())
				cover_menu_top.draw(DrawArgument(position + mo + cover_menu_top.get_origin()) + fade);
			if (cover_menu_center.is_valid())
				cover_menu_center.draw(DrawArgument(position + mo + Point<int16_t>(0, 19) + cover_menu_center.get_origin()) + fade);
			if (cover_menu_bottom.is_valid())
				cover_menu_bottom.draw(DrawArgument(position + mo + Point<int16_t>(0, 32) + cover_menu_bottom.get_origin()) + fade);
			// 2026-12-22 蓝军 A1：三切片画完后，单独画两颗菜单按钮（按钮 position 已含
			// menu_origin + 偏移，见 rightclick），避免被 t/c/s 切片覆盖。
			for (uint16_t bid : { static_cast<uint16_t>(Buttons::BtCoverRegister),
			                      static_cast<uint16_t>(Buttons::BtCoverRelease) })
			{
				auto it = buttons.find(bid);
				if (it != buttons.end() && it->second)
					it->second->draw(position);
			}
		}

		// 2026-12-12 真机修正：右四签激活态。selected 帧必须与 MapleButton 同一坐标系——
		// UIElement::draw_buttons 用 button->draw(position)，按钮 pos = 窗口 position + (450,30+39i)
		// + normal origin(0,0)，**不含 ORG_X**。上一轮误用 org(=position+10) 画 selected，
		// 偏右10px导致激活帧没盖住按钮，真机仍四签全灰。此处改用 position 与按钮严格对齐。
		// IDA sub_862527 铁证：原生默认 = 总览页(index 9)，右四签此时无激活；只有选中卡/筛选
		// 进入内容页后当前签才激活。故 book_stats_mode（总览页）下不画任何 selected 帧。
		if (!book_stats_mode
			&& active_infotab >= 0 && active_infotab < INFOTAB_COUNT
			&& static_cast<size_t>(active_infotab) < info_tab_selected.size())
		{
			const Texture& sel = info_tab_selected[static_cast<size_t>(active_infotab)];
			if (sel.is_valid())
				sel.draw(DrawArgument(position + Point<int16_t>(ORG_X + 450, 30 + 39 * active_infotab)) + fade);
		}
	}

	void UIMonsterBook::update()
	{
		UIElement::update();
		// 2026-12-22：搜索框加 ORG_X，与底图白槽/按钮同系（49+10=59）。
		if (!is_stats_mode())
			search_field.update(position + Point<int16_t>(ORG_X + 49, 30), Point<int16_t>(120, 16));
	}

	Button::State UIMonsterBook::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
			case Buttons::BtClose:
				deactivate();
				return Button::State::NORMAL;
			case Buttons::BtSearch:
				// 2026-12-01：IDA 反汇编翻案——原生 BtSearch(id2000) → sub_862009 →
				// GetText → sub_867ABD → CMonsterBookMan::GetCard 精确匹配（非字符串检索可判）。
				do_search();
				return Button::State::NORMAL;
			// 2026-12-12 真机修正：IDA sub_862009 switch 铁证——
			// 原生 id2001/2002 改 *(this+364)=page（翻页），id2003/2004 改 *(this+365)=card（选卡）。
			// 注意本端枚举名与原生 id 语义相反（BtPrevCard=2001 实为翻页、BtPrevPage=2003 实为选卡），
			// 旧 case 按名字接：2001→选卡、2003→翻页，与原生完全接反。此处按 id 数值接回原生语义。
			case Buttons::BtPrevCard:   // id2001 @(48,285) 左页箭头 = 上一页（原生翻页）
				page_cards(-1);
				return Button::State::NORMAL;
			case Buttons::BtNextCard:   // id2002 @(185,285) 左页箭头 = 下一页（原生翻页）
				page_cards(1);
				return Button::State::NORMAL;
			case Buttons::BtPrevPage:   // id2003 @(270,285) 右页箭头
			case Buttons::BtNextPage:   // id2004 @(407,285) 右页箭头
			{
				// 2026-12-23 按 083 sub_863C49 case2/3：tab2(掉落)/tab3(地图) 时
				// 右箭头驱动 +910/+909 条目游标；其余 tab 按 +365 选卡。
				const int8_t dir = (buttonid == Buttons::BtPrevPage) ? -1 : 1;
				if (active_infotab == 2 || active_infotab == 3)
				{
					right_list_offset += dir * RIGHT_LIST_ROWS;
					refresh_info();
				}
				else
				{
					select_card_by_index(selected_index + dir);
				}
				return Button::State::NORMAL;
			}
			// 2026-12-14：ContextMenu 封面登记/取消（对齐原生 Register2000/Release2001）。
			case Buttons::BtCoverRegister:
			{
				int16_t suffix = cover_menu_card;
				cover_menu_open = false;
				close_cover_menu();
				if (suffix > 0)
				{
					MonsterBookSetCoverPacket(2380000 + suffix).dispatch();
					status_line.change_text(Locale::text("monsterbook.cover_set"));
				}
				return Button::State::NORMAL;
			}
			case Buttons::BtCoverRelease:
				cover_menu_open = false;
				close_cover_menu();
				MonsterBookSetCoverPacket(0).dispatch();
				status_line.change_text(Locale::text("monsterbook.cover_cleared"));
				return Button::State::NORMAL;
			default:
				break;
		}

		if (buttonid >= Buttons::BtNote0 && buttonid < static_cast<uint16_t>(Buttons::BtNote0 + NOTE_COUNT))
		{
			int16_t i = static_cast<int16_t>(buttonid - Buttons::BtNote0);
			const bool turn_on = (active_note != i);
			set_note(i, turn_on);
			sync_note_indicators();
			// 常驻 PRESSED 由 sync_note_indicators 统一设（当前筛选签），
			// 返回 PRESSED 让框架 send_cursor 不把它打回 NORMAL（UISkillBook 范式）。
			return Button::State::NORMAL;
		}

		if (buttonid >= Buttons::BtInfoTab0 && buttonid < static_cast<uint16_t>(Buttons::BtInfoTab0 + INFOTAB_COUNT))
		{
			active_infotab = static_cast<int16_t>(buttonid - Buttons::BtInfoTab0);
			right_list_offset = 0;	// 换右页签重置条目游标
			// 2026-12-01：点 tab0 清便签筛选，但保留选中卡以显示 episode（原生/MinMS）。
			// 统计页只在"无任何选中卡"时出现（draw 的 book_stats_mode 判定）。
			if (active_infotab == 0)
			{
				active_note = -1;
				card_page = 0;
				apply_note_filter();
			}
			sync_infotab_indicators();
			refresh_info();
			return Button::State::NORMAL;
		}

		return Button::State::DISABLED;
	}

	Cursor::State UIMonsterBook::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 2026-12-01：搜索框优先——照 UIMapSearchPanel 让 Textfield 用绝对坐标自行命中。
		if (!is_stats_mode())
			if (Cursor::State tfstate = search_field.send_cursor(cursorpos, clicked))
				return tfstate;
		if (clicked)
		{
			// 2026-12-14：菜单打开时，菜单按钮优先命中并直接派发
			// （本函数会在 cell_at 命中卡片时 return，基类 UIElement::send_cursor
			//  的按钮派发到不了，故必须在这里显式调 button_pressed）。
			if (cover_menu_open)
			{
				bool handled = false;
				for (uint16_t bid : { static_cast<uint16_t>(Buttons::BtCoverRegister),
				                      static_cast<uint16_t>(Buttons::BtCoverRelease) })
				{
					auto it = buttons.find(bid);
					if (it != buttons.end() && it->second && it->second->is_active()
						&& it->second->bounds(position).contains(cursorpos))
					{
						button_pressed(bid); // 内部关菜单并发包
						handled = true;
						break;
					}
				}
				if (handled)
					return Cursor::State::IDLE;
				close_cover_menu(); // 点菜单外：关菜单，本次点击不再选卡
				return Cursor::State::IDLE;
			}
			int32_t idx = cell_at(cursorpos);
			if (idx >= 0)
			{
				// 2026-12-01：仅已收集卡可选中出右页（参考端/angel LoadMobInfo：未收集卡无详情）。
				if (idx < static_cast<int32_t>(cards.size()) && cards[static_cast<size_t>(idx)].owned)
					select_card_by_index(idx);
				else
				{
					selected_index = -1;
					refresh_info();
				}
				return Cursor::State::IDLE;
			}
		}

		// 交给 UIDragElement：标题条（dragarea 顶 20px）命中时进入拖动，
		// 落点保存由基类 remove_cursor/send_cursor 完成。卡片格点击在上方已截获。
		return UIDragElement<PosMONSTERBOOK>::send_cursor(clicked, cursorpos);
	}

	void UIMonsterBook::rightclick(Point<int16_t> cursorpos)
	{
		// 2026-12-14：对齐原生 ContextMenu 形态——右键已收集卡弹出封面菜单
		// （Register/Release 两按钮），不再直接发包。菜单按钮点击走 button_pressed。
		// 原生 v83/Angel 无独立 Register/Release 包，两按钮最终都落到
		// MONSTER_BOOK_COVER(0x39)+cardId（s9 接受 0 或 238xxxx）。
		// 若菜单素材未加载（has_assets=false 或缺 ContextMenu 节点），退回旧直接发包行为。
		int32_t idx = cell_at(cursorpos);
		if (idx < 0 || idx >= static_cast<int32_t>(cards.size()))
			return;
		if (!cards[static_cast<size_t>(idx)].owned) // 未收集卡不能设封面
			return;
		select_card_by_index(idx);
		int16_t suffix = cards[static_cast<size_t>(idx)].id;
		if (suffix <= 0)
			return;

		const bool has_menu = cover_menu_top.is_valid() && cover_menu_center.is_valid()
			&& cover_menu_bottom.is_valid();
		if (!has_menu)
		{
			// 兜底：素材缺失时保持旧行为（直接切封面），不比旧版差。
			int32_t card_itemid = 2380000 + static_cast<int32_t>(suffix);
			int32_t to_send = (Stage::get().get_player().get_monsterbook().get_cover() == card_itemid)
				? 0 : card_itemid;
			MonsterBookSetCoverPacket(to_send).dispatch();
			status_line.change_text(Locale::text(to_send == 0
				? "monsterbook.cover_cleared" : "monsterbook.cover_set"));
			return;
		}

		// 菜单左上落在光标处（窗口相对）：cursorpos 已是窗口局部坐标。
		cover_menu_origin = cursorpos;
		cover_menu_card = suffix;
		cover_menu_open = true;
		for (uint16_t bid : { static_cast<uint16_t>(Buttons::BtCoverRegister),
		                      static_cast<uint16_t>(Buttons::BtCoverRelease) })
		{
			auto it = buttons.find(bid);
			if (it != buttons.end() && it->second)
			{
				// try_maple_btn 建钮时已把 normal origin 加进 position；这里把菜单原点叠加。
				const Point<int16_t> base = (bid == Buttons::BtCoverRegister)
					? Point<int16_t>(COVER_BT_REGISTER_X, COVER_BT_REGISTER_Y)
					: Point<int16_t>(COVER_BT_RELEASE_X, COVER_BT_RELEASE_Y);
				it->second->set_position(cover_menu_origin + base + it->second->origin());
				it->second->set_state(Button::State::NORMAL);
				it->second->set_active(true);
			}
		}
		LOG(LOG_DEBUG, "UIMonsterBook: contextmenu open suffix=" << suffix);
	}

	void UIMonsterBook::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape)
		{
			// 2026-12-14：菜单开着时 Esc 先关菜单，不关窗（原生 ContextMenu 习惯）。
			if (cover_menu_open) { close_cover_menu(); return; }
			deactivate();
			return;
		}
		if (!pressed) return;

		// 2026-12-01：搜索框聚焦时，回车搜索（原生 0x862120）、Esc 失焦；其余键不误触快捷键。
		if (search_field.get_state() == Textfield::State::FOCUSED)
		{
			if (keycode == 13) { do_search(); search_field.set_state(Textfield::State::NORMAL); return; }
			if (keycode == 27) { search_field.set_state(Textfield::State::NORMAL); return; }
			return;
		}

		switch (keycode)
		{
			case 'C': case 'c':
				if (selected_card_id > 0)
				{
					// 四源对照 A5 修复：s9 MonsterBookCoverHandler 只接受 id==0 或
					// id/10000==238（完整卡片道具 id）。本端 card.id 存的是 item%10000
					// suffix，直接发 suffix 会被服务端拒 → 还原成 2380000+suffix。
					int32_t card_itemid = 2380000 + static_cast<int32_t>(selected_card_id);
					MonsterBookSetCoverPacket(card_itemid).dispatch();
					status_line.change_text(Locale::format("monsterbook.cover_id", std::to_string(selected_card_id)));
					LOG(LOG_DEBUG, "UIMonsterBook: cover card_itemid=" << card_itemid
						<< " suffix=" << selected_card_id);
					refresh_info();
				}
				break;
			case 'R': case 'r':
				reload();
				LOG(LOG_DEBUG, "UIMonsterBook: reload");
				break;
			case 'S': case 's':
				button_pressed(Buttons::BtSearch);
				break;
			default:
				break;
		}
	}

	void UIMonsterBook::send_scroll(double yoffset)
	{
		page_cards(yoffset > 0 ? 1 : -1);
	}

	void UIMonsterBook::reload()
	{
		load_cards();
	}

	UIElement::Type UIMonsterBook::get_type() const
	{
		return TYPE;
	}
}
