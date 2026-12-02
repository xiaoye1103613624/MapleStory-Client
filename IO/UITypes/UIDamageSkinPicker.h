//////////////////////////////////////////////////////////////////////////////////
// UIDamageSkinPicker — 伤害皮肤独立选择窗（侧栏入口）。
// 按契约 notes/damageskin-contract.md:100-104：顶部实时预览 + 双栏 MY/SHOP +
// 每页 9 项(3x3)翻页 + 暴击切换 + APPLY/PURCHASE/GO/关闭。数据源 DamageSkinState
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
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		Button::State button_pressed(uint16_t buttonid) override;
		UIElement::Type get_type() const override;

	private:
		enum Buttons : uint16_t
		{
			BtClose = 1,
			BtCrit,             // check0/check1 暴击预览切换
			BtMyPrev, BtMyNext, // MY 翻页（PageArrow/prev0-2 / next0-2）
			BtShopPrev, BtShopNext,
			BtApply, BtPurchase,
			BtGo,               // 页码 GO：确认当前页并重绘（无协议）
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

		// 文档 damageskinpicker.cpp:104-126 的列起点 / 行起点（原快照坐标）。
		// my  x = 23 / 91 / 157；shop x = 232 / 299 / 367；
		// row y = 150 / 199 / 248。用常量数组保留原像素级布局，避免 magic arithmetic。
		static constexpr int16_t MY_COLS[3]   = { 23, 91, 157 };
		static constexpr int16_t SHOP_COLS[3] = { 232, 299, 367 };
		static constexpr int16_t ROWS[3]      = { 150, 199, 248 };

		int32_t my_page = 0;
		int32_t shop_page = 0;
		int32_t selected_id = 0;      // 当前选中（决定预览与操作）
		bool selected_is_shop = false;
		bool crit_preview = false;
		bool purchase_armed = false;  // 购买需二次确认
		bool preview_unit = false;    // 只看单位皮肤筛选（渲染 1.8K）

		std::vector<int32_t> my_ids;    // 当前页 MY 列表
		std::vector<int32_t> shop_ids;  // 当前页 SHOP 列表

		// —— 原生 sprite（DamageSkinUI.img/DamageSkin）——
		bool has_native_assets = false; // backgrnd 加载成功即置 true
		Texture backgrnd;                 // 430x360 整窗底板
		Texture preview_bg[3];            // PreviewBackground/0|1|2（404x67 预览底）
		Texture check_off, check_on;      // check0/check1（12x12 暴击切换）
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
	};
}
