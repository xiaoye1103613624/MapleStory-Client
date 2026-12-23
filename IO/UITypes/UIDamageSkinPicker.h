//////////////////////////////////////////////////////////////////////////////////
// UIDamageSkinPicker — 伤害皮肤独立选择窗（侧栏入口）。
// 按契约 notes/damageskin-contract.md:100-104：顶部实时预览 + 双栏 MY/SHOP +
// 每页 9 项(3x3)翻页 + 暴击切换 + 单位筛选(12345↔1.8K) + 商店价格(千分位)
// + APPLY/PURCHASE/GO/关闭。数据源 DamageSkinState
// （服务端 0x3746/0x3747/0x3748 下发），不发假数据。
//
// 2026-12-01 原生化改写：窗口从 470x400 自绘改为 430x360 原生 sprite UI。
// 资源：独立 Data/UI/DamageSkinUI.img（orange-wz 从文档快照 UIWindow.img
// 的 DamageSkin 整树 copy_paste + batch_convert_key(GMS,verify) + probe 430x360
// 落位），节点根 nl::nx::UI["DamageSkinUI.img"]["DamageSkin"]。
// 原生资源缺失时回退旧的 ColorBox + AreaButton + Text 灰框，保证不崩、不静默失效。
// 数据流与 opcode 完全不变（DamageSkinState/ApplyPacket/PurchasePacket 原样保留）。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Geometry.h"   // ColorBox：资源缺失时的自绘底板兜底
#include "../../Graphics/Texture.h"    // 原生 sprite 贴图（backgrnd/预览底/check/箭头）
#include "../../Graphics/Text.h"
#include "../../IO/Components/Charset.h"
#include "../../IO/Components/Textfield.h"  // 页码输入框（原版 [id][GO]）
#include "../../Util/DamageSkinState.h"

#include <cstdint>
#include <vector>

#ifdef USE_NX
#include <nlnx/node.hpp>
#endif

namespace ms
{
	class UIDamageSkinPicker : public UIDragElement<PosDAMAGESKINPICKER>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::DAMAGESKINPICKER;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIDamageSkinPicker();

		void draw(float inter) const override;
		void update() override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		Button::State button_pressed(uint16_t buttonid) override;
		UIElement::Type get_type() const override;

	private:
		enum Buttons : uint16_t
		{
			BtClose = 1,
			BtCrit,             // check0/check1 暴击预览切换
			BtUnit,             // 单位皮肤预览切换（12345 ↔ 1.8K，文档 damageskin-contract §1.4）
			BtShopUnit,         // SHOP 侧单位皮肤筛选（原版 m_rcShopCustomCheck）
			BtPrevBg, BtNextBg, // 预览背景 3 帧循环（原版 m_rcPrevBgArrow/m_rcNextBgArrow）
			BtMyPrev, BtMyNext, // MY 翻页（PageArrow/prev0-2 / next0-2）
			BtShopPrev, BtShopNext,
			BtApply, BtPurchase,
			BtGo, BtShopGo,     // 页码 GO：跳到输入框指定页（MY / SHOP 各一）
			BtSlotMy = 100,     // +0..8
			BtSlotShop = 200    // +0..8
		};

		// 原生 backgrnd 真尺寸 430x360（orange-wz probe 实测 ARGB8888）。
		static constexpr int16_t WIN_W = 430;
		static constexpr int16_t WIN_H = 360;
		static constexpr int16_t TITLE_H = 20;      // 可拖标题带高度（BtClose 所在带）
		static constexpr int16_t PAGE_SIZE = 9;     // 3x3
		static constexpr int16_t CELL_W = 40;       // 文档 :104-126 每格 40x44
		static constexpr int16_t CELL_H = 44;

		// 原版 ComputeHitRects() damageskinpicker.cpp:421-472 的实测坐标（origin 工具），
		// 全部相对 430x360 底图左上角、origin=(0,0)。数据驱动，不再 magic arithmetic。
		static constexpr int16_t GRID_MY[9][2] = {
			{ 23, 150}, { 91, 150}, {157, 150},
			{ 23, 199}, { 91, 199}, {157, 199},
			{ 23, 248}, { 91, 248}, {157, 248}
		};
		static constexpr int16_t GRID_SHOP[9][2] = {
			{232, 150}, {299, 150}, {367, 150},
			{232, 199}, {300, 199}, {367, 199},
			{232, 248}, {299, 248}, {367, 248}
		};
		// 预览区/翻页/底部按钮/页码/筛选命中区（原版权威值）。
		static constexpr int16_t PREVIEW_X = 22,  PREVIEW_Y = 70,  PREVIEW_W = 386, PREVIEW_H = 100;
		static constexpr int16_t PREVIEW_BG_X = 13, PREVIEW_BG_Y = 56; // 原版 :871
		static constexpr int16_t CHECK_X = 37, CHECK_Y = 41;
		static constexpr int16_t MY_PREV_X = 85,  MY_NEXT_X = 146, SHOP_PREV_X = 297, SHOP_NEXT_X = 356;
		static constexpr int16_t ARROW_Y = 311;
		static constexpr int16_t MY_PAGE_X = 101, SHOP_PAGE_X = 309, PAGE_TEXT_Y = 312;
		static constexpr int16_t MY_INPUT_X = 16, SHOP_INPUT_X = 224;
		static constexpr int16_t INPUT_Y = 312, INPUT_W = 28, INPUT_H = 14; // 原版 m_rc*PageInput
		static constexpr int16_t PREV_BG_ARROW_X = 169, NEXT_BG_ARROW_X = 251, PREV_BG_ARROW_Y = 37; // 原版 :432-433
		static constexpr int16_t MY_CUSTOM_X = 192, SHOP_CUSTOM_X = 404, CUSTOM_Y = 311;
		static constexpr int16_t GO_MY_X = 10, GO_SHOP_X = 219, GO_Y = 330;
		static constexpr int16_t APPLY_X = 100, BUY_X = 311, BTN_Y = 330;

		int32_t my_page = 0;
		int32_t shop_page = 0;
		int32_t selected_id = 0;      // 当前选中（决定预览与操作）
		bool selected_is_shop = false;
		bool crit_preview = false;
		bool purchase_armed = false;  // 购买需二次确认
		bool preview_unit = false;    // 只看单位皮肤筛选（渲染 1.8K）
		bool shop_unit = false;       // SHOP 侧单位皮肤筛选（原版 m_bShopCustomFilter）
		int8_t preview_bg_frame = 0;  // 预览背景 0/1/2 循环（原版 m_nPreviewBg）

		std::vector<int32_t> my_ids;    // 当前页 MY 列表
		std::vector<int32_t> shop_ids;  // 当前页 SHOP 列表
		size_t last_owned_sig = static_cast<size_t>(-1); // owned 数量签名，检测 INVENTORY 晚到刷新
		Textfield my_page_input;         // MY 页码输入框（原版 m_rcMyPageInput）
		Textfield shop_page_input;       // SHOP 页码输入框

		// —— 原生 sprite（DamageSkinUI.img/DamageSkin）——
		bool has_native_assets = false; // backgrnd 加载成功即置 true
		Texture backgrnd;                 // 430x360 整窗底板
		Texture preview_bg[3];            // PreviewBackground/0|1|2（404x67 预览底）
		Texture check_off, check_on;      // check0/check1（12x12 暴击切换）
		Texture page_arrow_prev, page_arrow_next; // 预览背景循环箭头（复用 PageArrow）
		Texture arrow_prev[3];            // PageArrow/enabled/prev0-2（13x15）
		Texture arrow_next[3];            // PageArrow/enabled/next0-2（13x15）

		// —— 资源缺失兜底（原自绘灰框）——
		ColorBox window_bg;   // MINESHAFT 0.95f 底板（无 backgrnd 时启用）
		ColorBox title_bar;   // DARKGREY 标题条
		Text title;
		Text hint;
		Text my_label;
		Text shop_label;
		Text page_label;

		void rebuild_lists();
		void refresh_preview();
		void sync_page_fields();          // 翻页后把当前页码写回输入框
		void apply_page_input(bool shop); // 输入框回车→跳到该页
	};
}
