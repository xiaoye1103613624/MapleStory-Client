//////////////////////////////////////////////////////////////////////////////////
// UIDamageSkinPicker — 伤害皮肤独立选择窗（侧栏入口）。
// 按契约 notes/damageskin-contract.md:100-104：顶部实时预览 + 双栏 MY/SHOP +
// 每页 9 项(3x3)翻页 + 暴击切换 + APPLY/PURCHASE/关闭。数据源 DamageSkinState
// （服务端 0x3746/0x3747/0x3748 下发），不发假数据。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Geometry.h"   // ColorBox：自绘底板/标题条
#include "../../Graphics/Text.h"
#include "../../IO/Components/Charset.h"
#include "../../Util/DamageSkinState.h"

#include <cstdint>
#include <vector>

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
			BtCrit,             // 暴击预览切换
			BtMyPrev, BtMyNext, // MY 翻页
			BtShopPrev, BtShopNext,
			BtApply, BtPurchase,
			BtSlotMy = 100,     // +0..8
			BtSlotShop = 200    // +0..8
		};

		static constexpr int16_t WIN_W = 470;
		static constexpr int16_t WIN_H = 400;
		static constexpr int16_t TITLE_H = 24;      // 标题条高度，与 dragarea 一致
		static constexpr int16_t PAGE_SIZE = 9;     // 3x3
		static constexpr int16_t CELL = 34;
		static constexpr int16_t MY_X = 16;
		static constexpr int16_t SHOP_X = 246;
		static constexpr int16_t GRID_Y = 150;

		int32_t my_page = 0;
		int32_t shop_page = 0;
		int32_t selected_id = 0;      // 当前选中（决定预览与操作）
		bool selected_is_shop = false;
		bool crit_preview = false;
		bool purchase_armed = false;  // 购买需二次确认

		std::vector<int32_t> my_ids;    // 当前页 MY 列表
		std::vector<int32_t> shop_ids;  // 当前页 SHOP 列表

		// A1：CN_50100 是魔女森林底图，本窗专用资源缺失，改自绘深色底避免串窗。
		ColorBox window_bg;   // MINESHAFT 0.95f 底板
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
