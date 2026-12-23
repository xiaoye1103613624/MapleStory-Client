////////////////////////////////////////////////////////////////////////////////
//	怪物图鉴窗口：v83 书本双页版式（D2 修复，2026-11-11）。
//
//	证据链（三份对齐，非截图猜）：
//	  · orange-wz MCP 128B gate：UIWindow.img/MonsterBook 15 直接子节点 + 尺寸
//	    backgrnd 475x349 / cardSlot 174x256 / infoPage 170x231 / select·cover
//	    31x42 / fullMark 7x11 / icon 0..7 22x27 / LeftTab 0..8 20x20 /
//	    RightTab 0..3 52x38 / BtClose 18x16 / BtSearch 34x17 / arrow* 23~24x16
//	    （evidence/orange_wz_monsterbook_facts.json）
//	  · Angel 083 IDA：sub_86256D 建钮立即数 —— BtClose id1000 (429,8)、
//	    BtSearch id2000 (175,29)、arrowLeft id2001 (48,285)、arrowRight id2002
//	    (185,285)、arrowLeft id2003 (270,285)、arrowRight id2004 (407,285)、
//	    控件 2005 (49,30,120x15)；UpdateCheckList @0x867be6 逐 i<9 设勾选态
//	    （evidence/ida_monsterbook_ctor.json）
//	  · 正确客户端截图/怪物手册.png 540x357：backgrnd 模板匹配 meanSAD 57
//	    定窗锚 (34,7)，infoPage 窗相对 (40,35) SAD 36.8、cardSlot (261,53)
//	    SAD 43.1、LeftTab y=131+20i SAD 0.0、RightTab y=30+39i
//	    （evidence/d2_canvas_anchor.json、d2_tab_anchor.json）
//
//	数据面：Character/MonsterBook 存 cardid%10000 → level（与 s9 addMonsterBookInfo
//	一致）。卡片道具 238xxxx 的 %10000 与 String/MonsterBook.img 的 mob 键无直接
//	相等关系；P1 用各条目 reward 中的 238xxxx 建 reverse map（suffix→mobId），
//	再读 Mob.img 名与 MonsterBook episode/map/reward。便签套筛选仍预留。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"

#include "../../Character/MonsterBook.h"
#include "../../Graphics/Geometry.h"
#include "../../Graphics/Texture.h"
#include "../../Graphics/Text.h"
#include "../Components/Textfield.h"  // 2026-12-01：搜索输入框

#include <map>
#include <vector>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// 怪物图鉴：左页 = 搜索 + 5×5 卡片格（cardSlot），右页 = 选中怪名/HP/MP +
	// RightTab 四页签；左列 LeftTab = 分类筛选，BtSearch = 编号/名称检索。
	// 「基本情报」书级统计（等级/卡片数）走 infoPage 左页（无选中卡时）。
	class UIMonsterBook : public UIDragElement<PosMONSTERBOOK>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::MONSTERBOOK;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIMonsterBook();

		bool is_stats_mode() const; // 2026-12-03：默认统计页（无搜索框）
		void draw(float inter) const override;
		void update() override;
		Button::State button_pressed(uint16_t buttonid) override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void rightclick(Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		void send_scroll(double yoffset) override;
		UIElement::Type get_type() const override;

		// 封面/卡片数据变化后由 handler 调用刷新
		void reload();
		int16_t get_selected_card_id() const { return selected_card_id; }

	private:
		struct CardEntry
		{
			int16_t id;       // cardid%10000（suffix）
			int8_t level;     // 玩家等级 0=未收集 1..5
			int32_t mob_id;   // 对应怪物 id（2026-12-01：全量目录用）
			bool owned;       // 是否已收集（2026-12-01：未收集灰显）
		};

		void load_cards();
		void apply_note_filter();
		void sync_note_indicators();	// UpdateCheckList：有卡的便签亮
		void sync_infotab_indicators();	// 右标签常驻激活态：旧签 NORMAL + 当前 PRESSED（UISkillBook::change_tab 范式）
		void select_card_by_index(int32_t index);	// 全局序号（含跨页，相对当前 view）
		void do_search();                          // 2026-12-01：按怪名精确查找并跳卡（对齐 Angel 0x867ABD）
		void page_cards(int8_t delta);
		int32_t page_count() const;
		int32_t cell_at(Point<int16_t> cursorpos) const;	// -> 全局序号，-1 无
		void refresh_info();
		void set_note(int16_t index, bool on);
		void close_cover_menu();	// 2026-12-14：关闭右键封面菜单并隐藏两按钮
		// card_suffix(cardid%10000) → Mob.img / MonsterBook.img 的 mobId；0=未命中
		static int32_t mob_id_for_card(int16_t card_suffix);
		static std::string mob_name_of(int32_t mob_id);
		// 2026-12-22：083 sub_865782 铁证——类别>1 显示 MOBINFO 真值 HP/MP("HP : %s")，
		// 类别<=1 才回落 "???"。本端协议无 HP/MP 字段，改从本地 Mob/<id>.img/info 静态读
		// maxHP/maxMP/level（Mob.cpp:43/52 同数据源）。返回 false=无数据，调用方回落 ???。
		struct MobBookStats { int32_t level = 0; int32_t maxhp = 0; int32_t maxmp = 0; };
		static MobBookStats mob_book_stats(int32_t mob_id);
		// P3：Angel LoadCard @0x6848a6 — category=(itemId-2380000)/1000 ≡ card_suffix/1000，钳到 0..8。
		static int16_t note_category_of(int16_t card_suffix);

		// 按钮 id：1000/2000..2004 沿用原生 id，页签/便签/封面菜单另起段避免撞号
		enum Buttons : uint16_t
		{
			BtClose = 1000,
			BtSearch = 2000,
			BtPrevCard = 2001,
			BtNextCard = 2002,
			BtPrevPage = 2003,
			BtNextPage = 2004,
			BtNote0 = 3000,			// 3000..3008 = LeftTab 0..8
			BtInfoTab0 = 3100,		// 3100..3103 = RightTab 0..3
			BtCoverRegister = 4000,	// 2026-12-14：ContextMenu BtRegister（登记封面）
			BtCoverRelease = 4001	// 2026-12-14：ContextMenu BtRelease（取消封面）
		};

		// 正确截图（怪物手册2/卡片页）：左页 = 搜索+5×5 卡片格，右页 = 怪名/HP/MP。
		// 2026-12-12 真机像素校验（live cardSlot 174x256，orange-wz 导出 SHA 9f781ef9...，
		// 与落盘证据图一致）：顶部 y=0..22 是装饰框，5×5 格子内容区首格(x=8,y=31)、
		// 列步长33、行步长45、内容区27×38（恰=iconRaw 27×38）。
		// cardSlot 背景落点固定 org+(40,53)，故格子内容区窗内首格=(48,84)。
		// 旧 GRID_Y=55 / CELL 31×42 把卡片画在 y=55（比格子首行 84 偏上29px），
		// 且步长偏小越往后越乱——真机反馈"卡片列表偏上"的确凿根因。
		static constexpr int16_t CARD_SLOT_X = 40;
		static constexpr int16_t CARD_SLOT_Y = 53;
		static constexpr int16_t GRID_X = 48;   // = CARD_SLOT_X + 8（格子内容区左缘）
		static constexpr int16_t GRID_Y = 84;   // = CARD_SLOT_Y + 31（首行格子内容区顶）
		static constexpr int16_t CELL_W = 33;   // 列步长（格宽27+间距6）
		static constexpr int16_t CELL_H = 45;   // 行步长（格高38+间距7）
		static constexpr int16_t GRID_COLS = 5;
		static constexpr int16_t GRID_ROWS = 5;
		static constexpr int16_t CARDS_PER_PAGE = GRID_COLS * GRID_ROWS;
		static constexpr int16_t DETAIL_X = 270;
		static constexpr int16_t DETAIL_NAME_Y = 40;
		static constexpr int16_t DETAIL_HP_Y = 280;
		static constexpr int16_t DETAIL_MP_Y = 300;

		static constexpr int16_t NOTE_COUNT = 9;
		static constexpr int16_t INFOTAB_COUNT = 4;

		// 2026-12-22 蓝军 B0-2：ORG_X 已吸收进 position（ctor center_if_position_unset 之后
		// position.shift(ORG_X, ORG_Y)），故 org==position，所有 083 立即数直接相对 backgrnd。
		// 2026-12-14：右键封面菜单（ContextMenu）三切片 + 两按钮，按 WZ 拼板。
		// 尺寸取 orange-wz 实测：t 80x19 / c 77x13 / s 77x7；按钮 4 态。
		// ⚠️坐标非 IDA 铁证：怪物手册专用 BtRegister/BtRelease 字符串在 Angel/BeiDou
		// IDB 为孤儿（无 handler），CUIContextMenu::OnCreate@0x9967fb 是玩家通用菜单不可混用；
		// phase0 的 (9,5)/(9,20) 来自已停机的 MapleStoryT IDB，无法复核。
		// 下列偏移为合理近似，菜单左上=右键光标处，真机必须校准
		// （证据见 _xy_test_temp/mb_contextmenu/REPORT.md）。
		static constexpr int16_t COVER_BT_REGISTER_X = 9;
		static constexpr int16_t COVER_BT_REGISTER_Y = 5;
		static constexpr int16_t COVER_BT_RELEASE_X = 9;
		static constexpr int16_t COVER_BT_RELEASE_Y = 20;
		// LeftTabInfo：左页分类列表上方信息牌（SP_2590），WZ normal/selected 两帧。
		// 坐标待真机校准（无 live IMG 节点 origin），先按左便签列上方留白区落点。
		static constexpr int16_t LEFT_TAB_INFO_X = -7;
		static constexpr int16_t LEFT_TAB_INFO_Y = 111;

		bool has_assets = false;
		bool has_grid = false;

		// 原生画布件（13 节点全绑）
		Texture backgrnd;
		Texture infoPage;
		Texture cardSlot;
		Texture selectOv;
		Texture coverOv;
		Texture fullMark;
		std::vector<Texture> note_icon;		// LeftTab 0..8（画布态由按钮件承担）
		std::vector<Texture> note_selected;	// 2026-12-14：LeftTab 0..8 selected 激活帧（筛选态覆盖绘制，对齐 RightTab 范式）
		std::vector<Texture> info_tab_selected;	// 2026-12-12：RightTab 0..3 selected 激活帧（66×39）
		// 原生 RightTab 有 normal/mouseOver/disabled/selected 四态，其中 selected 是更宽的
		// 激活页签贴图；MapleButton 状态机只有 NORMAL/PRESSED/MOUSEOVER/DISABLED，
		// selected 帧从来没被使用 → 四签永远灰。此处独立持有并在 draw 按 active_infotab 绘制。
		std::vector<Texture> cell_icon;		// icon 0..7 卡片占位图（兜底）
		// 2026-12-01：按卡片 suffix 取真实怪物图标（Item/Consume/0238.img/iconRaw），
		// 替代旧版 i%8 书封循环；对齐参考端「灰卡占位→收集变彩色怪物卡」。
		mutable std::map<int16_t, Texture> card_icon_cache; // const draw() 内懒加载

		std::vector<CardEntry> all_cards;		// 玩家持有全量
		std::vector<CardEntry> cards;			// 当前便签筛选视图
		int32_t card_page = 0;
		int32_t selected_index = -1;			// 相对 cards 的全局序号
		int16_t selected_card_id = 0;
		int16_t active_note = -1;				// 便签筛选（-1 = 全部）
		int16_t active_infotab = 0;
		// 2026-12-23 按 083 sub_866C2C(+910/+909) + sub_865782(20px 行距) + sub_863C49(case2/3)
		// 实现右页内容列表全量与游标翻页。旧实现硬截 4/3 条且无翻页，属未实现。
		std::vector<std::string> right_list;	// 当前 tab2(掉落)/tab3(地图) 的条目文本行
		int32_t right_list_offset = 0;			// 条目游标（对应 083 *(this+365)）
		static constexpr int32_t RIGHT_LIST_ROWS = 10;	// 右页内容区可见行数（20px 行距 × 10 = 200px）
		static constexpr int32_t MAX_REWARD_LINES = 80;	// sub_866C2C v123==80 break
		static constexpr int32_t MAX_MAP_LINES = 20;	// sub_866C2C while(v122<20)
		// 2026-12-14：删除 note_checked 死代码（原 UpdateCheckList 有卡标记：恒赋值 true、
		// 全代码无读取点）。原生"无卡签禁用/有新卡亮"(sub_95FDB4+UpdateCheckList@0x867BE6)
		// 依赖新卡未读表 ZMap，本端协议无该数据通道，显式预留；按钮恒可点、selected 态由
		// draw 覆盖帧表达。new_n/new_s 素材保留待真机/新卡通道就绪再接。

		// 2026-12-01：原生控件2005实为 CCtrlEdit 搜索框(IDA 0x8629cc)，不是静态Text。
		Textfield search_field;
		// 2026-12-22 蓝军 A3：info_line[0]=怪名、[1]=HP、[2]=MP，[3..5] 从未读写，缩为 3。
		Text info_line[3];
		// 基本情报页数值列：infoPage.png 已印死 5 个原生标签，数值按 Angel
		// DrawTextA nTop=5/56/89/108/146（canvas 相对，右对齐 nLeft=140-w）
		// 填在标签右侧同一行。独立 RIGHT 对齐 Text，避免与卡片页 info_line 混用。
		Text stats_value[5];
		Text page_label;
		Text status_line;      // 仅搜索/封面操作反馈（左页底部）
		// 2026-12-13：右侧 tab1/2/3 内容独立 Text，画在**右页内容区**（不再错画到左页底部）。
		// maxwidth=196 让故事/掉落/地图列表自动换行，对齐原生 220px 文本板（IDA sub_866C2C）。
		Text tab_content;
		// 2026-12-13：右页选中怪立绘（Mob/<id7>.img/stand/0，复用 MapTooltip.cpp:47 life_stand_icon 范式）。
		mutable Texture mob_portrait;
		mutable int32_t portrait_mob_id = 0;   // 立绘缓存对应的 mobid，0=未加载

		// 2026-12-14：补原生素材 —— 左页分类信息牌（LeftTabInfo/0 normal/selected）
		Texture left_tab_info_normal;
		Texture left_tab_info_selected;
		// 2026-12-14：补原生素材 —— 右键封面菜单（ContextMenu t/c/s 三切片）
		Texture cover_menu_top;
		Texture cover_menu_center;
		Texture cover_menu_bottom;
		bool cover_menu_open = false;       // 菜单是否显示
		Point<int16_t> cover_menu_origin;   // 菜单左上（窗口相对坐标）
		int16_t cover_menu_card = 0;        // 菜单当前对应卡片 suffix
	};
}
