////////////////////////////////////////////////////////////////////////////////
//	Wave A · 学院（Family）信息窗 —— 2026-11-07 按原生「学院.png」重排
//
//	术语钉死：本窗 = 中文「学院」= s9 Family（同学/名声/名人特权）。
//	≠「家族」Guild；≠ 095 韩系 Academy（本线不做）。
//
//	W2（2026-11-20）：orange-wz 复核 UIWindow.img/Family（backgrnd 224x392 +
//	BtLeft/BtRight/BtSpecial/…）；特权翻页 + FamilyUsePacket 已闭环。
//	输名/箴言 = 物理键盘 / ChatBar（禁止 SoftKeyboard.img 弹窗）。
//	截图仅终验微调。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Character/FamilyModel.h"
#include "../../Graphics/Texture.h"
#include "../../Graphics/Text.h"

#include <string>
#include <vector>

namespace ms
{
	class UIFamily : public UIDragElement<PosFAMILY>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::FAMILY;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIFamily();

		void draw(float inter) const override;
		void update() override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		UIElement::Type get_type() const override;

		/// 从 FamilyModel 拉全量刷新（入站 handler 只写模型，窗在场才调这里）。
		void refresh_from_model();

		int32_t selected_privilege() const { return priv_index; }

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		void page_privilege(int8_t delta);
		void use_selected();
		std::string priv_used_text() const;

		enum Buttons : uint16_t { BtClose, BtOK, BtTree, BtLeft, BtRight, BtJunior, BtPrecept, BtSpecial };

		bool has_assets;
		Texture backgrnd;
		// 2026-12-02 A9：Family/RightIcon 特权图标 5 帧（WZ origin 自带定位）
		Texture right_icon[5];
		bool has_right_icon = false;
		FamilyInfoData info;
		// 原生：标题/横幅名是白字（蓝底上）；数值右对齐黑字。
		Text banner_label;		// 学院名 / (还没有冒险学院)
		Text precept_label;		// 箴言（白行）
		Text junior_label;		// 同学 0/2
		Text rep_label;			// 名声度 值
		Text today_label;		// 今天获得的名声 +值
		Text priv_title_label;	// 特权框标题：名人冒险家特权 [nn/NN]（居中，固定文字+页码）
		Text priv_name_label;		// 特权名行：◀ 特权名 ▶（左右箭头按钮 BtLeft/BtRight 同位）
		Text priv_cost_label;		// 消耗名声 值（右对齐）
		Text priv_limit_label;	// 限制次数 值（右对齐）
		Text priv_desc_label;		// 描述（多行）
		int32_t priv_index = 0;
	};
}
