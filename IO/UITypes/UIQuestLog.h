////////////////////////////////////////////////////////////////////////////////
//	UIQuestLog
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"

#include "../Components/Slider.h"
#include "../Components/TwoSpriteButton.h"
#include "../Components/MapleButton.h"

#include "../../Character/QuestLog.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Color.h"
#include "../../Graphics/Geometry.h"
#include "../../Graphics/Texture.h"
#include "../../Template/Rectangle.h"
#include "../../Data/QuestData.h"

#include <memory>
#include <set>
#include <string>
#include <vector>

namespace ms
{
	class UIQuestLog : public UIDragElement<PosQUEST>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::QUESTLOG;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIQuestLog(const QuestLog& questlog);

		void draw(float inter) const override;
		void update() override;
		// 多分辨率：视口变化时按新屏幕居中重锚（保留原生 1x 尺寸与相对偏移）。
		void update_screen(int16_t new_width, int16_t new_height) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		void send_scroll(double yoffset) override;
		UIElement::Type get_type() const override;
		void refresh();

		int16_t get_selected_quest_id() const
		{
			return selected_id;
		}

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	public:
		void doubleclick(Point<int16_t> cursorpos) override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void remove_cursor() override;

	private:
		enum Buttons : uint16_t
		{
			TAB0,
			TAB1,
			TAB2,
			CLOSE,
			COLLAPSE,
			MARKNPC,
			DETAIL,
			GIVEUP,
			OK,
			NO,
			ALERT,
			COUNT
		};

		struct Row
		{
			bool header;
			std::string label;
			int16_t id;
			int32_t area;
		};

		void change_tab(uint16_t tabid);
		void on_list_scroll(bool upwards);
		void on_detail_scroll(bool upwards);
		void rebuild_list();
		void select_row(size_t index);
		void update_detail();
		int16_t row_index_at(Point<int16_t> local) const;
		const Texture* current_icon() const;
		void draw_gauge() const;
		// 连锁任务页码条：Gauge spot 刻度 + "连锁任务 ( n / m )"（IDA sub_83EA05 / 4497）。
		void draw_chain_page_gauge() const;
		bool has_chain_pages() const;
		std::string area_name(int32_t area) const;
		// 可读 NPC 名：String/Npc.img/<id>/name（本包已证存在，见 r07 §3）。
		// 原生 QuestInfo::sName / MedalQuestInfo::sName 都是可读串而非裸 id；
		// 取不到时返回空串，由调用方决定是否回退，绝不把裸 id 当名字显示。
		std::string npc_name(int32_t npcid) const;
		// 可读前置任务名：优先 QuestData::get_name()（QuestInfo.img/<id>/name），
		// 取不到时才降级为占位文案；与原生 sPrefix/sName 语义对齐。
		std::string quest_name_readable(int16_t questid) const;
		void set_collapsed(bool collapsed);
		void relayout_slots();
		void layout();
		void activate_buttons();
		int16_t visible_rows() const;
		int16_t detail_visible_rows() const;
		int16_t gauge_ratio() const;
		void update_sliders();
		// 命中区必须等于绘制区，否则右侧 241px 的点击会被窗口自己吞掉（见 cpp 注释）。
		void update_dimension();
		// 按区域分组追加行；处于收起状态的区域只保留分组标题行。
		void append_grouped(const std::vector<int16_t>& ids);
		void toggle_area(int32_t area);
		int16_t detail_content_height() const;
		// 正文总高折算成滚动格数（一格 = DETAIL_ROW_H），滚动条按格数而非段落数计。
		int16_t detail_total_notches() const;
		void load_npc_portrait(int16_t quest_id);
		// r10：找到 NPC 所在地图（Etc/NpcLocation.img/<npcid> 的子节点即 mapid），
		// 对齐 MinMS UIQuestLog.cpp:45-69 的 npc_location_maps()。
		static std::vector<int32_t> npc_location_maps(int32_t npcid);
		// r10：「寻找NPC位置」点击处理——反查地图 → 打开/复用 UIWorldMap 并定位首处 →
		// 弹 UIOk 列出所在地图。对齐 MinMS UIQuestLog.cpp:678-736 + UIWorldMap.cpp:458-474。
		void show_npc_locations(int32_t npcid);

		const QuestLog& questlog;

		uint16_t tab;
		int16_t selected_id;
		int16_t scroll;
		int16_t detail_scroll;

		bool collapsed;
		// true = 详细（QuestData 字段：等级/区域/NPC名/前置名，对齐 Angel QuestInfo 语义），
		// false = 简述（QuestInfo.img 分状态页 asSummary）。
		bool detail_mode;
		// 083 sub_884335 渐收动画：右板可见宽度按 30px/tick 逼近目标（展开=right_width，收起=0）。
		// 用水平 clip 裁右板贴图，不改 dimension/命中区（点击始终按完整面板）。
		int16_t detail_anim_w;
		int16_t detail_anim_target() const;

		Texture bg_left;
		Texture bg_right;
		Point<int16_t> bg_right_pos;
		int16_t left_width;
		int16_t right_width;

		std::unique_ptr<Texture> icon_avail;
		std::unique_ptr<Texture> icon_progress;
		std::unique_ptr<Texture> icon_complete;
		// 分组行的"书"标记 = Quest/icon4（原生实测的蓝色书本，非箭头）。
		std::unique_ptr<Texture> icon_header;

		// 分类条：Quest/Tab{i} 只是透明字图（选中=白字、未选=粉字），粉底/灰底与黑描边
		// 在原生里自绘（backgrnd 里没有这两块，参考截图实测粉 (238,102,136)、灰 (187,187,187)）。
		ColorBox tab_border[3];
		ColorBox tab_fill_active[3];
		ColorBox tab_fill_idle[3];
		ColorBox row_highlight;       // selected quest row (dark blue)
		ColorBox header_highlight;    // group header row (light blue)

		Texture gauge_frame;
		Texture gauge_bar;
		Texture gauge_spot;
		Point<int16_t> gauge_frame_origin;
		// 2026-12-09：连锁页码用小型 Gauge2(79x8)，与需求进度 Gauge(163x14) 分开；
		// 标签文字画在条左侧，不再叠在绿条上（用户截图红框样式问题）。
		Texture chain_frame;
		Texture chain_bar;
		Point<int16_t> chain_frame_origin;

		Text detail_title;
		std::vector<Text> detail_lines;
		// 右板顶部蓝横幅里 NPC 立绘（Npc.nx/<id>/stand/0），无 npc 时为空贴图。
		Texture npc_portrait;

		std::vector<Row> rows;
		// 被收起的区域 id 集合（不在集合里 = 展开）。原生分组标题可点，点击即折叠/展开该区域。
		std::set<int32_t> collapsed_areas;

		Texture notices[3];
		bool has_notice[3] = {};

		Slider slider;
		Slider detail_slider;
		Rectangle<int16_t> list_area;
		// 右板正文区（详情/简述共用的滚动范围）。
		Rectangle<int16_t> detail_area;
		int16_t row_height;
		int16_t tab_x[3];
		int16_t tab_w[3];
		int16_t tab_y;
		int16_t tab_height;

		// 按钮贴图左上角（窗口相对）与宽高；构造期先算好，再喂给 try_maple_btn。
		Point<int16_t> slot_tl[Buttons::COUNT];
		Point<int16_t> slot_dim[Buttons::COUNT];
		// 资源缺态守卫：measure() 量不到 normal/0 时置 false，layout() 跳过 place，
		// 避免按钮沿用默认 (0,0) 错位到窗口左上角（2026-12-09 深度分析缺口6）。
		bool slot_valid[Buttons::COUNT] = {};

		Point<int16_t> detail_title_pos;
		Point<int16_t> detail_desc_pos;
		Point<int16_t> notice_pos;
		Point<int16_t> gauge_pos;
	};
}
