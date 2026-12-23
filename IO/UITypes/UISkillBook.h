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

#include "../Components/Charset.h"
#include "../Components/Slider.h"
#include "../Components/StatefulIcon.h"

#include "../../Character/CharStats.h"
#include "../../Character/SkillBook.h"
#include "../../Graphics/Animation.h"
#include "../../Graphics/Text.h"

#include <array>

#include <chrono>

namespace ms
{
	class UISkillBook : public UIDragElement<PosSKILL>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::SKILLBOOK;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UISkillBook(const CharStats& stats, const SkillBook& skillbook);

		void draw(float alpha) const override;
		bool send_icon(const Icon& icon, Point<int16_t> cursor_position) override;
		void update() override;

		void toggle_active() override;
		void doubleclick(Point<int16_t> cursorpos) override;
		void remove_cursor() override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		void send_scroll(double yoffset) override;

		UIElement::Type get_type() const override;

		void update_stat(MapleStat::Id stat, int16_t value);
		void update_skills(int32_t skill_id);
		bool is_skillpoint_enabled();
		void refresh_macros();
		int32_t get_selected_skill_id() const { return selected_skill_id; }

	protected:
		Button::State button_pressed(uint16_t id) override;

	private:
		class SkillIcon : public StatefulIcon::Type
		{
		public:
			SkillIcon(int32_t skill_id);

			void drop_on_stage() const override {}
			void drop_on_equips(EquipSlot::Id) const override {}
			bool drop_on_items(InventoryType::Id, EquipSlot::Id, int16_t, bool) const override { return true; }
			void drop_on_bindings(Point<int16_t> cursorposition, bool remove) const override;
			void set_count(int16_t) override {}
			void set_state(StatefulIcon::State) override {}
			Icon::IconType get_type() override;
			int32_t get_skill_id() const override { return skill_id; }

		private:
			int32_t skill_id;
		};

		class SkillDisplayMeta
		{
		public:
			// classic：v83 经典窗用纯黑技能名（原生截图逐像素实测），
			//         现代窗沿用上游的 EMPEROR 灰。
			SkillDisplayMeta(int32_t id, int32_t level, bool classic);

			// parent = 窗口 position；cell = 本格格底（窗口相对，来自 skill_cell()）。
			// 图标本格、书名、等级都由这一格推出来 ⇒ 画在哪和点哪算是同一份数。
			void draw(Point<int16_t> parent, Point<int16_t> cell) const;

			int32_t get_id() const;
			int32_t get_level() const;
			StatefulIcon* get_icon() const;

		private:
			int32_t id;
			int32_t level;
			std::unique_ptr<StatefulIcon> icon;
			Text name_text;
			Text level_text;
		};

		void change_job(uint16_t id);
		void change_sp();
		void change_tab(uint16_t new_tab);
		void change_offset(uint16_t new_offset);
		// 「+」钮按下态收尾：UIElement 状态机不会自己把 PRESSED 清回 NORMAL。
		void clear_spup_pressed();

		// 当前布局下窗口内实际可见的行数（经典单列 4 行 / 现代双列 12 行）。
		int16_t visible_rows() const;
		// 可见第 row 行对应的 skills 下标（现代双列 offset 以「行对」为单位）。
		size_t skill_index(int16_t row) const;
		// 可见第 row 行的格底（窗口相对）。经典单列每行推进 ROW_HEIGHT；
		// 现代双列按 (row%2, row/2) 排布。绘制、命中、拖拽三处都只认这一把尺。
		Point<int16_t> skill_cell(int16_t row) const;

		void show_skill(int32_t skill_id);
		void clear_tooltip();

		bool can_raise(int32_t skill_id) const;
		// 该技能消耗哪个 SP 池：对齐 s9 GameConstants.getSkillBook(skill/10000)。
		// Evan 221x→对应槽(1..9)，其余→0（普通单槽）；非 Evan 恒走 stats[SP]。
		int32_t skill_sp_slot(int32_t skill_id) const;
		int32_t current_sp_for_skill(int32_t skill_id) const;
		void send_spup(uint16_t row);
		void spend_sp(int32_t skill_id);
		// 「+」长按 2s 后连升：按下帧记录 row/时刻，per-frame 只认物理按住态，
		// 每发复用 can_raise + last_sp_send(500ms) 门控，点数不足立即停。
		void update_sp_hold();

		Job::Level joblevel_by_tab(uint16_t tab) const;
		// 龙神专属龙/蛋层：据 MapleStoryT(IDB 13340) CUISkillEx::OnCreate @0x15e4510 复刻。
		void load_evan_panel();
		void draw_evan_panel(float alpha) const;
		const UISkillBook::SkillDisplayMeta* skill_by_position(Point<int16_t> cursorpos) const;

		// 2026-12-01 tab 条左右滑动（修复 tab5/6 画在窗口外点不到 + 7 组页签放不下）：
		// 经典窗 175 宽物理只容 5 个 34px 页签（槽 0..4 中心 20/54/88/122/156），
		// 第 6 个中心 190 已越出右缘 → button_pressed 的 bounds 也在窗口外，
		// UIElement::send_cursor:418 的 is_active && bounds.contains 永远不成立。
		// 方案：5 槽可见 viewport + tab_scroll_offset ∈ [0,2]（7-5=2），
		// 绘制/命中/点击统一走相对坐标；现代窗 bg 379 宽本就放得下 7 个，
		// visible_tab_slots() 返回 7、offset 恒 0 → 原布局零回归。
		int16_t visible_tab_slots() const;
		// 页签在窗口内的槽位（tabid - offset）；不可见页返回 <0 或 >=5。
		int16_t tab_slot(uint16_t tabid) const;
		// slot 中心 x = 20 + 34*(tabid-offset)，与 TAB_SLOT0_CENTER 同源。
		int16_t tab_slot_center(uint16_t tabid) const;
		bool tab_visible(uint16_t tabid) const;
		// 统一刷新 7 颗 tab 按钮：位置 = 基准位 - pitch*offset；可见性 = 职业可达 && 在 viewport 内。
		// load / change_job / change_tab / send_scroll 都只调它，单一真相源。
		void refresh_tab_layout();
		// 切页后把目标页滚进 viewport（TAB 键切到 V/VI 时自动滚动；鼠标点可见页时不动）。
		void ensure_tab_visible(uint16_t tabid);

		void close();
		bool check_required(int32_t id) const;

		void set_macro(bool enabled);
		void set_skillpoint(bool enabled);

		enum Buttons : uint16_t
		{
			BT_CLOSE,
			BT_HYPER,
			BT_GUILDSKILL,
			BT_RIDE,
			BT_MACRO,
			BT_MACRO_OK,
			BT_CANCLE,
			BT_OKAY,
			BT_SPDOWN,
			BT_SPMAX,
			BT_SPUP,
			BT_TAB0,
			BT_TAB1,
			BT_TAB2,
			BT_TAB3,
			BT_TAB4,
			BT_TAB5,   // 2026-11-30 V 转（5转）
			BT_TAB6,   // 2026-11-30 VI 转（6转）
			BT_SPUP0,
			BT_SPUP1,
			BT_SPUP2,
			BT_SPUP3,
			BT_SPUP4,
			BT_SPUP5,
			BT_SPUP6,
			BT_SPUP7,
			BT_SPUP8,
			BT_SPUP9,
			BT_SPUP10,
			BT_SPUP11
		};

		static constexpr int16_t ROWS = 12;
		static constexpr int16_t ROW_HEIGHT = 40;
		static constexpr int16_t ROW_WIDTH = 143;
		static constexpr Point<int16_t> SKILL_OFFSET = Point<int16_t>(11, 93);
		// Wave3 2026-11-13：以 evidence/w9-skill/coords-r15.md 为准（skill1 模板匹配）。
		// 行底 Skill/skill1 @ 窗口 (7,99)，行距 40；SP「+」框绝对 (132,119)
		// ⇒ CLASSIC_SKILL+(125,20)=(132,119)。旧值 (10,87)+(130,20)=(140,107) 与
		// 注释里的 (132,119) 自相矛盾，会把四行列表整体上移 12px、右移 3px。
		static constexpr Point<int16_t> CLASSIC_SKILL_OFFSET = Point<int16_t>(7, 99);
		static constexpr int16_t CLASSIC_ROWS = 4;
		static constexpr Point<int16_t> CLASSIC_SPUP_OFFSET = Point<int16_t>(125, 20);
		// ---- 坐标口径（Wave3：backgrnd 无 Sprite 偏移，Q == 帧坐标）--------------
		// oracle = 技能展开宏指令.png；Skill/backgrnd 模板匹配 best=(0,0)。
		// ----------------------------------------------------------------------
		// 底板 = Item/New/Tab0|Tab1（34x19）：帧外框 x3..36 / y23..41 ⇒ 左上 (3,23)。
		static constexpr Point<int16_t> TAB_PLATE_TOPLEFT = Point<int16_t>(3, 23);
		static constexpr int16_t TAB_PLATE_PITCH = 34;
		// 页码点居中：底板中心 x = 3+17 = 20。
		static constexpr int16_t TAB_SLOT0_CENTER = 20;
		static constexpr int16_t TAB_CENTER_Y = 34;
		// 2026-12-01 tab viewport：经典窗 175 宽只能放 5 槽 → 7 页需 offset 0..2。
		static constexpr int16_t TAB_VISIBLE_SLOTS = 5;
		static constexpr int16_t TAB_MAX_OFFSET = 2;
		// tab 条命中带（窗口相对 y=23..41 底板，上下放宽 2px 容错）。
		static constexpr int16_t TAB_STRIP_TOP = 21;
		static constexpr int16_t TAB_STRIP_BOTTOM = 43;
		// 书页图标：帧轮廓 x10..35 / y57..84 ⇒ 左上 (10,57)。
		static constexpr Point<int16_t> BOOK_TOPLEFT = Point<int16_t>(10, 57);
		// 书名墨迹中心 ≈ 帧 104.5；CENTER 绘制点即中心。
		static constexpr int16_t BOOK_TEXT_CENTER_X = 104;
		static constexpr int16_t BOOK_TEXT_INK_TOP = 68;
		// 宏指令钮：原 Q(121,265) 含 +1 假偏移 ⇒ 帧 (120,265)。
		static constexpr Point<int16_t> MACRO_BTN_TOPLEFT = Point<int16_t>(120, 265);
		// 滚动条：轨道贴列表区 y=99..258（与 CLASSIC_SKILL_OFFSET / 4×40 行同源）。
		static constexpr int16_t CLASSIC_SLIDER_X = 157;
		static constexpr int16_t CLASSIC_SLIDER_TOP = 99;
		static constexpr int16_t CLASSIC_SLIDER_BOTTOM = 258;
		static constexpr Point<int16_t> SKILL_META_OFFSET = Point<int16_t>(2, 2);
		static constexpr Point<int16_t> LINE_OFFSET = Point<int16_t>(0, 37);

		const CharStats& stats;
		const SkillBook& skillbook;

		Slider slider;
		Texture skille;
		Texture skilld;
		Texture skillb;
		Texture line;
		// 经典窗顶部 tab 底板由 TwoSpriteButton 自带（Tab1=粉=选中、Tab0=灰=未选），
		// 页码点图标 Skill/Tab/enabled|disabled{0-4} 只是叠在底板上的贴图，故这里
		// 存成两套 Texture，在 draw_buttons 之后按当前页选 en/dis 绘制。
		// 现代窗不画底板（无此件），页码点仍是可点按钮。
		std::array<Texture, 7> tab_glyph_en;
		std::array<Texture, 7> tab_glyph_dis;
		bool classic_tab_plate = false;
		Texture bookicon;
		Text booktext;
		Text splabel;

		Job job;
		int16_t sp;
		int16_t beginner_sp;

		// 龙神专属技能面板层（原生 CUISkillEx::OnCreate）：Dragon 按 job_level，egg 按任务。
		bool has_evan_panel = false;
		Animation evan_dragon;
		Animation evan_egg;

		uint16_t tab;
		uint16_t skillcount;
		uint16_t offset;
		// 2026-12-01 tab viewport 滚动位：0=页 0..4，1=页 1..5，2=页 2..6。
		// 经典窗上限 TAB_MAX_OFFSET=2（7 页 - 5 可见）；现代窗容得下全部 7 页，恒 0。
		int16_t tab_scroll_offset = 0;
		// load 时每颗 tab 按钮的基准（offset=0）窗口相对位置；refresh 只做 -pitch*offset 平移。
		std::array<Point<int16_t>, 7> tab_base_pos;

		std::vector<SkillDisplayMeta> skills;
		bool grabbing;
		int32_t selected_skill_id = 0;

		Point<int16_t> bg_dimensions;

		// v83 经典布局（Skill 无 main 子节点，backgrnd 175x289）：
		// 单列技能行 + tab 名绘于 tab 条 + 技能点行内显示 SP，
		// 坐标依据见 docs/features/beidou-v17-parity/notes/r05-ui-layout.md §3。
		bool classic = false;

		bool macro_enabled;
		Texture macro_backgrnd;
		Texture macro_backgrnd2;
		Texture macro_backgrnd3;
		std::array<Text, 5> macro_labels;

		bool sp_enabled;
		Texture sp_backgrnd;
		Texture sp_backgrnd2;
		Texture sp_backgrnd3;
		Charset sp_before;
		Charset sp_after;
		std::string sp_before_text;
		std::string sp_after_text;
		Text sp_used;
		Text sp_remaining;
		Text sp_name;
		Texture sp_skill;
		int32_t sp_id;
		int32_t sp_masterlevel;

		// L2：083 OnSkillLevelUpButton 前 CanSendExclRequest(500,0) 等价本地节流（不动 wire）。
		std::chrono::steady_clock::time_point last_sp_send{};
		// 长按连发独立节流（≈70ms / 14 点每秒）：与单击 500ms 分开，互不抬速。
		std::chrono::steady_clock::time_point last_sp_hold_send{};
		// 「+」长按状态：按下帧记录 row/时刻；真松手或窗口移除时清零。
		int16_t sp_hold_row = -1;
		std::chrono::steady_clock::time_point sp_hold_start{};
	};
}