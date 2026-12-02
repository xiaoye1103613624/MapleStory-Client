//////////////////////////////////////////////////////////////////////////////////
// UIColorPrism — 七彩棱镜染色窗（D1 中文包协议 0x11D / 0x184，2026-11-21）。
//
// 资源根：UI/UIWindow.img/ColoringPrism/{backgrnd 300x398, BtOff, BtClose,
// BtCancel, BtOK, enabled/prev0-2 + next0-2}（由父 agent 转 key 入库 live）。
// 布局：300x398；真按钮走 MapleButton（命中区从 dragarea 摘出，参照
// UIDamageRank.cpp:295-309）；3 条滑条 trackTone/Chroma/Bright 176x8 +
// thumb 22x14；预览区画玩家自身 look_preview 独立快照（脚点窗内 150,242）；
// 投放槽从装备栏拖入（校验：现金 + 品类 104/105/106/110/170 + 已穿戴 slot<0）。
// 页签（2026-11-30 UI-AUDIT 补齐）：enabled/prev0-2、next0-2 是 6 个 13x15
// canvas（带 z pivot），本端按 UIDamageRank.cpp:183-188 / UIItemInventory.cpp:92
// 同构范式当三态箭头纹理装载（normal=0 / mouseover=1 / pressed=2，逐帧动画），
// 驱动 6 页签 = 装备/特效/技能/发/眼/肤 的 prev/next 翻页（多目标切换）。
// 文案全部走 Locale（zh-CN/en-US）；窗口可拖拽、ESC 可关。
// 预览改色路径（TintCache 实时改色）沿用既有引擎，不改服务端、不 Sweep。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace ms
{
	class UIColorPrism : public UIDragElement<PosCOLORPRISM>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::COLORPRISM;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		/// 服务端 0x184 DYE_LIST/DYE_MERGE 解出的一条染色（指南 §3.3）。
		struct DyeEntry
		{
			int32_t item_id = 0;
			float hue = 0.0f;    // 度 [-180,180]
			float sat = 0.0f;    // [-1,1]
			float light = 0.0f;  // [-1,1]
		};

		UIColorPrism();

		// —— 收包入口（ColoringPrismHandler 调用）——
		/// OPEN：确保窗口构造并激活（已开则仅 makeactive）。
		static void ensure_open();
		/// DYE_LIST：替换本人染色表；若当前投放的目标在表内，同步滑条值。
		void apply_dye_list(const std::vector<DyeEntry>& entries);
		/// DYE_MERGE：他人染色，仅记录（他人实时预览降级，见报告）。
		void apply_dye_merge(int32_t char_id, const std::vector<DyeEntry>& entries);

		void draw(float inter) const override;
		void update() override;
		// 按钮命中优先于窗口拖拽（BtClose 在标题条内），其余交基类。
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursor) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		// 从装备栏拖入（校验已穿戴现金可染品类）。
		bool send_icon(const Icon& icon, Point<int16_t> cursor_position) override;
		Button::State button_pressed(uint16_t buttonid) override;
		UIElement::Type get_type() const override;

	private:
		enum Buttons : uint16_t
		{
			BtOff = 1000,      // 还原原型（发 CLEAR，不关窗）
			BtCancel = 1001,   // 取消（发 CLEAR 并关窗）
			BtOK = 1002,       // 确定（发 CONFIRM，弹提示并关窗）
			BtClose = 1003,    // 标题条关闭（不发包）
			BtPrevTab = 1004,  // enabled/prev0-2 上一页签（多目标翻页）
			BtNextTab = 1005,  // enabled/next0-2 下一页签（多目标翻页）
		};

		/// 6 页签（UI-AUDIT-2026-11-30：装备/特效/技能/发/眼/肤）。
		/// 与 TintStore key 空间一一对应：itemId / itemId+10M(fx) / skillId+30M /
		/// hair=1 / face=2 / skin=3（README.md:15 + 指南 §3.3）。
		enum DyeTab : uint8_t
		{
			TAB_EQUIP = 0,   // 装备本体（拖入已穿戴现金装）
			TAB_FX,          // 装备特效
			TAB_SKILL,       // 技能
			TAB_HAIR,        // 发
			TAB_FACE,        // 眼
			TAB_SKIN,        // 肤
			TAB_COUNT
		};

		// —— 窗口几何：对齐 live ColoringPrism/backgrnd 实测 301x406 ——
		// 旧值 300x398 比 live 背景少 1px 宽、少 8px 高，底部蓝带与右侧留白错位；
		// 改 301/406 与素材逐像素对齐（2026-12-01 坐标契约审计）。
		static constexpr int16_t WIN_W = 301;
		static constexpr int16_t WIN_H = 406;
		static constexpr int16_t TITLE_H = 22;              // 可拖动标题条高度
		static constexpr int16_t CLOSE_X = WIN_W - 21;  // 旧 280（按 WIN_W=300 距右20px），随窗口宽改为 281 保持契约
		static constexpr int16_t CLOSE_Y = 4;
		static constexpr int16_t CLOSE_SIZE = 12;

		// 投放槽（从装备栏拖入；图标 32x32）
		static constexpr int16_t WELL_X = 16;
		static constexpr int16_t WELL_Y = 30;
		static constexpr int16_t WELL_SIZE = 48;
		static constexpr int16_t ICON_SIZE = 32;

		// 预览区（角色脚点对齐指南窗内 (150, 242)，UI-AUDIT-2026-11-30）
		// 旧值 236 偏上 6px；指南 §258/:386 与用户实证脚点 (150,242) → 校正。
		static constexpr int16_t PREVIEW_L = 8;
		static constexpr int16_t PREVIEW_R = 292;
		static constexpr int16_t PREVIEW_T = 84;
		static constexpr int16_t PREVIEW_B = 250;
		static constexpr int16_t AVATAR_X = (PREVIEW_L + PREVIEW_R) / 2;  // 150
		static constexpr int16_t AVATAR_Y = 242;

		// 三条滑条：色相/彩度/明度（均 -100..100）
		static constexpr int16_t ROW_COUNT = 3;
		// 三条标签板顶边由 live backgrnd 实测（亮度突变）：275 / 307 / 339，板高约30。
		// 旧值 {263,299,331} 整体偏上（截图实证 thumb/轨浮在标签板上方），改为查表精确对齐；
		// thumb/轨在 .cpp:624/642 由 row_top(r)+(ROW_H-h)/2 派生，改此表即同步下移。
		static constexpr int16_t ROW_TOPS[3] = { 275, 307, 339 };
		static constexpr int16_t ROW_H = 30;
		static constexpr int16_t LABEL_X = 8;
		static constexpr int16_t LABEL_W = 48;
		static constexpr int16_t TRACK_X = 62;
		static constexpr int16_t TRACK_W = 176;
		static constexpr int16_t TRACK_H = 8;
		static constexpr int16_t VALUE_X = 240;
		static constexpr int16_t VALUE_W = 48;
		static constexpr int16_t THUMB_W = 22;
		static constexpr int16_t THUMB_H = 14;
		static constexpr int16_t TRACK_TRAVEL = TRACK_W - THUMB_W;  // 154
		static constexpr int16_t SLIDER_MIN = -100;
		static constexpr int16_t SLIDER_MAX = 100;

		// 底部三颗真按钮：落在素材最底部蓝色带内。
		// 窗口尺寸已按 live backgrnd 实测更新为 301x406；蓝带绝对起止 y 未在本次
		// 坐标审计中实测，BTN_T 沿用 374 不臆测改动，待真机/像素复核再精调。
		static constexpr int16_t BTN_T = 374;
		static constexpr int16_t BTN_W = 52;
		static constexpr int16_t BTN_H = 20;

		// 页签翻页箭头（UIWindow.img/ColoringPrism/enabled/prev0-2 + next0-2）。
		// orange-wz 实证：6 个 13×15 canvas，带 z pivot（页签翻页动画帧）。
		// 位置：预览区上沿两侧（背景图 300×398 未烧录箭头，属控件层）。
		static constexpr int16_t TAB_ARROW_W = 13;
		static constexpr int16_t TAB_ARROW_H = 15;
		static constexpr int16_t TAB_ARROW_Y = 66;   // 预览区 PREVIEW_T=84 上方
		static constexpr int16_t TAB_PREV_X = 12;
		static constexpr int16_t TAB_NEXT_X = WIN_W - 12 - TAB_ARROW_W;  // 275
		static constexpr int16_t TAB_LABEL_Y = 66;   // 当前页签名（两箭头中间）
		static constexpr int16_t TAB_FRAMES = 3;     // prev0/1/2、next0/1/2 三帧

		// —— 逻辑 ——
		void refresh_labels();                 // 按 Locale 重建所有文案
		void preview_refresh();                // 滑条变化 → TintContext 实时预览（SoftRefresh）
		void confirm_and_close();              // 发 CONFIRM + 提示 + 关窗
		void clear_current(bool close_window); // 发 CLEAR（BtOff / BtCancel）
		void reset_sliders();                  // 滑条归零并刷新预览

		// —— 6 页签状态机（UI-AUDIT-2026-11-30 补齐）——
		void set_tab(DyeTab tab);              // 切换页签：更新状态 + 同步投放提示 + 日志
		void cycle_tab(int8_t dir);            // prev/next 翻页（dir=-1/+1，环绕）
		std::string tab_name(DyeTab tab) const; // 页签名（Locale 键，日志用；返回值避免临时串悬垂）
		void draw_tab_arrows(float fade) const; // 画 prev/next 三帧翻页箭头 + 当前页签名

		static bool is_dyeable_category(int32_t item_id);

		int32_t value(int16_t row) const;
		void set_value(int16_t row, int32_t v);
		void set_value_from_x(int16_t row, int16_t x);
		int16_t thumb_x(int16_t row) const;
		int16_t row_top(int16_t row) const
		{
			return (row >= 0 && row < 3) ? ROW_TOPS[row] : ROW_TOPS[0];
		}
		bool thumb_contains(int16_t row, Point<int16_t> local) const;
		bool button_contains(uint16_t id, Point<int16_t> local) const;
		bool is_in_well(Point<int16_t> local) const;

		// 当前投放目标（已穿戴）—— invType 有符号 -1 = EQUIPPED（与协议一致）
		static constexpr int8_t INVTYPE_EQUIPPED = -1;
		bool has_target = false;
		int8_t target_inv_type = INVTYPE_EQUIPPED;
		int16_t target_slot = 0;      // wire 槽（负数 = 已穿戴）
		int32_t target_item_id = 0;

		int16_t slider[ROW_COUNT] = { 0, 0, 0 };  // -100..100
		int16_t drag_row = -1;
		uint32_t locale_gen = 0;

		// 服务端染色表（itemId → 最新条目），滑条初值/还原用
		std::unordered_map<int32_t, DyeEntry> own_dyes;
		std::unordered_map<int32_t, std::unordered_map<int32_t, DyeEntry>> foreign_dyes;

		Text label_title;
		Text row_labels[ROW_COUNT];
		Text row_values[ROW_COUNT];
		Text drop_hint;
		Text success_hint;

		Texture backgrnd;              // UIWindow.img/ColoringPrism/backgrnd（300x398）
		Texture track[ROW_COUNT];      // trackTone / trackChroma / trackBright
		Texture thumb[3];              // thumbNormal / thumbPressed / thumbMouseOver
		Texture target_icon;           // 投放槽中的装备图标

		// enabled 页签箭头三帧纹理（与 UIDamageRank.cpp:181-192 同构范式）：
		// prev_arrow[0..2] = enabled/prev0/prev1/prev2（normal/mouseover/pressed）
		// next_arrow[0..2] = enabled/next0/next1/next2
		Texture prev_arrow[TAB_FRAMES];
		Texture next_arrow[TAB_FRAMES];
		bool has_tab_arrows = false;           // 6 帧任一装载成功
		DyeTab current_tab = TAB_EQUIP;         // 当前页签（默认装备本体）

		bool has_assets = false;
	};
}
