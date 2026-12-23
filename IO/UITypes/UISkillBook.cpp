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
#include "UISkillBook.h"
#include "UIMiscShells.h"
#include "UISoftKey.h"

#include "../UI.h"

#include "../Components/MapleButton.h"
#include "../Components/TwoSpriteButton.h"

#include "../../Character/SkillId.h"
#include "../../Character/SkillMacros.h"
#include "../../Data/JobData.h"
#include "../../Data/SkillData.h"
#include "../../Gameplay/Stage.h"

#include "../../Net/Packets/AttackAndSkillPackets.h"
#include "../../Net/Packets/PlayerPackets.h"
#include "../../Net/Packets/SkillMacroPackets.h"
#include "../../Util/Locale.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Misc.h"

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

		// 龙神(2001/2200-2218)与双刀(430-434)的技能分布在多个 img 号段：
		// get_subjob() 的泛化公式只命中其中一个，而且常命中空壳号段（例如
		// 2218 四转 tab → 2218.img 空壳、2210 二转 tab → 2210.img 空壳），
		// 导致 2211/2214/2217 这些真正有数据的号段在技能书里看不到。
		// 按 Job.cpp:42-65 的转职层级，把该页应显示的号段全部列出；调用方
		// 逐段并入技能列表并按 skill_id 去重。非这两族返回空，零回归。
		void family_extra_subjobs(uint16_t jobid, Job::Level lv, uint16_t primary, std::vector<uint16_t>& out)
		{
			std::vector<uint16_t> all;

			if (jobid == 2001 || (jobid >= 2200 && jobid <= 2218))
			{
				switch (lv)
				{
					case Job::Level::BEGINNER: all = { 2001 }; break;
					case Job::Level::FIRST:    all = { 2200 }; break;
					case Job::Level::SECOND:   all = { 2210, 2211, 2212 }; break;
					case Job::Level::THIRD:    all = { 2213, 2214, 2215 }; break;
					case Job::Level::FOURTH:   all = { 2216, 2217, 2218 }; break;
					default: break;
				}
			}
			else if (jobid >= 430 && jobid <= 434)
			{
				switch (lv)
				{
					case Job::Level::BEGINNER: all = { 0 }; break;
					case Job::Level::FIRST:    all = { 430 }; break;
					case Job::Level::SECOND:   all = { 431, 432 }; break;
					case Job::Level::THIRD:    all = { 433 }; break;
					case Job::Level::FOURTH:   all = { 434 }; break;
					default: break;
				}
			}

			for (uint16_t s : all)
				if (s != primary)
					out.push_back(s);
		}
	}

	UISkillBook::SkillIcon::SkillIcon(int32_t id) : skill_id(id) {}

	void UISkillBook::SkillIcon::drop_on_bindings(Point<int16_t> cursorposition, bool remove) const
	{
		auto keyconfig = UI::get().get_element<UIKeyConfig>();
		Keyboard::Mapping mapping = Keyboard::Mapping(KeyType::SKILL, skill_id);

		if (remove)
			keyconfig->unstage_mapping(mapping);
		else
			keyconfig->stage_mapping(cursorposition, mapping);
	}

	Icon::IconType UISkillBook::SkillIcon::get_type()
	{
		return Icon::IconType::SKILL;
	}

	UISkillBook::SkillDisplayMeta::SkillDisplayMeta(int32_t i, int32_t l, bool classic) : id(i), level(l)
	{
		const SkillData& data = SkillData::get(id);

		Texture ntx = data.get_icon(SkillData::Icon::NORMAL);
		Texture dtx = data.get_icon(SkillData::Icon::DISABLED);
		Texture motx = data.get_icon(SkillData::Icon::MOUSEOVER);
		icon = std::make_unique<StatefulIcon>(std::make_unique<SkillIcon>(id), ntx, dtx, motx);

		std::string namestr = data.get_name();
		// 2026-11-30：V技能(4xxxxxxx)在083 String/Skill.img 缺名字节点时，显示可见占位，
		// 避免技能栏出现"空名+空图标"无法辨认的行（图标缺像素属资源问题，另行导入）。
		if (namestr.empty() && id / 10000 >= 40000 && id / 10000 <= 40005)
			namestr = "V技能 " + std::to_string(id);
		else if (namestr.empty() && id >= 1000000 && id < 10000000 && id % 10000 == 1500)
			namestr = "6转技能 " + std::to_string(id);
		std::string levelstr = std::to_string(level);

		// 原生 v83 经典窗技能名/等级是纯黑（参考截图行内文字最暗像素 = (0,0,0)），
		// 上游的 EMPEROR (87,87,87) 只属于现代双列窗。
		const Color::Name textcolor = classic ? Color::Name::BLACK : Color::Name::EMPEROR;

		name_text = Text(Text::Font::A11M, Text::Alignment::LEFT, textcolor, namestr);
		level_text = Text(Text::Font::A11M, Text::Alignment::LEFT, textcolor, levelstr);

		constexpr uint16_t MAX_NAME_WIDTH = 97;
		size_t overhang = 3;

		// P0 2026-12-01（0xc0000005 @ 0xf8250，UIElement 构造内 operator new 后的
		// intrusive 链表写入）：原循环每轮 overhang += 1，而 namestr 每轮只缩短
		// (overhang-2) 字节，overhang 增长快于字符串缩短，长名时 namestr.end()-overhang
		// 必然越过 begin() → std::string::replace 向前方堆内存越界写，破坏 allocator
		// 元数据；下一次 UI 元素构造的 operator new 命中坏块，在 UIElement 构造函数
		// 写 [rax+0x10] 时触发访问违例。本次 V/VI 页签常亮（change_job i>=FIFTH 强制
		// active）使 5/6 转长占位名（"V技能 xxx"/"6转技能 xxx"）首次进入本循环，故
		// 「打开技能窗」才崩。修复：两道守卫——(1) 剩余可截长度必须 >= 2 才动手；
		// (2) overhang 以实际剩余长度为上限，绝不越过 begin()。越界时保留已截结果、
		// 打 WARN 退出，宁可名字略宽也不写坏堆。
		while (name_text.width() > MAX_NAME_WIDTH)
		{
			if (namestr.size() < 2 || overhang > namestr.size())
			{
				LOG(LOG_WARN, "UISkillBook: skill name truncate guard hit "
					<< "id=" << id << " size=" << namestr.size() << " overhang=" << overhang
					<< " width=" << name_text.width() << " — keep current text, no OOB write");
				break;
			}

			namestr.replace(namestr.end() - overhang, namestr.end(), "..");
			overhang += 1;

			name_text.change_text(namestr);
		}
	}

	void UISkillBook::SkillDisplayMeta::draw(Point<int16_t> parent, Point<int16_t> cell) const
	{
		// 图标本格 = 格底 + META（实测图标相对行底 (2,2)），几何写进 Icon 之后，
		// send_cursor / skill_by_position / 抓取偏移全部从它推；书名与等级沿用
		// 相对图标同一点的旧排版。
		const Point<int16_t> meta = cell + SKILL_META_OFFSET;

		icon->set_cell(meta);
		icon->draw_at(parent);

		Point<int16_t> base = parent + meta;

		name_text.draw(base + Point<int16_t>(38, -5));
		level_text.draw(base + Point<int16_t>(38, 13));
	}

	int32_t UISkillBook::SkillDisplayMeta::get_id() const
	{
		return id;
	}

	int32_t UISkillBook::SkillDisplayMeta::get_level() const
	{
		return level;
	}

	StatefulIcon* UISkillBook::SkillDisplayMeta::get_icon() const
	{
		return icon.get();
	}

	UISkillBook::UISkillBook(const CharStats& in_stats, const SkillBook& in_skillbook) : UIDragElement<PosSKILL>(), stats(in_stats), skillbook(in_skillbook), grabbing(false), tab(0), macro_enabled(false), sp_enabled(false)
	{
		nl::node Skill = UiAssetResolve::window("Skill");

		if (!UiAssetResolve::usable(Skill))
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		// v83 经典窗无 main 子节点：单列布局（r05-ui-layout.md §3）。
		classic = !UiAssetResolve::usable(Skill["main"]);

		nl::node main = Skill["main"];

		if (!UiAssetResolve::usable(main))
			main = Skill;

		nl::node ui_backgrnd = main["backgrnd"] ? main["backgrnd"] : Skill["backgrnd"];

		bg_dimensions = Texture(ui_backgrnd).get_dimensions();

		skilld = main["skill0"] ? main["skill0"] : Skill["skill0"];
		skille = main["skill1"] ? main["skill1"] : Skill["skill1"];
		skillb = main["skillBlank"] ? main["skillBlank"] : Skill["skillBlank"];
		line = main["line"] ? main["line"] : Skill["line"];

		// round96（P3 · skill/D11）083 取证结论：这三颗钮 **不属于 083**。
		//  - 083 `UIWindow.img/Skill` 的直接子节点经 orange-wz 128B 门禁实测只有
		//    `backgrnd / skill0 / skill1 / line / BtSpUp / Tab / tip0..tip2 / CoolTime / recommend`，
		//    **没有 `main` 子节点**，因此也不存在 `main/BtHyper`、`main/BtGuildSkill`、`main/BtRide`；
		//  - 083 `CUISkill::OnCreate @0x8aaa88` 里创建的按钮是
		//    `id 2010..2013`（x=119/159/199/239，y=131，步进 40）、`id 2023`（x=120, y=265）
		//    以及页签 `2000/2001`；全库 `*Hyper*` / `*GuildSkill*` 符号命中 0；
		//  - 故 `classic = !usable(Skill["main"])` 在 083 恒为 true，这三行 `try_maple_btn`
		//    在 083 包上恒为死代码（`Button::State::DISABLED` 也就无从谈起）。
		// 按 m09729「扩展功能可以不对齐」：保留三行与 DISABLED 作为本端扩展的显式占位，
		// 不删枚举（`send_key` switch 与索引耦合），但不为它们发明 083 行为。
		try_maple_btn(buttons, Buttons::BT_HYPER, main["BtHyper"]);
		try_maple_btn(buttons, Buttons::BT_GUILDSKILL, main["BtGuildSkill"]);
		try_maple_btn(buttons, Buttons::BT_RIDE, main["BtRide"]);
		// 宏指令钮不在 Skill 根下：按钮贴图取 Basic.img/BtMacro（48x18），
		// 点击后打开的宏编辑窗才是独立根 UIWindow.img/Macro（见 UIMacro）。
		try_maple_btn(buttons, Buttons::BT_MACRO, nl::nx::UI["Basic.img"]["BtMacro"], MACRO_BTN_TOPLEFT, "Skill/BtMacro");

		if (auto* b = find_btn(buttons, Buttons::BT_HYPER))
			b->set_state(Button::State::DISABLED);
		if (auto* b = find_btn(buttons, Buttons::BT_GUILDSKILL))
			b->set_state(Button::State::DISABLED);
		if (auto* b = find_btn(buttons, Buttons::BT_RIDE))
			b->set_state(Button::State::DISABLED);

		nl::node skillPoint = UiAssetResolve::window4("Skill")["skillPoint"];

		if (skillPoint)
		{
			sp_backgrnd = skillPoint["backgrnd"];
			sp_backgrnd2 = skillPoint["backgrnd2"];
			sp_backgrnd3 = skillPoint["backgrnd3"];

			try_maple_btn(buttons, Buttons::BT_CANCLE, skillPoint["BtCancle"], Point<int16_t>(bg_dimensions.x(), 0));
			try_maple_btn(buttons, Buttons::BT_OKAY, skillPoint["BtOkay"], Point<int16_t>(bg_dimensions.x(), 0));
			try_maple_btn(buttons, Buttons::BT_SPDOWN, skillPoint["BtSpDown"], Point<int16_t>(bg_dimensions.x(), 0));
			try_maple_btn(buttons, Buttons::BT_SPMAX, skillPoint["BtSpMax"], Point<int16_t>(bg_dimensions.x(), 0));
			try_maple_btn(buttons, Buttons::BT_SPUP, skillPoint["BtSpUp"], Point<int16_t>(bg_dimensions.x(), 0));

			if (auto* b = find_btn(buttons, Buttons::BT_SPDOWN))
				b->set_state(Button::State::DISABLED);

			sp_before = Charset(skillPoint["num"], Charset::Alignment::RIGHT);
			sp_after = Charset(skillPoint["num"], Charset::Alignment::RIGHT);
		}

		sp_used = Text(Text::Font::A12B, Text::Alignment::RIGHT, Color::Name::WHITE);
		sp_remaining = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::SUPERNOVA);
		sp_name = Text(Text::Font::A12B, Text::Alignment::CENTER, Color::Name::WHITE);

		// Wave3：去掉 (1,0) 假偏移。旧偏移让底图相对 position 右移 1px，组合栏
		// anchor_right_of(gap=-3) 按 dimension=175 对接时实际重叠变成 4px，且与
		// 「技能展开宏指令.png」里 Skill/backgrnd @ (0,0) 的逐像素对齐矛盾。
		if (ui_backgrnd)
			sprites.emplace_back(ui_backgrnd);
		if (main["backgrnd2"])
			sprites.emplace_back(main["backgrnd2"]);
		if (main["backgrnd3"])
			sprites.emplace_back(main["backgrnd3"]);

		nl::node macro = Skill["macro"];

		if (macro)
		{
			macro_backgrnd = macro["backgrnd"];
			macro_backgrnd2 = macro["backgrnd2"];
			macro_backgrnd3 = macro["backgrnd3"];

			try_maple_btn(buttons, Buttons::BT_MACRO_OK, macro["BtOK"], Point<int16_t>(bg_dimensions.x(), 0));

			// BtOK saves macros via SKILL_MACRO(110)
		}

		for (size_t i = 0; i < macro_labels.size(); i++)
			macro_labels[i] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK);

		nl::node close = basic_close_btn();

		if (close)
			buttons[Buttons::BT_CLOSE] = std::make_unique<MapleButton>(close, Point<int16_t>(bg_dimensions.x() - 23, 6));

		nl::node Tab = main["Tab"] ? main["Tab"] : Skill["Tab"];
		nl::node enabled = Tab["enabled"];
		nl::node disabled = Tab["disabled"];

		// v83 经典窗：整块 34x19 底板才是可点区（原生如此），页码点退化为
		// 叠在上面的贴图。底板与背包窗分类页签共用同一套件
		// （UIWindow.img/Item/New/Tab1=粉底=选中、Tab0=灰底=未选，下标=页号）。
		// r15 曾误判成「借错件」，换成 Skill/recommend/0（105x35 桃色横幅）——
		// 那块横幅在原生 379x291 对照帧里根本不存在，画出来正好盖掉
		// backgrnd 已烘焙的「技能」标题。判据：原生帧上粉色页签的黑色外框
		// = 帧 x3..36 / y23..41，与 Tab1/0 位图不透明外框 (0..33, 0..18) 同形。
		nl::node tab_plate = classic ? UiAssetResolve::window("Item")["New"] : nl::node();

		// 2026-11-30：技能栏从5页签扩到7（+V=5转、+VI=6转）。083 live 的 Skill/Tab
		// 只有0-4，tabid>=5 原先一律用节点4的贴图兜底（底板可点），V/VI 文字在 draw() 里叠。
		// 2026-12-01：V(tabid=5) 改用从192 UI_004.wz 跨 key 导入的独立资源 Tab5.img，
		//   节点  Skill/main/Tab/enabled/5  = 25x20 真PNG
		//          Skill/main/Tab/disabled/5 = 25x18 真PNG
		//   依据：192 Tab5.img probe 实证两节点均为真位图；跨 key（192 零IV AAAAAA== → xy GMS
		//   TSPHKw==）已按 batch_convert_key 流水线 verify 通过，live Tab5.img 935B 落盘。
		//   注意：这里必须用 nlnx 的 resolve("/" 分段)，不能用 operator[] 直接塞斜杠串——
		//   node.cpp:93-97 的 [] 只做单名 get_child，斜杠串会查不到而静默返回 null node。
		// VI(tabid=6) 三端无原生第7帧：282 仅 0-4 且全是 1x1 占位；192 最多到 /5；083 仅 0-4；
		//   TMS282.5 虽有 /6 但像素外置 _Canvas、probe 读 1x1 不可用。故本端自制 VI 图标：
		//   以 Tab5.img 的 V(enabled/5 25x20, disabled/5 25x18) 为基底，改色叠 "VI" 字样，
		//   经 orange-wz 构造 Tab6.img（Skill/main/Tab/enabled/6 与 disabled/6），
		//   跨 key 按 batch_convert_key(GMS→GMS, verify:true) 流水线过门，
		//   live Data/UI/Tab6.img probe 实证双帧为真 PNG（25x20 / 25x18, ARGB4444）。
		// 尺寸差异：083 原页码 glyph 15x12，Tab5 是 25x20（disabled 25x18）；draw() 里
		//   按 glyph.get_dimensions() 动态居中（cpp:553-556），无固定裁剪/缩放，故无需改 draw；
		//   25px 宽略溢 34x19 底板但仍在 34 页距内，不会压到相邻页签。
		for (uint16_t i = Buttons::BT_TAB0; i <= Buttons::BT_TAB6; ++i)
		{
			uint16_t tabid = i - Buttons::BT_TAB0;
			// art_id 只决定可点底板/兜底字形；V/VI 的「显示字形」下面分别覆盖为 Tab5/Tab6.img。
			uint16_t art_id = tabid <= 4 ? tabid : 4;   // 5/6 兜底4（显示字形见下覆盖）

			// 显示用字形节点：默认取 083 Skill/Tab/<state>/<art_id>；5/6 分别覆盖为自制 Tab5/Tab6.img。
			nl::node glyph_en = enabled[art_id];
			nl::node glyph_dis = disabled[art_id];

			if (tabid == 5)
			{
				nl::node tab5_en = nl::nx::UI.resolve("Tab5.img/Skill/main/Tab/enabled/5");
				nl::node tab5_dis = nl::nx::UI.resolve("Tab5.img/Skill/main/Tab/disabled/5");

				if (tab5_en && tab5_dis)
				{
					glyph_en = tab5_en;
					glyph_dis = tab5_dis;
				}
				else
				{
					// Tab5.img 缺失/节点失效 → 回退 IV 图标并告警，不留空页签。
					LOG(LOG_WARN, "UISkillBook: Tab5.img glyph invalid (enabled/5 or disabled/5) "
						<< "— fallback to art_id=4 for V tab");
				}
			}
			else if (tabid == 6)
			{
				// 三端无原生第7帧（enabled/6），VI 图标为自制：从 V 图标派生后入库 Tab6.img。
				// 节点与 V 同构，仅末位帧号 5→6；同用 nlnx resolve("/" 分段)，不用 operator[]。
				nl::node tab6_en = nl::nx::UI.resolve("Tab6.img/Skill/main/Tab/enabled/6");
				nl::node tab6_dis = nl::nx::UI.resolve("Tab6.img/Skill/main/Tab/disabled/6");

				if (tab6_en && tab6_dis)
				{
					glyph_en = tab6_en;
					glyph_dis = tab6_dis;
				}
				else
				{
					// Tab6.img 缺失/节点失效 → 继续兜底 4（IV 图标）并告警，不留空页签。
					// 注意：此分支必须保留，三端均无原生 /6，自制资源失效时不能让 VI 页签空白。
					LOG(LOG_WARN, "UISkillBook: Tab6.img glyph invalid (enabled/6 or disabled/6) "
						<< "— fallback to art_id=4 for self-made VI tab");
				}
			}

			if (glyph_dis && glyph_en && disabled[art_id] && enabled[art_id])
			{
				// glyph_pos 只给 else 分支的按钮用，而那颗按钮仍以 083 art_id 贴图构成，
				// 故尺寸必须取 enabled[art_id]（15x12），不能用 glyph_en（V 为 25x20）。
				Point<int16_t> dim = Texture(enabled[art_id]).get_dimensions();
				// 2026-12-01 tab viewport：offset=0 的**基准**中心/位置。
				// 真正绘制/命中由 refresh_tab_layout() 按 -pitch*tab_scroll_offset 平移；
				// 修掉 tab5 中心 x=190 / tab6=224 超出 175 宽经典窗、按钮 bounds 在窗口外
				// → UIElement::send_cursor:418 的 is_active&&bounds.contains 永不成立 → "点5/6转没反应"。
				int16_t base_center = TAB_SLOT0_CENTER + TAB_PLATE_PITCH * static_cast<int16_t>(tabid);
				Point<int16_t> glyph_pos(base_center - dim.x() / 2, TAB_CENTER_Y - dim.y() / 2);

				nl::node plate_dis = tab_plate["Tab0"][art_id];
				nl::node plate_en = tab_plate["Tab1"][art_id];

				if (plate_dis && plate_en)
				{
					classic_tab_plate = true;
					tab_glyph_en[tabid] = Texture(glyph_en);
					tab_glyph_dis[tabid] = Texture(glyph_dis);
					tab_base_pos[tabid] = TAB_PLATE_TOPLEFT + Point<int16_t>(static_cast<int16_t>(TAB_PLATE_PITCH * tabid), 0);
					buttons[i] = std::make_unique<TwoSpriteButton>(plate_dis, plate_en, tab_base_pos[tabid]);
				}
				else
				{
					tab_base_pos[tabid] = glyph_pos;
					buttons[i] = std::make_unique<TwoSpriteButton>(disabled[art_id], enabled[art_id], tab_base_pos[tabid]);
				}
			}
		}

		nl::node bt_spup = main["BtSpUp"] ? main["BtSpUp"] : Skill["BtSpUp"];
		uint16_t y_adj = 0;

		for (uint16_t i = Buttons::BT_SPUP0; i <= Buttons::BT_SPUP11; ++i)
		{
			if (!bt_spup)
				break;

			uint16_t x_adj = 0;
			uint16_t spupid = i - Buttons::BT_SPUP0;

			// v83 经典窗列表区只有 4 行，多余升级钮会画到窗口外（无裁剪）。
			if (classic && spupid >= CLASSIC_ROWS)
				break;

			if (spupid % 2)
				x_adj = ROW_WIDTH;

			// v83 经典单列：升级钮固定在行右侧（现代双列时才有第二列）。
			Point<int16_t> spup_position = classic
				? CLASSIC_SKILL_OFFSET + CLASSIC_SPUP_OFFSET + Point<int16_t>(0, static_cast<int16_t>(ROW_HEIGHT * spupid))
				: SKILL_OFFSET + Point<int16_t>(124 + x_adj, 20 + y_adj);
			buttons[i] = std::make_unique<MapleButton>(bt_spup, spup_position);

			if (spupid % 2)
				y_adj += ROW_HEIGHT;
		}

		// 书名：A11M + CENTER。本引擎的 CENTER 语义是「绘制点 = 文字中心」
		// （LayoutBuilder::add_line 里 line_x -= ax/2），maxwidth 只用于换行，
		// 不会把文字摆到盒子中间 —— 别按「150px 盒内居中」去推绘制点。
		booktext = Text(Text::Font::A11M, Text::Alignment::CENTER,
			Color::Name::WHITE, "", 150);
		splabel = Text(Text::Font::A12M, Text::Alignment::RIGHT, Color::Name::BLACK);

		slider = classic
			? Slider(
				Slider::Type::DEFAULT_SILVER, Range<int16_t>(CLASSIC_SLIDER_TOP, CLASSIC_SLIDER_BOTTOM), CLASSIC_SLIDER_X, CLASSIC_ROWS, 1,
				[&](bool upwards)
				{
					int16_t shift = upwards ? -1 : 1;
					bool above = offset + shift >= 0;
					bool below = offset + CLASSIC_ROWS + shift <= skillcount;

					if (above && below)
						change_offset(offset + shift);
				}
				)
			: Slider(
				Slider::Type::DEFAULT_SILVER, Range<int16_t>(93, 317), 295, ROWS, 1,
				[&](bool upwards)
				{
					int16_t shift = upwards ? -1 : 1;
					bool above = offset + shift >= 0;
					bool below = offset + 4 + shift <= skillcount;

					if (above && below)
						change_offset(offset + shift);
				}
				);

		change_job(stats.get_stat(MapleStat::Id::JOB));

		set_macro(false);
		set_skillpoint(false);

		dimension = bg_dimensions;
		dragarea = Point<int16_t>(dimension.x(), 20);
		// 多分辨率：首次打开（未拖过）按当前视口居中。
		center_if_position_unset(dimension);
	}

	void UISkillBook::draw(float alpha) const
	{
		UIElement::draw_sprites(alpha);

		// 龙神专属龙/蛋层：原生 CUISkillEx::OnCreate 在 backgrnd 之后、技能格之前加载龙层，
		// 属面板背景装饰，故在技能行/按钮之前绘制（末尾再画会盖住技能）。
		draw_evan_panel(alpha);

		if (classic)
		{
			// v83 经典窗（175x289）分区实测（对照帧 = 技能展开宏指令.png，与
			// UIWindow.img/Skill/backgrnd 逐像素对齐后 xoff/yoff 均为 0）：
			// 标题 0..20（已烘焙）· tab 条 23..41 · 红下划线 42..44（已烘焙）·
			// 书封暗栏 55..86（暗底 62..80）· 列表区 87..257 · 技能点行 258..289。
			// 「技能」标题、tab 条白底、红下划线、暗栏都在 backgrnd 里烤好了，
			// 客户端只补三件：tab 底板（按钮）+ 页码点 + 书页图标/书名。
			// 页码点必须等 UIElement::draw_buttons 之后再画（见本函数末尾），
			// 否则会被底板盖掉。
			// 技能点数值：SP 白框（backgrnd 烘焙）边框 = 帧 x62..111 / y265..281
			// ⇒ 窗口相对 x61..110。R27-B1b 按原生帧重量：数字「0」墨迹 = x 103..107、
			// y 268..276，与该帧的白框上边框（y265）只差 +3 —— 和背包金币框
			// （边框 266 / 数字 269）同一把尺，互相印证。
			// 旧值 (92, 274) 出自另一张全屏截图的「窗口原点 (308,2)」推算法，那套
			// 读法把数字放到框中间（x86..91）且低 6px；本帧逐像素图直接否掉了它。
			// splabel = A12M + RIGHT，沿用「墨迹左 = draw_x - 推进量 6」⇒ draw_x = 109。
			// 书封暗栏（bookicon / booktext）在此**只画一次**：原生叠放次序是
			// 底板(按钮)→页码点→书页→书名，书名/书页必须在 draw_buttons 之后才画
			// （见本函数末尾 line ~509）。之前这里多画了一次 booktext，且 x 取
			// 28+width/2、与末尾 BOOK_TEXT_CENTER_X 不同 → 「冒险家技能」被显示两遍。
			splabel.draw(position + Point<int16_t>(109, splabel.y_for_ink_top(268)));
		}
		else
		{
			bookicon.draw(position + Point<int16_t>(11, 85));
			booktext.draw(position + Point<int16_t>(173, 59));
			splabel.draw(position + Point<int16_t>(304, 23));
		}

		const int16_t rows = visible_rows();

		if (classic)
		{
			// 单列技能行：起点 CLASSIC_SKILL_OFFSET=(7,99)，行距 40，可见 4 行；
			// 现代双列布局（第二列 x=153 已越出 175 宽窗口）仅现代窗使用。
			for (int16_t i = 0; i < rows; i++)
			{
				const Point<int16_t> cell = skill_cell(i);
				Point<int16_t> pos = position + cell;
				size_t index = skill_index(i);

				if (index < skills.size())
				{
					if (check_required(skills[index].get_id()))
					{
						skille.draw(pos);
					}
					else
					{
						skilld.draw(pos);
						skills[index].get_icon()->set_state(StatefulIcon::State::DISABLED);
					}

					skills[index].draw(position, cell);

					if (i < rows - 1)
						line.draw(pos + LINE_OFFSET);
				}
			}
		}
		else
		{
			for (int16_t i = 0; i < rows; i++)
			{
				const Point<int16_t> cell = skill_cell(i);
				Point<int16_t> pos = position + cell;
				size_t index = skill_index(i);

				if (index < skills.size())
				{
					if (check_required(skills[index].get_id()))
					{
						skille.draw(pos);
					}
					else
					{
						skilld.draw(pos);
						skills[index].get_icon()->set_state(StatefulIcon::State::DISABLED);
					}

					skills[index].draw(position, cell);
				}
				else
				{
					skillb.draw(pos);
				}

				if (i < rows - 2)
					line.draw(pos + LINE_OFFSET);
			}
		}

		slider.draw(position);

		// 2026-11-11：组合栏改由独立窗 UISkillMacroEx 绘制。
		// 这里若再画 SkillMacro backgrnd + "#1/#2/…" 标签，就会和右侧真组合栏
		// 叠出用户报的多余「1/2/3/4/5」。

		if (sp_enabled)
		{
			Point<int16_t> sp_pos = position + Point<int16_t>(bg_dimensions.x(), 0);

			sp_backgrnd.draw(sp_pos);
			sp_backgrnd2.draw(sp_pos);
			sp_backgrnd3.draw(sp_pos);

			Point<int16_t> sp_level_pos = sp_pos + Point<int16_t>(78, 149);

			sp_before.draw(sp_before_text, 12, sp_level_pos);
			sp_after.draw(sp_after_text, 11, sp_level_pos + Point<int16_t>(78, 0));
			sp_used.draw(sp_pos + Point<int16_t>(82, 87));
			sp_remaining.draw(sp_pos + Point<int16_t>(76, 65));
			sp_name.draw(sp_pos + Point<int16_t>(97, 35));
			sp_skill.draw(sp_pos + Point<int16_t>(13, 31));
		}

		UIElement::draw_buttons(alpha);

		if (classic)
		{
			// 必须在按钮之后：原生叠放次序是 底板（按钮）→ 页码点 → 书页 → 书名，
			// 页码点只是叠在粉/灰底板上的贴图，先画会被底板盖掉。
			// Texture 以 origin 为锚点（top-left = 绘制点 - origin），故加回 get_origin()
			// 才能按「左上角」落位。
			if (classic_tab_plate)
			{
				for (size_t t = 0; t < tab_glyph_en.size(); ++t)
				{
					const Texture& glyph = (t == tab) ? tab_glyph_en[t] : tab_glyph_dis[t];

					if (!glyph.is_valid())
						continue;

					// 未到该转职层数时按钮是 inactive，原生连底板带点一起不画。
					// （draw 是 const，find_btn 要非 const 引用，故这里直接查表。）
					auto bit = buttons.find(static_cast<uint16_t>(Buttons::BT_TAB0 + t));

					if (bit == buttons.end() || !bit->second->is_active())
						continue;

					Point<int16_t> dim = glyph.get_dimensions();
					// 2026-12-01：字形跟按钮一起按 offset 平移，保证页码点画在底板上。
				// tab_slot_center 已含 -pitch*tab_scroll_offset；不可见页按钮 inactive，上方 is_active() 跳过。
				int16_t slot_center = tab_slot_center(static_cast<uint16_t>(t));

					glyph.draw(position + Point<int16_t>(slot_center - dim.x() / 2, TAB_CENTER_Y - dim.y() / 2) + glyph.get_origin());
				}
			}

			bookicon.draw(position + BOOK_TOPLEFT + bookicon.get_origin());
			booktext.draw(position + Point<int16_t>(BOOK_TEXT_CENTER_X, booktext.y_for_ink_top(BOOK_TEXT_INK_TOP)));
		}
	}

	Button::State UISkillBook::button_pressed(uint16_t id)
	{
		int16_t cur_sp = std::stoi(splabel.get_text());

		switch (id)
		{
		case Buttons::BT_CLOSE:
			close();
			break;
		case Buttons::BT_MACRO:
			// 原生：技能窗的「宏指令」只开**技能组合栏**（UIWindow.img/SkillMacro 207x289），
			// 且紧贴技能窗右侧。旧实现一次 emplace UIMacro / UISkillMacroEx / UISkillEx
			// (+ 法师的 UIAranSkillGuide) 四个窗，且它们构造函数里还会再弹 UISoftKey
			// （安全键盘 = 二级密码那张 148x278 底板），于是一点击糊满屏幕。
			set_macro(!macro_enabled);
			if (macro_enabled)
			{
#ifdef USE_NX
				if (!UiAssetResolve::usable(UiAssetResolve::window("SkillMacro")))
				{
					UiAssetResolve::diag_once("skillbook SkillMacro",
						"SkillMacro missing — SoftKey shell 预留");
					LOG(LOG_WARN, "UISkillBook: SkillMacro unusable — skip open");
					set_macro(false);
					break;
				}
#endif
				auto mex = UI::get().get_element<UISkillMacroEx>();
				if (!mex)
					mex = UI::get().emplace<UISkillMacroEx>();
				else if (!mex->is_active())
					mex->makeactive();

				// gap = -3：原生帧里技能窗 175 宽起于 x=0，组合栏起于 x=172（重叠 3px），
				// 两窗同高 289 ⇒ 顶边对齐。见 evidence/r15-skillmacro/README.md。
				if (mex)
					mex->anchor_right_of(*this, -3);
			}
			break;
		case Buttons::BT_CANCLE:
			set_skillpoint(false);
			break;
		case Buttons::BT_OKAY:
		{
			int32_t used = std::stoi(sp_used.get_text());

			while (used > 0)
			{
				spend_sp(sp_id);
				used--;
			}

			change_sp();
			set_skillpoint(false);
		}
		break;
		case Buttons::BT_SPDOWN:
		{
			int32_t used = std::stoi(sp_used.get_text());
			int32_t sp_after = std::stoi(sp_after_text);
			int32_t sp_before = std::stoi(sp_before_text);
			used--;
			sp_after--;

			sp_after_text = std::to_string(sp_after);
			sp_used.change_text(std::to_string(used));
			sp_remaining.change_text(std::to_string(cur_sp - used));

			if (auto* b = find_btn(buttons, Buttons::BT_SPUP))
				b->set_state(Button::State::NORMAL);
			if (auto* b = find_btn(buttons, Buttons::BT_SPMAX))
				b->set_state(Button::State::NORMAL);

			if (sp_after - 1 == sp_before)
				return Button::State::DISABLED;

			return Button::State::NORMAL;
		}
		break;
		case Buttons::BT_SPMAX:
		{
			int32_t used = std::stoi(sp_used.get_text());
			int32_t sp_before = std::stoi(sp_before_text);
			int32_t sp_touse = sp_masterlevel - sp_before - used;

			used += sp_touse;

			sp_after_text = std::to_string(sp_masterlevel);
			sp_used.change_text(std::to_string(used));
			sp_remaining.change_text(std::to_string(cur_sp - used));

			if (auto* b = find_btn(buttons, Buttons::BT_SPUP))
				b->set_state(Button::State::DISABLED);
			if (auto* b = find_btn(buttons, Buttons::BT_SPDOWN))
				b->set_state(Button::State::NORMAL);

			return Button::State::DISABLED;
		}
		break;
		case Buttons::BT_SPUP:
		{
			int32_t used = std::stoi(sp_used.get_text());
			int32_t sp_after = std::stoi(sp_after_text);
			used++;
			sp_after++;

			sp_after_text = std::to_string(sp_after);
			sp_used.change_text(std::to_string(used));
			sp_remaining.change_text(std::to_string(cur_sp - used));

			if (auto* b = find_btn(buttons, Buttons::BT_SPDOWN))
				b->set_state(Button::State::NORMAL);

			if (sp_after == sp_masterlevel)
			{
				if (auto* b = find_btn(buttons, Buttons::BT_SPMAX))
					b->set_state(Button::State::DISABLED);

				return Button::State::DISABLED;
			}

			return Button::State::NORMAL;
		}
		break;
		case Buttons::BT_TAB0:
		case Buttons::BT_TAB1:
		case Buttons::BT_TAB2:
		case Buttons::BT_TAB3:
		case Buttons::BT_TAB4:
		case Buttons::BT_TAB5:
		case Buttons::BT_TAB6:
			// 2026-12-01：命中区已由 refresh_tab_layout 平移进窗口内，点击可触发。
			// ensure 使选中页稳定留在 viewport（TAB 键路径也走它）；可见页点击零扰动。
			change_tab(id - Buttons::BT_TAB0);
			ensure_tab_visible(id - Buttons::BT_TAB0);

			return Button::State::PRESSED;
		case Buttons::BT_SPUP0:
		case Buttons::BT_SPUP1:
		case Buttons::BT_SPUP2:
		case Buttons::BT_SPUP3:
		case Buttons::BT_SPUP4:
		case Buttons::BT_SPUP5:
		case Buttons::BT_SPUP6:
		case Buttons::BT_SPUP7:
		case Buttons::BT_SPUP8:
		case Buttons::BT_SPUP9:
		case Buttons::BT_SPUP10:
		case Buttons::BT_SPUP11:
			// 长按连升起点：与单击同一按下帧记录 row/时刻。
			sp_hold_row = static_cast<int16_t>(id - Buttons::BT_SPUP0 + offset);
			sp_hold_start = std::chrono::steady_clock::now();
			send_spup(id - Buttons::BT_SPUP0 + offset);

			// 原生 BtSpUp 四态齐全（orange-wz 实查 normal/pressed 逐像素差 226/576B，
			// maxDelta 102）。旧实现 break 后落到函数末尾 return NORMAL，按下帧一帧都画不出来。
			return Button::State::PRESSED;
		case Buttons::BT_MACRO_OK:
			ChangeSkillMacroPacket().dispatch();
			LOG(LOG_DEBUG, "UISkillBook: SKILL_MACRO saved slots=" << SkillMacros::get().size());
			set_macro(false);
			break;
		case Buttons::BT_HYPER:
		case Buttons::BT_GUILDSKILL:
		case Buttons::BT_RIDE:
		default:
			break;
		}

		return Button::State::NORMAL;
	}

	void UISkillBook::toggle_active()
	{
		if (!is_skillpoint_enabled())
		{
			bool was_active = is_active();
			UIElement::toggle_active();

			clear_tooltip();

			// K 键关闭走的是 pre_add → toggle_active()（不是 close()）：
			// 收窗时必须把技能组合栏（UISkillMacroEx，独立窗）一起收掉，
			// 否则就是用户报的「技能窗关了组合栏还在」。
			if (was_active && !is_active())
			{
				if (auto mex = UI::get().get_element<UISkillMacroEx>())
					mex->deactivate();

				macro_enabled = false;

				if (auto* b = find_btn(buttons, Buttons::BT_MACRO_OK))
					b->set_active(false);

				dimension = bg_dimensions;
			}
		}
	}

	void UISkillBook::doubleclick(Point<int16_t> cursorpos)
	{
		const SkillDisplayMeta* skill = skill_by_position(cursorpos);

		if (skill)
		{
			int32_t skill_id = skill->get_id();
			int32_t skill_level = skillbook.get_level(skill_id);

			if (skill_level > 0)
				Stage::get().get_combat().use_move(skill_id);
		}
	}

	void UISkillBook::remove_cursor()
	{
		UIDragElement::remove_cursor();

		slider.remove_cursor();
		clear_spup_pressed();
	}

	void UISkillBook::clear_spup_pressed()
	{
		for (uint16_t i = Buttons::BT_SPUP0; i <= Buttons::BT_SPUP11; ++i)
			if (auto* b = find_btn(buttons, i))
				if (b->get_state() == Button::State::PRESSED)
					b->set_state(Button::State::NORMAL);
	}

	Cursor::State UISkillBook::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		Cursor::State dstate = UIDragElement::send_cursor(clicked, cursorpos);

		if (dragged)
			return dstate;

		Point<int16_t> cursor_relative = cursorpos - position;

		if (slider.isenabled())
		{
			if (Cursor::State new_state = slider.send_cursor(cursor_relative, clicked))
			{
				clear_tooltip();

				return new_state;
			}
		}

		if (!grabbing)
		{
			// v83 经典单列：一行一个技能、每行推进；现代双列：奇偶分列、每两行推进。
			const int16_t rows = visible_rows();

			for (int16_t r = 0; r < rows; r++)
			{
				size_t i = skill_index(r);

				if (i >= skills.size())
					break;

				// 命中 = draw 刚写进 Icon 的本格（格底 + SKILL_META_OFFSET）。
				// 旧实现在这里另算一个 Rectangle(0,32,0,32) 贴到**格底**上，而图标画在
				// 格底 +（2,2），抓取偏移又按格底算 —— 三处三个点，鼠标看着压在图标上
				// 却不算这格。现在都从 Icon 的几何回推，画哪点哪。
				StatefulIcon* icon = skills[i].get_icon();

				if (!icon->contains(position, cursorpos))
					continue;

				selected_skill_id = skills[i].get_id();
				if (clicked)
				{
					clear_tooltip();
					grabbing = true;

					int32_t skill_id = skills[i].get_id();
					int32_t skill_level = skillbook.get_level(skill_id);

					if (skill_level > 0 && !SkillData::get(skill_id).is_passive())
					{
						icon->start_drag_at(position, cursorpos);
						UI::get().drag_icon(icon);

						return Cursor::State::GRABBING;
					}
					else
					{
						return Cursor::State::IDLE;
					}
				}
				else
				{
					icon->set_state(StatefulIcon::State::MOUSEOVER);
					show_skill(skills[i].get_id());

					return Cursor::State::IDLE;
				}
			}

			for (size_t i = 0; i < skills.size(); i++)
				skills[i].get_icon()->set_state(StatefulIcon::State::NORMAL);

			clear_tooltip();
		}
		else
		{
			grabbing = false;
		}

		// 松开/移出时收回「+」钮的 PRESSED：UIElement::remove_cursor 只清 MOUSEOVER，
		// 不处理 PRESSED，不收会永久卡在按下帧。
		if (!clicked)
			clear_spup_pressed();

		// 长按连升：motion 帧也走 !clicked，但 primary_down 仍为 true —— 只在真松手清。
		if (!clicked && !UI::get().is_primary_down())
		{
			sp_hold_row = -1;
			sp_hold_start = {};
		}

		return UIElement::send_cursor(clicked, cursorpos);
	}

	void UISkillBook::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed)
		{
			if (escape)
			{
				if (sp_enabled)
					set_skillpoint(false);
				else
					close();
			}
			else if (keycode == KeyAction::Id::TAB)
			{
				clear_tooltip();

				// 2026-12-01：TAB 键循环页签放行 V/VI。旧式 `new_tab < BT_TAB6 &&
				// id<=level` 有两个暗门：4转角色 level=FOURTH 时 id=5>4 直接回卷，
				// 且 tab>=5 时 new_tab>=BT_TAB6 也回卷 —— 键盘永远到不了 5/6转页。
				// 现改为：目标页 <= job level（前4页原件保持），或目标是 V/VI（5/6，
				// 恒常亮）则前进；越过 VI 回卷到 I。
				Job::Level level = job.get_level();
				uint16_t next = tab + 1;

				bool allowed = (next <= level) ||
					(next >= Job::Level::FIFTH && next <= Job::Level::SIXTH);

				uint16_t target = allowed ? next : Job::Level::BEGINNER;
				change_tab(target);
				// 2026-12-01：TAB 键切到 V/VI（滑出 5 槽 viewport）时自动滚动 offset 使其可见。
				// 鼠标点击 I..IV 时目标已在视口内，ensure 早退 → 零扰动。
				ensure_tab_visible(target);
			}
			else if (keycode == 'S' || keycode == 's')
			{
				if (selected_skill_id > 0) {
					SpendSpPacket(selected_skill_id).dispatch();
					LOG(LOG_DEBUG, "UISkillBook: SpendSp selected id=" << selected_skill_id);
				} else {
					
				}
			}
			else if (keycode == 'U' || keycode == 'u' || keycode == 'F' || keycode == 'f')
			{
				if (selected_skill_id > 0) {
					// 与 doubleclick 同路：Combat::use_move（含瞬移/二段跳本地位移 + USE_SKILL 91）
					Stage::get().get_combat().use_move(selected_skill_id);
					LOG(LOG_DEBUG, "UISkillBook: use_move selected id=" << selected_skill_id);
				}
			}
			else if (keycode == 'T' || keycode == 't')
			{
				auto ui = UI::get().get_element<UITransform>();
				if (!ui) ui = UI::get().emplace<UITransform>();
				else if (!ui->is_active()) ui->makeactive();
			}
			else if (keycode == 'P' || keycode == 'p')
			{
				auto ui = UI::get().get_element<UISkillUp>();
				if (!ui) ui = UI::get().emplace<UISkillUp>();
				else if (!ui->is_active()) ui->makeactive();
			}
		}
	}

	void UISkillBook::send_scroll(double yoffset)
	{
		// UIStateGame::send_scroll 广播给所有 active 元素；只处理光标落在本窗的情况，
		// 否则技能窗与组合栏（同屏贴靠）会被一次滚轮同时滚动。
		Point<int16_t> cursor = UI::get().get_cursor_position();
		if (!is_in_range(cursor))
			return;

		// 2026-12-01 tab 条左右滑动：光标落在 tab 条带（窗口相对 y=21..43，
		// x 在窗口宽内）时，经典窗滚轮滚页签 viewport；现代窗 7 页全可见、
		// 无 tab 可滚（max=0）则不吞滚轮，照旧滚技能列表 → 零回归。
		Point<int16_t> rel = cursor - position;
		if (rel.y() >= TAB_STRIP_TOP && rel.y() <= TAB_STRIP_BOTTOM &&
			rel.x() >= 0 && rel.x() <= dimension.x())
		{
			int16_t max = classic ? TAB_MAX_OFFSET : 0;
			if (max > 0)
			{
				// 与 Slider::send_scroll(Slider.cpp:373-385) 同语义：
				// yoffset<0（下滚）→ 看后面的页 → offset+1；yoffset>0（上滚）→ offset-1。
				int16_t shift = (yoffset < 0) ? 1 : ((yoffset > 0) ? -1 : 0);
				if (shift != 0)
				{
					int16_t next = static_cast<int16_t>(tab_scroll_offset + shift);
					if (next < 0)
						next = 0;
					if (next > max)
						next = max;

					if (next != tab_scroll_offset)
					{
						tab_scroll_offset = next;
						refresh_tab_layout();
						LOG(LOG_INFO, "UISkillBook: tab_scroll offset=" << tab_scroll_offset
							<< " visible=" << visible_tab_slots());
					}
				}
				return;
			}
		}

		slider.send_scroll(yoffset);
	}

	UIElement::Type UISkillBook::get_type() const
	{
		return TYPE;
	}

	void UISkillBook::update_stat(MapleStat::Id stat, int16_t value)
	{
		switch (stat)
		{
		case MapleStat::Id::JOB:
			change_job(value);
			break;
		case MapleStat::Id::SP:
			change_sp();
			break;
		}
	}

	void UISkillBook::update_skills(int32_t skill_id)
	{
		(void)skill_id;

		// 旧实现直接 change_tab(tab) 重建整表，尾部 setrows + change_offset(0)
		// 把滑块 row 与列表 offset 一起归零 —— 用户报「底部升级后跳回顶部」。
		// 保留重建（新学会的技能也要进表），但把滚动位置钳回新表有效范围。
		const uint16_t old_offset = offset;

		change_tab(tab);

		const int16_t rows = visible_rows();
		int16_t max_offset = static_cast<int16_t>(skillcount) - rows;

		if (max_offset < 0)
			max_offset = 0;

		uint16_t keep = old_offset;

		if (keep > static_cast<uint16_t>(max_offset))
			keep = static_cast<uint16_t>(max_offset);

		change_offset(keep);
		// 2 参 setrows 会把 Slider 内部 row 归零，这里用 3 参同步回同一位置。
		slider.setrows(static_cast<int16_t>(keep), rows, static_cast<int16_t>(skillcount));
	}

	// 龙神专属技能面板（据 MapleStoryT IDB 13340 `CUISkillEx::OnCreate @0x15e4510` 逐字复刻索引规则）：
	//   Dragon/%d 的 %d = get_job_level(job)，龙神走 get_evan_job_level(0x4bba50)：
	//     2200/2210→1, 2211/2212/2213→2, 2214/2215/2216→3, 2217/2218→4。
	//     资源 Dragon/4/0 是 UOL(../3/0) 别名，故 1..4 都有帧（原生用 1..4）。
	//   egg/%d 的 %d：任务 22130 完成→3；否则 22011/22007 分支→2/1（OnCreate 反编译 L1121-1157/汇编 15e5a81-15e5aec）。
	//   动画循环 = 原生 Animate(GA_REPEAT)，本端 Animation::update() 默认循环。
	// 本端适配（非逐字节，如实标注）：龙/蛋锚点原生取 backgrnd 层的 Getlt()，本端以窗口 position 为锚，
	//   逐帧 origin（如 Dragon 首帧 -118/-79）由 DrawArgument 自动应用，效果等价但非同一套坐标系。
	void UISkillBook::load_evan_panel()
	{
		has_evan_panel = false;
#ifdef USE_NX
		const uint16_t jobid = job.get_id();
		if (jobid != 2001 && !(jobid >= 2200 && jobid <= 2218))
			return;

		nl::node skillEx = UiAssetResolve::window("SkillEx");
		if (!UiAssetResolve::usable(skillEx))
			return;

		int dragon_idx = 0;
		switch (jobid)
		{
			case 2200: case 2210: dragon_idx = 1; break;
			case 2211: case 2212: case 2213: dragon_idx = 2; break;
			case 2214: case 2215: case 2216: dragon_idx = 3; break;
			case 2217: case 2218: dragon_idx = 4; break;
			default: break; // 2001 初心：原生 job==2001 不走 Dragon 分支
		}

		int egg_idx = 0;
		const auto& quests = Stage::get().get_player().get_quests();
		if (quests.is_completed(22130))
			egg_idx = 3;
		else if (quests.is_completed(22011))
			egg_idx = 2;
		else if (quests.is_completed(22007))
			egg_idx = 1;

		bool loaded = false;
		if (dragon_idx > 0)
		{
			nl::node node = skillEx["Dragon"][std::to_string(dragon_idx)];
			if (UiAssetResolve::usable(node))
			{
				evan_dragon = Animation(node);
				loaded = true;
				LOG(LOG_INFO, "UISkillBook: Evan dragon job=" << jobid << " idx=" << dragon_idx
					<< " frames=" << evan_dragon.get_frame_count());
			}
		}
		if (egg_idx > 0)
		{
			nl::node node = skillEx["egg"][std::to_string(egg_idx)];
			if (UiAssetResolve::usable(node))
			{
				evan_egg = Animation(node);
				loaded = true;
				LOG(LOG_INFO, "UISkillBook: Evan egg idx=" << egg_idx
					<< " frames=" << evan_egg.get_frame_count());
			}
		}
		has_evan_panel = loaded;
#endif
	}

	void UISkillBook::draw_evan_panel(float alpha) const
	{
#ifdef USE_NX
		if (!has_evan_panel)
			return;
		// 原生在 backgrnd 之后按 z 叠加龙层；帧 origin 自带负偏移，DrawArgument 自动应用。
		DrawArgument args(position);
		evan_dragon.draw(args, alpha);
		evan_egg.draw(args, alpha);
#endif
	}

	void UISkillBook::change_job(uint16_t id)
	{
		job.change_job(id);
		load_evan_panel();

		Job::Level level = job.get_level();

		// 2026-12-01：V/VI（5/6转）页签改为常亮常可点。
		// 依据：简化版转职脚本不改 jobid（5/6转是技能不是 job），真实4转角色
		// 的 job level 永远停在 FOURTH，旧逻辑 i<=level 会把 BT_TAB5/BT_TAB6
		// set_active(false)，用户截图证实只有 I~IV 四个页签。5/6转技能已学的
		// 角色必须能点开 V/VI 查看，故对 i>=5 强制 active；前4页签保持原逻辑。
		// draw() 里按 is_active() 跳过贴图（:511-516）随本处联动自动放行。
		// 2026-12-01：统一走 refresh_tab_layout —— 在职业可达门控之外，
		// 叠加 viewport 可见性（滑出窗口的页签 set_active(false) 挡住误点）。
		// job_allowed 规则不变：i>=FIFTH 常亮，或 i<=level。
		refresh_tab_layout();

		LOG(LOG_INFO, "UISkillBook: change_job jobid=" << id
			<< " level=" << level << " V/VI tab forced active");

		change_tab(level - Job::Level::BEGINNER);
	}

	void UISkillBook::change_sp()
	{
		Job::Level joblevel = joblevel_by_tab(tab);
		uint16_t level = stats.get_stat(MapleStat::Id::LEVEL);

		if (Job::has_sp_table(job.get_id()))
		{
			// Evan/龙神：2001 初心技能走槽 0（s9 getSkillBook(2001)=0），
			// 点数来自服务端 SP 表，不用冒险家新手的等级推算。
			beginner_sp = stats.get_sp_slot(0);
			sp = beginner_sp;
			splabel.change_text(std::to_string(beginner_sp));
		}
		else if (joblevel == Job::Level::BEGINNER)
		{
			int16_t remaining_beginner_sp = 0;

			if (level >= 7)
				remaining_beginner_sp = 6;
			else
				remaining_beginner_sp = level - 1;

			for (size_t i = 0; i < skills.size(); i++)
			{
				int32_t skillid = skills[i].get_id();

				if (skillid == SkillId::Id::THREE_SNAILS || skillid == SkillId::Id::HEAL || skillid == SkillId::Id::FEATHER)
					remaining_beginner_sp -= skills[i].get_level();
			}

			beginner_sp = remaining_beginner_sp;
			splabel.change_text(std::to_string(beginner_sp));
		}
		else
		{
			if (Job::has_sp_table(job.get_id()))
			{
				// 本页显示槽：优先取本页已学技能所属槽的点数和；若无技能则按 tab 层级
				// 对应的职业页（一/二/三/四转分别 2200/2211/2214/2217）取槽。
				int32_t shown = 0;
				bool found = false;
				for (auto& s : skills)
				{
					const int32_t slot = skill_sp_slot(s.get_id());
					if (slot > 0)
					{
						shown += stats.get_sp_slot(slot);
						found = true;
					}
				}
				if (!found)
				{
					uint16_t tier = 0;
					switch (joblevel)
					{
						case Job::Level::FIRST:  tier = 2200; break;
						case Job::Level::SECOND: tier = 2211; break;
						case Job::Level::THIRD:  tier = 2214; break;
						case Job::Level::FOURTH: tier = 2217; break;
						default: break;
					}
					shown = tier ? stats.get_sp_slot(skill_sp_slot(static_cast<int32_t>(tier) * 10000)) : 0;
				}
				sp = static_cast<int16_t>(shown);
			}
			else
			{
				sp = stats.get_stat(MapleStat::Id::SP);
			}
			splabel.change_text(std::to_string(sp));
		}

		change_offset(offset);
		set_skillpoint(false);
	}

	void UISkillBook::change_tab(uint16_t new_tab)
	{
		if (auto* b = find_btn(buttons, Buttons::BT_TAB0 + tab))
			b->set_state(Button::NORMAL);
		if (auto* b = find_btn(buttons, Buttons::BT_TAB0 + new_tab))
			b->set_state(Button::PRESSED);
		tab = new_tab;

		skills.clear();
		skillcount = 0;

		Job::Level joblevel = joblevel_by_tab(tab);
		uint16_t subid = job.get_subjob(joblevel);

		const JobData& data = JobData::get(subid);

		bookicon = data.get_icon();
		// 书名：默认沿用 String/Skill.img/<ns>/bookName，只有登记了证据的键才覆盖。
		// 覆盖原因是实测：本机 String 包 000/bookName = 「冒险家的技术」（6 字），
		// 而原生客户端同一帧烘焙/渲染的是「冒险家技能」（5 字，见技能展开宏指令.png
		// 的书封暗栏）。两边都是 String 包文本，只是版本措辞不同 —— 属于「有证据
		// 的那几个才改」，其余职业没核对过，继续走数据，不凭空编职业名。
		// 2026-12-01：5/6转 subid=0，旧逻辑走 skill.bookname.000=「冒险家技能」，
		// 但 V/HEXA 已非新手职业书——改用页签专属书名，避免显示成「冒险家技能」。
		if (joblevel == Job::Level::FIFTH)
			booktext.change_text(Locale::text("skill.bookname.v"));
		else if (joblevel == Job::Level::SIXTH)
			booktext.change_text(Locale::text("skill.bookname.hexa"));
		else
			booktext.change_text(Locale::text_or(
				"skill.bookname." + string_format::extend_id(subid, 3),
				data.get_name()
			));

		// 2026-12-01（5/6转tab内容错根因修复）：
		// get_subjob(FIFTH/SIXTH) 在 Job.cpp:123-145 的 switch 中没有对应 case，
		// 落到 :144 `return 0` ⇒ 这里 subid=0 ⇒ JobData::get(000.img) 是「家族初心者」
		// 技能数据。旧逻辑无条件遍历 data.get_skills()，把「精灵的祝福/蜗牛投掷术/
		// 团队治疗/疾风步」等 0 转新手技能塞进 5/6 转页签（用户图3/图4实测）。
		// 真值来源：5转=V技能(4xxxxxxx)、6转=HEXA(尾号1500)，都不在职业 img 里，
		// 只能从 skillbook 已学 map 动态发现（collect_vskills/collect_hexaskills）。
		// 因此 5/6转页签【跳过】data.get_skills() 遍历，只显示 collect_* 的结果；
		// 若角色未学任何 5/6转技能 → skillcount 保持 0 → 空列表（不再混入新手技能）。
		// 前 4 转（BEGINNER..FOURTH）subid 正常，data.get_skills() 逻辑一行不动，零回归。
		const bool extra_tab = (joblevel == Job::Level::FIFTH || joblevel == Job::Level::SIXTH);

		if (!extra_tab)
		{
			for (int32_t skill_id : data.get_skills())
			{
				int32_t level = skillbook.get_level(skill_id);
				int32_t masterlevel = skillbook.get_masterlevel(skill_id);

				bool invisible = SkillData::get(skill_id).is_invisible();

				// 轮回碑石技能（各职业线尾号 1021）：装备授予后才显示。
				// 该技能由服务端按装备状态动态授予/回收，协议不写 masterlevel（job%10!=2），
				// 客户端 masterlevel 恒 0，旧过滤 `invisible && masterlevel==0` 会让它永久隐藏。
				// 特例：仅在已学 level>0 时显示；未装备（level=0）保持隐藏，消除空白技能格。
				const bool reincarn = (skill_id % 10000 == 1021);
				if (reincarn)
				{
					if (level <= 0)
						continue;
				}
				else if (invisible && masterlevel == 0)
					continue;

				skills.emplace_back(skill_id, level, classic);
				skillcount++;
			}

			// 龙神/双刀：把本页对应家族的其它号段也并入（含真正的转职技能
			// 2211/2214/2217 与双刀 431/432），按 id 去重，避免主 subid
			// 指向空壳号段时整页空白。其它职业 family_extra_subjobs 返回空。
			std::vector<uint16_t> extra_subjobs;
			family_extra_subjobs(job.get_id(), joblevel, subid, extra_subjobs);
			for (uint16_t sub : extra_subjobs)
			{
				for (int32_t skill_id : JobData::get(sub).get_skills())
				{
					bool dup = false;
					for (auto& s : skills) if (s.get_id() == skill_id) { dup = true; break; }
					if (dup)
						continue;
					int32_t level = skillbook.get_level(skill_id);
					int32_t masterlevel = skillbook.get_masterlevel(skill_id);
					bool invisible = SkillData::get(skill_id).is_invisible();
					const bool reincarn = (skill_id % 10000 == 1021);
					if (reincarn)
					{
						if (level <= 0)
							continue;
					}
					else if (invisible && masterlevel == 0)
						continue;
					skills.emplace_back(skill_id, level, classic);
					skillcount++;
				}
			}

			// 2026-12-12：轮回技能（尾号1021）只挂在 000.img（冒险家/新手页 tab=0），
			// 而 tab=0 在技能窗 7 页签视窗里极易被滚出/不易点到，玩家在默认职业页
			// （tab=1..4，如黑骑士 subid=132）永远看不到它 → 反馈"装备了没技能"。
			// 修法：无论当前职业页，只要 skillbook 里轮回技能 level>0，就固定追加到
			// 本页列表（用服务端实际授予的 id，从 4 条线里找 level>0 的那条），去重。
			for (int rid : {1021, 10001021, 20001021, 20011021})
			{
				if (skillbook.get_level(rid) > 0)
				{
					bool dup = false;
					for (auto& s : skills) if (s.get_id() == rid) { dup = true; break; }
					if (!dup)
					{
						skills.emplace_back(rid, skillbook.get_level(rid), classic);
						skillcount++;
					}
					break;
				}
			}
		}

		// 2026-11-30：V技能(4xxxxxxx)/6转HEXA技能(尾号1500)不在职业img里，
		// 分别由 V(FIFTH)/VI(SIXTH) 页签显示已学技能（从 skillbook 已学map动态发现）。
		if (extra_tab)
		{
			const std::vector<int32_t> extra = (joblevel == Job::Level::FIFTH)
				? skillbook.collect_vskills() : skillbook.collect_hexaskills();
			for (int32_t skill_id : extra)
			{
				int32_t level = skillbook.get_level(skill_id);
				int32_t masterlevel = skillbook.get_masterlevel(skill_id);
				bool invisible = SkillData::get(skill_id).is_invisible();
				if (invisible && masterlevel == 0)
					continue;
				skills.emplace_back(skill_id, level, classic);
				skillcount++;
			}

			// 上线日志：核对 5/6转页签实际收录的技能数，配真机截图验收。
			LOG(LOG_INFO, "UISkillBook: extra tab=" << tab
				<< " joblevel=" << joblevel << " skills=" << skillcount);
		}

		slider.setrows(visible_rows(), skillcount);
		change_offset(0);
		change_sp();
		// 2026-12-01：切页后同步 tab 按钮位置/可见性（例如从 V/VI 滚回时复位）。
		// 注意：内容段（:1089-1135 的 JobData + collect_vskills/collect_hexaskills）一行未动。
		refresh_tab_layout();
	}

	int16_t UISkillBook::visible_rows() const
	{
		return classic ? CLASSIC_ROWS : ROWS;
	}

	size_t UISkillBook::skill_index(int16_t row) const
	{
		// 现代双列：offset 以「行对」为单位，可见第 row 个槽位对应 2*offset + row。
		// 经典单列：一行一个技能，直接 offset + row。
		return classic
			? static_cast<size_t>(offset + row)
			: static_cast<size_t>(2 * offset + row);
	}

	Point<int16_t> UISkillBook::skill_cell(int16_t row) const
	{
		// 行底（窗口相对）。经典单列每行推进 ROW_HEIGHT；现代双列先填满一行两列
		// 再往下走 ⇒ 第 row 个槽落在 (row%2, row/2)。这是版式的唯一定义处：
		// draw 拿它画格底/图标/书名，命中和抓取从 Icon 的本格回推，不再各算一套。
		if (classic)
			return CLASSIC_SKILL_OFFSET + Point<int16_t>(0, static_cast<int16_t>(ROW_HEIGHT * row));

		const int16_t col = static_cast<int16_t>(row % 2);
		const int16_t line = static_cast<int16_t>(row / 2);

		return SKILL_OFFSET + Point<int16_t>(
			static_cast<int16_t>(-1 + ROW_WIDTH * col),
			static_cast<int16_t>(ROW_HEIGHT * line));
	}

	void UISkillBook::change_offset(uint16_t new_offset)
	{
		offset = new_offset;

		for (int16_t i = 0; i < visible_rows(); i++)
		{
			uint16_t index = Buttons::BT_SPUP0 + i;
			size_t row = skill_index(i);
			auto* btn = find_btn(buttons, index);

			if (!btn)
				continue;

			btn->set_active(row < skillcount);

			if (row < skills.size())
			{
				int32_t skill_id = skills[row].get_id();
				bool canraise = can_raise(skill_id);
				btn->set_state(canraise ? Button::State::NORMAL : Button::State::DISABLED);
			}
		}
	}

	void UISkillBook::show_skill(int32_t id)
	{
		int32_t skill_id = id;
		int32_t level = skillbook.get_level(id);
		int32_t masterlevel = skillbook.get_masterlevel(id);
		int64_t expiration = skillbook.get_expiration(id);

		UI::get().show_skill(Tooltip::Parent::SKILLBOOK, skill_id, level, masterlevel, expiration);
	}

	void UISkillBook::clear_tooltip()
	{
		UI::get().clear_tooltip(Tooltip::Parent::SKILLBOOK);
	}

	int32_t UISkillBook::skill_sp_slot(int32_t skill_id) const
	{
		// 对齐 s9 GameConstants.getSkillBook(job):2210..2218→1..9，其余→0。
		const int32_t prefix = skill_id / 10000;
		return (prefix >= 2210 && prefix <= 2218) ? (prefix - 2209) : 0;
	}

	int32_t UISkillBook::current_sp_for_skill(int32_t skill_id) const
	{
		if (Job::has_sp_table(job.get_id()))
			return stats.get_sp_slot(skill_sp_slot(skill_id));
		return sp;
	}

	bool UISkillBook::can_raise(int32_t skill_id) const
	{
		Job::Level joblevel = joblevel_by_tab(tab);

		// Evan/龙神按该技能所属职业页的 SP 槽判定（含 2001 初心槽 0）；其余职业沿用单槽 sp。
		if (Job::has_sp_table(job.get_id()))
		{
			if (current_sp_for_skill(skill_id) <= 0)
				return false;
		}
		else if (joblevel == Job::Level::BEGINNER && beginner_sp <= 0)
			return false;
		else if (sp <= 0)
			return false;

		int32_t level = skillbook.get_level(skill_id);
		int32_t masterlevel = skillbook.get_masterlevel(skill_id);

		if (masterlevel == 0)
			masterlevel = SkillData::get(skill_id).get_masterlevel();

		if (level >= masterlevel)
			return false;

		switch (skill_id)
		{
		case SkillId::Id::ANGEL_BLESSING:
			return false;
		default:
			return check_required(skill_id);
		}
	}

	void UISkillBook::send_spup(uint16_t row)
	{
		if (row >= skills.size())
			return;

		int32_t id = skills[row].get_id();

		// 升级确认面板资源 UIWindow.img/Skill/skillPoint 在本包 WZ 中缺失
		// （nx_inspect 实测 NOT FOUND），于是 BT_OKAY 等钮从未创建、
		// set_skillpoint(true) 恒为 false，点「+」毫无反应（用户报「升级技能按键没反应」）。
		// 资源缺失时直接扣点发包，保证技能仍能升级；资源齐全时仍走原生确认面板。
		// L3 + L2：资源缺失直接扣点时，先做 SP 前置校验与 500ms 本地节流（不动 wire）。
		if (!find_btn(buttons, Buttons::BT_OKAY))
		{
			if (!can_raise(id))
				return;

			// L2：083 CanSendExclRequest(500,0)。
			auto now = std::chrono::steady_clock::now();
			if (last_sp_send.time_since_epoch().count() == 0 ||
				std::chrono::duration_cast<std::chrono::milliseconds>(now - last_sp_send).count() >= 500)
			{
				last_sp_send = now;
				SpendSpPacket(id).dispatch();
			}
			return;
		}

		if (sp_enabled && id == sp_id)
		{
			set_skillpoint(false);
			return;
		}

		// L3：打开确认板前拦截。已打开时再点同一「+」仍可收起（上面的分支）。
		if (!can_raise(id))
			return;

		int32_t level = skills[row].get_level();
		int32_t used = 1;

		const SkillData& skillData = SkillData::get(id);
		std::string name = skillData.get_name();
		int16_t cur_sp = std::stoi(splabel.get_text());

		sp_before_text = std::to_string(level);
		sp_after_text = std::to_string(level + used);
		sp_used.change_text(std::to_string(used));
		sp_remaining.change_text(std::to_string(cur_sp - used));
		sp_name.change_text(name);
		sp_skill = skills[row].get_icon()->get_texture();
		sp_id = id;
		sp_masterlevel = skillData.get_masterlevel();

		if (sp_masterlevel == 1)
		{
			if (auto* b = find_btn(buttons, Buttons::BT_SPDOWN)) b->set_state(Button::State::DISABLED);
			if (auto* b = find_btn(buttons, Buttons::BT_SPMAX)) b->set_state(Button::State::DISABLED);
			if (auto* b = find_btn(buttons, Buttons::BT_SPUP)) b->set_state(Button::State::DISABLED);
		}
		else
		{
			if (auto* b = find_btn(buttons, Buttons::BT_SPDOWN)) b->set_state(Button::State::DISABLED);
			if (auto* b = find_btn(buttons, Buttons::BT_SPMAX)) b->set_state(Button::State::NORMAL);
			if (auto* b = find_btn(buttons, Buttons::BT_SPUP)) b->set_state(Button::State::NORMAL);
		}

		if (!sp_enabled)
			set_skillpoint(true);
	}

	void UISkillBook::update()
	{
		UIElement::update();
		update_sp_hold();
		if (has_evan_panel)
		{
			evan_dragon.update();
			evan_egg.update();
		}
	}

	void UISkillBook::update_sp_hold()
	{
		// 三道门：记过按下 row + 物理主键仍按住 + 无确认面板（资源缺失客户端）。
		// 任一不满足即清状态 —— 松手时 primary_down=false，motion 不影响。
		if (sp_hold_row < 0 || sp_enabled || !UI::get().is_primary_down())
		{
			sp_hold_row = -1;
			sp_hold_start = {};
			return;
		}

		auto now = std::chrono::steady_clock::now();
		if (sp_hold_start.time_since_epoch().count() == 0)
			sp_hold_start = now;

		// 2s 延迟：短按仍只升一级（原生单击），到点才开始连发。
		if (std::chrono::duration_cast<std::chrono::milliseconds>(now - sp_hold_start).count() < 2000)
			return;

		uint16_t row = static_cast<uint16_t>(sp_hold_row);
		if (row >= skills.size())
			return;

		int32_t skill_id = skills[row].get_id();

		// 数据安全①：每发前实时 can_raise —— sp/beginner_sp 来自 stats（回包刷新），
		// 等级/上限来自 skillbook，前置来自 check_required；点数不足/满级立即停。
		if (!can_raise(skill_id))
			return;

		// 数据安全②：长按走独立 70ms 节流（last_sp_hold_send），与单击 500ms 分开。
		// 服务端 DistributeSPHandler 无额外冷却；每帧仍经 can_raise 实时校验。
		if (last_sp_hold_send.time_since_epoch().count() != 0 &&
			std::chrono::duration_cast<std::chrono::milliseconds>(now - last_sp_hold_send).count() < 70)
			return;

		last_sp_hold_send = now;

		// 数据安全③：客户端只发 skill id，不自改点数（无 sp--/splabel 自减）；
		// 服务端权威扣点，点数耗尽时多余的包由服务端拒绝。
		SpendSpPacket(skill_id).dispatch();
	}

	void UISkillBook::spend_sp(int32_t skill_id)
	{
		// L3：SP 前置校验（与 send_spup 同源门控）。
		if (!can_raise(skill_id))
			return;
		// L2：500ms 本地节流。
		auto now = std::chrono::steady_clock::now();
		if (last_sp_send.time_since_epoch().count() != 0 &&
			std::chrono::duration_cast<std::chrono::milliseconds>(now - last_sp_send).count() < 500)
			return;
		last_sp_send = now;
		SpendSpPacket(skill_id).dispatch();

		UI::get().disable();
	}

// ---------------------------------------------------------------------------
// 2026-12-01 tab 条左右滑动 viewport —— 单一真相源
// ---------------------------------------------------------------------------
int16_t UISkillBook::visible_tab_slots() const
{
	// 经典窗 175 宽物理只放 5 个 34px 底板（槽 0..4 中心 20/54/88/122/156）；
	// 现代窗 379 宽，7 个全放得下，offset 恒 0 → 原布局零回归。
	return classic ? TAB_VISIBLE_SLOTS : 7;
}

int16_t UISkillBook::tab_slot(uint16_t tabid) const
{
	// 相对 viewport 的槽号：tabid - tab_scroll_offset。
	return static_cast<int16_t>(tabid) - tab_scroll_offset;
}

int16_t UISkillBook::tab_slot_center(uint16_t tabid) const
{
	// 与 TAB_SLOT0_CENTER=20 同源，减掉滚动量 → 绘制/命中同坐标。
	return static_cast<int16_t>(TAB_SLOT0_CENTER + TAB_PLATE_PITCH * tab_slot(tabid));
}

bool UISkillBook::tab_visible(uint16_t tabid) const
{
	if (tabid > static_cast<uint16_t>(Job::Level::SIXTH))
		return false;
	int16_t slot = tab_slot(tabid);
	return slot >= 0 && slot < visible_tab_slots();
}

void UISkillBook::refresh_tab_layout()
{
	// 经典窗：每颗 tab 按钮平移到 tab_base_pos - pitch*offset；
	// 未在职业可达层（change_job 已 set_active）或滑出 viewport 的页签一并 set_active(false)，
	// 让 UIElement::send_cursor:418 的 is_active 门控彻底挡住误点。
	// 现代窗 offset 恒 0 → 位置与可见性都不变（零回归）。
	Job::Level level = job.get_level();

	for (uint16_t tabid = 0; tabid <= static_cast<uint16_t>(Job::Level::SIXTH); ++tabid)
	{
		auto* b = find_btn(buttons, static_cast<uint16_t>(Buttons::BT_TAB0 + tabid));
		if (!b)
			continue;

		int16_t shift = static_cast<int16_t>(TAB_PLATE_PITCH * tab_scroll_offset);
		b->set_position(tab_base_pos[tabid] - Point<int16_t>(shift, 0));

		bool job_allowed = tabid >= static_cast<uint16_t>(Job::Level::FIFTH) ||
			tabid <= static_cast<uint16_t>(level);
		b->set_active(job_allowed && tab_visible(tabid));

		// 选中页被滑出后清 PRESSED，避免高亮留在 viewport 外的旧位置。
		if (tabid != tab && b->get_state() == Button::State::PRESSED)
			b->set_state(Button::State::NORMAL);
	}
}

void UISkillBook::ensure_tab_visible(uint16_t tabid)
{
	// TAB 键循环切到 V/VI 时，把 viewport 滚到能看见该页的区间。
	// 经典窗 5 槽：offset ∈ [0,2]；已可见则不动（鼠标点可见页零扰动）。
	if (tab_visible(tabid))
		return;

	int16_t slot = tab_slot(tabid);
	if (slot < 0)
		tab_scroll_offset = static_cast<int16_t>(tabid);
	else if (slot >= visible_tab_slots())
		tab_scroll_offset = static_cast<int16_t>(tabid) - visible_tab_slots() + 1;

	// clamp 到经典窗上限（现代窗 visible_tab_slots=7 时 tab_visible 恒 true，不会进这里）。
	if (tab_scroll_offset < 0)
		tab_scroll_offset = 0;
	if (tab_scroll_offset > TAB_MAX_OFFSET)
		tab_scroll_offset = TAB_MAX_OFFSET;

	refresh_tab_layout();
}

	Job::Level UISkillBook::joblevel_by_tab(uint16_t t) const
	{
		switch (t)
		{
		case 1:
			return Job::Level::FIRST;
		case 2:
			return Job::Level::SECOND;
		case 3:
			return Job::Level::THIRD;
		case 4:
			return Job::Level::FOURTH;
		case 5:
			return Job::Level::FIFTH;    // 2026-11-30 V 转技能页签
		case 6:
			return Job::Level::SIXTH;    // 2026-11-30 VI 转技能页签
		default:
			return Job::Level::BEGINNER;
		}
	}

	const UISkillBook::SkillDisplayMeta* UISkillBook::skill_by_position(Point<int16_t> cursorpos) const
	{
		// cursorpos = 绝对（屏幕）坐标。命中 = draw 的逆：逐行问 Icon 自己的本格，
		// 不再另算一套 (y-base)/ROW_HEIGHT 除法 —— 那套把 40 的行距整段都算成一行
		// （格高只有 32），和 send_cursor 用的 32 格不同源，双击会多认 8px 的空档。
		const int16_t rows = visible_rows();

		for (int16_t row = 0; row < rows; row++)
		{
			size_t index = skill_index(row);

			if (index >= skills.size())
				break;

			if (StatefulIcon* icon = skills[index].get_icon())
				if (icon->contains(position, cursorpos))
					return &skills[index];
		}

		return nullptr;
	}

	void UISkillBook::close()
	{
		clear_tooltip();
		// 组合栏（UISkillMacroEx）是独立窗：技能窗关闭（X / ESC / K 再按）时
		// 必须一起收掉，否则留下「技能窗关了组合栏还在」的孤儿窗（item12）。
		if (auto mex = UI::get().get_element<UISkillMacroEx>())
			mex->deactivate();
		deactivate();
	}

	bool UISkillBook::check_required(int32_t id) const
	{
		std::unordered_map<int32_t, int32_t> required = skillbook.collect_required(id);

		if (required.size() <= 0)
			required = SkillData::get(id).get_reqskills();

		for (auto reqskill : required)
		{
			int32_t reqskill_level = skillbook.get_level(reqskill.first);
			int32_t req_level = reqskill.second;

			if (reqskill_level < req_level)
				return false;
		}

		return true;
	}

	void UISkillBook::refresh_macros()
	{
		const auto& macros = SkillMacros::get();
		for (size_t i = 0; i < macro_labels.size(); i++)
		{
			const auto& slot = macros.get_slot(i);
			std::string label = slot.name.empty()
				? ("#" + std::to_string(i + 1))
				: slot.name;
			if (slot.skill1 || slot.skill2 || slot.skill3) {
				label += " [";
				if (slot.skill1) label += std::to_string(slot.skill1);
				if (slot.skill2) label += "," + std::to_string(slot.skill2);
				if (slot.skill3) label += "," + std::to_string(slot.skill3);
				label += "]";
			}
			macro_labels[i].change_text(label);
		}
	}

	void UISkillBook::set_macro(bool enabled)
	{
		macro_enabled = enabled;

		// 技能窗宽度保持原 bg；组合栏是独立窗，不再把 SkillMacro 底板拼进本窗。
		if (!sp_enabled)
			dimension = bg_dimensions;

		if (auto* b = find_btn(buttons, Buttons::BT_MACRO_OK))
			b->set_active(false);

		// 组合栏是独立窗（UISkillMacroEx），只靠 macro_enabled 收不掉：以前「宏指令」
		// 再点一次 / 按「确定」后技能窗缩回原宽，组合栏却留在原地 —— 就是用户报的
		// 「展开后收缩不了」。收起必须显式 deactivate，两条关闭路径（toggle-off 与
		// BT_MACRO_OK）都经过这里，所以放在 set_macro 里而不是调用点。
		if (!macro_enabled)
		{
			auto mex = UI::get().get_element<UISkillMacroEx>();

			if (mex)
				mex->deactivate();
		}

		if (macro_enabled && sp_enabled)
			set_skillpoint(false);
	}

	bool UISkillBook::send_icon(const Icon& icon, Point<int16_t> cursor_position)
	{
		int32_t sid = icon.get_skill_id();
		if (sid <= 0)
			return true;

		// 组合栏开着就优先交给它判定（命中格才写入，不受 macro_enabled 门槛）
		// 静默吞图标：两窗重叠 3px 时 get_front 可能命中技能窗，这条转发是双保险。
		if (auto mex = UI::get().get_element<UISkillMacroEx>())
		{
			if (mex->is_active() && mex->drop_skill(sid, cursor_position))
			{
				LOG(LOG_DEBUG, "UISkillBook: macro drop skill=" << sid);
				return true;
			}
		}

		// 旧兜底 SkillMacros::assign_skill(sid) 是「全局找第一个空格」顺序填格，
		// 与 drop_skill 的「选中行第一个空格」合起来正是「先填满上面才能放下一行」。
		// Angel 没有这条路径（GetIndexByPos → Map(idx,col,skill)），彻底删除；
		// 拖到组合栏格以外不产生任何宏写入，图标按两击模型正常收起。
		return true;
	}

	void UISkillBook::set_skillpoint(bool enabled)
	{
		sp_enabled = enabled && find_btn(buttons, Buttons::BT_OKAY) != nullptr;

		if (sp_enabled)
			dimension = bg_dimensions + Point<int16_t>(sp_backgrnd.get_dimensions().x(), 0);
		else if (!macro_enabled)
			dimension = bg_dimensions;

		if (auto* b = find_btn(buttons, Buttons::BT_CANCLE)) b->set_active(sp_enabled);
		if (auto* b = find_btn(buttons, Buttons::BT_OKAY)) b->set_active(sp_enabled);
		if (auto* b = find_btn(buttons, Buttons::BT_SPDOWN)) b->set_active(sp_enabled);
		if (auto* b = find_btn(buttons, Buttons::BT_SPMAX)) b->set_active(sp_enabled);
		if (auto* b = find_btn(buttons, Buttons::BT_SPUP)) b->set_active(sp_enabled);

		if (sp_enabled && macro_enabled)
			set_macro(false);
	}

	bool UISkillBook::is_skillpoint_enabled()
	{
		return sp_enabled;
	}
}
