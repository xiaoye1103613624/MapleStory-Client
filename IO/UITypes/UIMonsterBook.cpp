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

	std::string UIMonsterBook::truncate_utf8(const std::string& s, size_t max_chars)
	{
		if (s.size() <= max_chars)
			return s;

		// 按字节截断后避开半截 UTF-8 续字节（简化，不拆完整 codepoint 表）。
		size_t cut = max_chars;
		while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80)
			--cut;

		return s.substr(0, cut) + "...";
	}

	// 布局基点：backgrnd(475x349) 在窗内的落点。原生帧里 LeftTab 探出底图
	// 左沿 7px、RightTab 探出右沿 ~27px（怪物手册.png 模板匹配 rel=(-7,131+) /
	// (450,30+)），故窗原点给底图留 (10,0) 左边距、窗宽 516。
	static constexpr int16_t ORG_X = 10;
	static constexpr int16_t ORG_Y = 0;

	UIMonsterBook::UIMonsterBook() :
		header(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, ""),
		// 2026-12-01：搜索框（原生 CCtrlEdit @49,30 120x15，加 ORG_X 偏移）。
		search_field(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK,
			Rectangle<int16_t>(49 + 10, 30, 49 + 10 + 120, 30 + 16), 24),
		page_label(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::BLACK, ""),
		status_line(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::EMPEROR, "")
	{
		dimension = Point<int16_t>(516, 349);
		dragarea = Point<int16_t>(dimension.x(), 20);

		for (uint8_t i = 0; i < 6; ++i)
			info_line[i] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, "");

		// 基本情报页数值列：RIGHT 对齐，填在 infoPage 印死标签右侧。
		for (uint8_t i = 0; i < 5; ++i)
			stats_value[i] = Text(Text::Font::A11M, Text::Alignment::RIGHT, Color::Name::BLACK, "");

		for (uint8_t i = 0; i < NOTE_COUNT; ++i)
			note_checked.push_back(false);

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

		// 按钮：id 沿用 Angel sub_86256D 立即数；搜索/翻页落左页（卡片格下方）。
		const Point<int16_t> BtClose_pos(429, 8);
		const Point<int16_t> BtSearch_pos(175, 29);
		const Point<int16_t> arrow_prev_card(48, 285);
		const Point<int16_t> arrow_next_card(185, 285);
		// 右页翻页箭头（Angel 仍建；卡片页主翻页用左组）
		const Point<int16_t> arrow_prev_page(270, 285);
		const Point<int16_t> arrow_next_page(407, 285);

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
		for (int16_t i = 0; i < NOTE_COUNT; ++i)
		{
			const Point<int16_t> p(-7, 131 + 20 * i);	// d2_tab_anchor SAD=0.0
			if (try_maple_btn(buttons, static_cast<uint16_t>(Buttons::BtNote0 + i),
				root["LeftTab"][i], p, "mb LeftTab"))
			{
				note_icon.push_back(Texture(root["LeftTab"][i]["normal"]["0"]));
			}
		}

		// 右列 4 页签（RightTab 0..3，怪物手册.png 行带 y=30+39i）
		for (int16_t i = 0; i < INFOTAB_COUNT; ++i)
		{
			try_maple_btn(buttons, static_cast<uint16_t>(Buttons::BtInfoTab0 + i),
				root["RightTab"][i], Point<int16_t>(450, 30 + 39 * i), "mb RightTab");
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
		// Angel UpdateCheckList @0x867be6：便签 i 亮 = 分类 i 计数>0。
		note_checked.assign(NOTE_COUNT, false);
		// 2026-12-01：全量目录后，每个分类都有卡（含未收集灰卡），便签全部可点。
		for (const auto& c : all_cards)
		{
			const int16_t cat = note_category_of(c.id);
			if (cat >= 0 && cat < NOTE_COUNT)
				note_checked[static_cast<size_t>(cat)] = true;
		}

		// 2026-12-01：状态与可点性解耦——所有签恒 NORMAL（永远可点），
		// 选中态由 draw 的高亮框表达，不用 PRESSED/MOUSEOVER/DISABLED 门控。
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
			// 2026-12-12：按修正后的 id 语义分别判定 enable。
			// id2001/2002(BtPrevCard/BtNextCard)=翻页 → 看 card_page 边界；
			// id2003/2004(BtPrevPage/BtNextPage)=选卡 → 看 selected_index 边界（对齐原生 +365）。
			set_arrow(Buttons::BtPrevCard, card_page <= 0 ? Button::State::DISABLED : Button::State::NORMAL);
			set_arrow(Buttons::BtNextCard, card_page >= pc - 1 ? Button::State::DISABLED : Button::State::NORMAL);
			set_arrow(Buttons::BtPrevPage, selected_index <= 0 ? Button::State::DISABLED : Button::State::NORMAL);
			set_arrow(Buttons::BtNextPage,
				selected_index < 0 || selected_index >= static_cast<int32_t>(cards.size()) - 1
					? Button::State::DISABLED : Button::State::NORMAL);
		}

		const MonsterBook& mb = Stage::get().get_player().get_monsterbook();

		header.change_text(Locale::format("monsterbook.label_cards", std::to_string(cards.size())));

		for (int i = 0; i < 6; ++i)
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

			// 手册等级：复刻服务端 MonsterBook.calculateLevel 的 collectionExp 公式，
			// 只是本地现算（手册包不含 bookLevel；读服务端 charInfo 会动公共协议）。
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
			stats_value[4].change_text(mb.get_cover() > 0
				? std::to_string(mb.get_cover()) : std::string("-"));
			page_label.change_text(std::to_string(card_page + 1) + "/" + std::to_string(page_count()));
			return;
		}

		const CardEntry& c = cards[static_cast<size_t>(selected_index)];
		const int32_t mobid = mob_id_for_card(c.id);
		const std::string mname = mob_name_of(mobid);

		// 右页：怪名 + HP/MP。原生卡片页（怪物手册2.png）无论是否收集都固定显示
		// HP/MP ???（HP 玫红 PINK、MP 蓝 BLUE），本端无 Mob 数值源，恒 ??? 对齐原生。
		info_line[0].change_text(!mname.empty()
			? mname
			: Locale::format("monsterbook.stub_mob", std::to_string(c.id)));
		info_line[1].change_text("HP : ???");
		info_line[1].change_color(Color::Name::PINK);
		info_line[2].change_text("MP : ???");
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
		if (active_infotab == 1 && mbnode)
		{
			// tab1「怪物情报」= MOBINFO 描述/故事文本（原生按 220px 宽多行排版，本端单行截断）。
			nl::node ep = mbnode["episode"];
			if (ep)
			{
				std::string story = ep.get_string();
				if (story.size() > 60) story = story.substr(0, 60) + "...";
				status_line.change_text(story);
			}
			else
				status_line.change_text(Locale::text("monsterbook.tab_empty"));
		}
		else if (active_infotab == 2 && mbnode)
		{
			std::string drops;
			int shown = 0;
			for (const nl::node& r : mbnode["reward"])
			{
				if (shown >= 4) break;
				if (!drops.empty()) drops += ",";
				const int32_t itemid = static_cast<int32_t>(r.get_integer());
				// 2026-12-01：IDA 实证 GetItemSlot 显示道具（名字优先，兜底 id）。
				std::string in = ItemData::get(itemid).get_name();
				drops += in.empty() ? std::to_string(itemid) : in;
				++shown;
			}
			status_line.change_text(drops.empty()
				? Locale::text("monsterbook.tab_empty")
				: Locale::format("monsterbook.rewards", drops));
		}
		else if (active_infotab == 3 && mbnode)
		{
			// tab3「出没地区」= 地图名列表（原生 GetMapString，非裸 id）。
			std::string maps;
			int shown = 0;
			for (const nl::node& m : mbnode["map"])
			{
				if (shown >= 3) break;
				if (!maps.empty()) maps += ",";
				const int32_t mapid = static_cast<int32_t>(m.get_integer());
				std::string mn = NxHelper::Map::get_map_info_by_id(mapid).name;
				maps += mn.empty() ? std::to_string(mapid) : mn;
				++shown;
			}
			status_line.change_text(maps.empty()
				? Locale::text("monsterbook.tab_empty")
				: Locale::format("monsterbook.maps", maps));
		}
		else if (active_infotab == 0)
		{
			// tab0「基本情报」= 立绘 + HP/MP 概要，右页概要已在上方 info_line[0..2] 画出；
			// 故事文本已移到 tab1，此处 status_line 留空（原生 tab0 无描述列表分支）。
			status_line.change_text("");
		}
		else
		{
			status_line.change_text("");
		}
#endif

		page_label.change_text(std::to_string(card_page + 1) + "/" + std::to_string(page_count()));
	}

	void UIMonsterBook::select_card_by_index(int32_t index)
	{
		if (index < 0 || index >= static_cast<int32_t>(cards.size()))
			return;

		selected_index = index;
		selected_card_id = cards[static_cast<size_t>(index)].id;
		card_page = index / CARDS_PER_PAGE;
		refresh_info();
	}

	// 2026-12-01：搜索（对齐 Angel v83 CMonsterBookMan::GetCard 哈希精确匹配）。
	// BtSearch/回车 → 读搜索框 → 按怪名匹配当前视图卡片 → 跳转该卡；找不到给提示。
	void UIMonsterBook::do_search()
	{
		const std::string q = search_field.get_text();
		if (q.empty())
			return;
		for (int32_t i = 0; i < static_cast<int32_t>(cards.size()); ++i)
		{
			const std::string nm = mob_name_of(mob_id_for_card(cards[static_cast<size_t>(i)].id));
			if (nm == q)
			{
				select_card_by_index(i); // 精确匹配（原生 0x686368 ZXString::operator==）
				status_line.change_text(Locale::format("monsterbook.found", nm));
				return;
			}
		}
		// 精确未中：兜底子串匹配（highver/MinMS 体验，原生精确优先不丢）。
		for (int32_t i = 0; i < static_cast<int32_t>(cards.size()); ++i)
		{
			const std::string nm = mob_name_of(mob_id_for_card(cards[static_cast<size_t>(i)].id));
			if (!nm.empty() && nm.find(q) != std::string::npos)
			{
				select_card_by_index(i);
				status_line.change_text(Locale::format("monsterbook.found", nm));
				return;
			}
		}
		status_line.change_text(Locale::text("monsterbook.not_found"));
	}

	void UIMonsterBook::page_cards(int8_t delta)
	{
		int32_t np = static_cast<int32_t>(page_count()) - 1;
		card_page = std::max<int32_t>(0, std::min<int32_t>(np, card_page + delta));

		// 选中项跟随翻页落在新页首格（原生无此细节记录，取最直观行为并留日志）
		if (!cards.empty())
		{
			int32_t first = card_page * CARDS_PER_PAGE;
			if (selected_index < first || selected_index >= first + CARDS_PER_PAGE)
			{
				selected_index = first;
				selected_card_id = cards[static_cast<size_t>(first)].id;
			}
		}
		refresh_info();
	}

	int32_t UIMonsterBook::cell_at(Point<int16_t> cursorpos) const
	{
		if (!has_grid)
			return -1;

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
		const Point<int16_t> org = position + Point<int16_t>(ORG_X, ORG_Y);

		backgrnd.draw(DrawArgument(org) + fade);
		// 2026-12-03：参考端默认统计页无搜索框，仅卡片/标签页显示。
		if (!is_stats_mode())
			search_field.draw(Point<int16_t>(0, 0));

		// 便签筛选态（active_note>=0）即便筛出 0 张也留在卡片页（空 5×5 格），
		// 不跳基本情报页——否则切到没有卡的分类就以为卡片丢了。只有"未筛选且无选中卡"
		// 才显示书级统计页。
		const bool book_stats_mode = is_stats_mode();

		if (book_stats_mode)
		{
			// 图4 基本情报：左页书级统计（infoPage），右页空白。
			// infoPage 背景已印死 5 个原生标签，数值用 RIGHT 对齐填在标签右侧
			// 同一行（标签 canvas x≈8..115，数值右缘 canvas x≈158 → 窗内 x=org+198）。
			// y 沿用对齐背景标签的窗内行位，避免重复 label 造成叠字。
			infoPage.draw(DrawArgument(org + Point<int16_t>(40, 35)) + fade);
			header.draw(DrawArgument(org + Point<int16_t>(49, 30)) + fade);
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
					if (entry.id == Stage::get().get_player().get_monsterbook().get_cover()
						&& coverOv)
						coverOv.draw(DrawArgument(cell + coverOv.get_origin()) + fade);
					// 满5：奖牌画在格子左下（参考端），非旧版右上。
					if (owned && entry.level >= 5 && fullMark)
						fullMark.draw(DrawArgument(cell + Point<int16_t>(0, 38 - 11)) + fade);
				}
			}

			// 右页详情：怪名居中，HP/MP 底栏（未收集显示 ???）
			info_line[0].draw(DrawArgument(org + Point<int16_t>(DETAIL_X + 40, DETAIL_NAME_Y)) + fade);
			info_line[1].draw(DrawArgument(org + Point<int16_t>(DETAIL_X + 40, DETAIL_HP_Y)) + fade);
			info_line[2].draw(DrawArgument(org + Point<int16_t>(DETAIL_X + 40, DETAIL_MP_Y)) + fade);
			page_label.draw(DrawArgument(org + Point<int16_t>(GRID_X + 70, 288)) + fade);
		}

		status_line.draw(DrawArgument(org + Point<int16_t>(49, 322)) + fade);

		UIElement::draw_buttons(inter);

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
				sel.draw(DrawArgument(position + Point<int16_t>(450, 30 + 39 * active_infotab)) + fade);
		}
	}

	void UIMonsterBook::update()
	{
		UIElement::update();
		if (!is_stats_mode())
			search_field.update(position + Point<int16_t>(59, 30), Point<int16_t>(120, 16));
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
			case Buttons::BtPrevPage:   // id2003 @(270,285) 右页箭头 = 上一张卡（原生选卡）
				select_card_by_index(selected_index - 1);
				return Button::State::NORMAL;
			case Buttons::BtNextPage:   // id2004 @(407,285) 右页箭头 = 下一张卡（原生选卡）
				select_card_by_index(selected_index + 1);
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
		// 四源对照 A5：v83/Angel 无独立 Register/Release 包，原生右键语义 =
		// 设/取消封面，统一走 MONSTER_BOOK_COVER(0x39)+cardId（192 ContextMenu
		// 的 Register/Release 最终也只落到 SetBookCover）。s9 接受 0 或 238xxxx。
		int32_t idx = cell_at(cursorpos);
		if (idx < 0 || idx >= static_cast<int32_t>(cards.size()))
			return;
		if (!cards[static_cast<size_t>(idx)].owned) // 2026-12-01：未收集卡不能设封面
			return;
		select_card_by_index(idx);
		int16_t suffix = cards[static_cast<size_t>(idx)].id;
		if (suffix <= 0)
			return;
		int32_t card_itemid = 2380000 + static_cast<int32_t>(suffix);
		// 已是封面则取消（发 0），否则设为封面（发完整卡片 id）。
		int32_t to_send = (Stage::get().get_player().get_monsterbook().get_cover() == card_itemid)
			? 0 : card_itemid;
		MonsterBookSetCoverPacket(to_send).dispatch();
		status_line.change_text(Locale::text(to_send == 0
			? "monsterbook.cover_cleared" : "monsterbook.cover_set"));
		LOG(LOG_DEBUG, "UIMonsterBook: rightclick cover card_itemid=" << to_send
			<< " suffix=" << suffix);
	}

	void UIMonsterBook::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape) { deactivate(); return; }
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
