//////////////////////////////////////////////////////////////////////////////////
//  UIEnchantUnified — 统一高版本强化面板（Data/UI/Enchant.img，27 类数据表驱动）
//
//  数据来源（零编造，均可复核）：
//    · 27 类节点名 = 280 dump `E:\download\冒险岛TMS280\TMS280\ms\WZ_JSON_TW\UI\Enchant.json`
//      顶层 27 个键（python json 遍历实测）；本文件 FAMILIES[] 逐项对应。
//    · live 已导入包 `E:\MXD\BeiDou-Client-xy\Data\UI\Enchant.img`（GMS key TSPHKw==，
//      SHA d8235ff3…），其直接子节点导出于 `_tms282_boss_staging/enchant_nodes_map.json`，
//      共 12 个根节点：common / starForce / scroll / bonusStat / potential /
//      additionalPotential / exceptional / hammer / magicEnchant / soulWeapon /
//      fullScreen_uni / fullScreen_hexa。其余 15 类 dump 有而 live 包未落节点：
//      数据表保留、构造时走"资源缺失"空态提示 + Esc 兜底关闭，绝不静默空白、
//      也绝不编造 live 不存在的节点。
//
//  发包协议零改动：与 UIEnhance 共用 EnhanceActionPacket
//  （Net/Packets/EnhancePackets.h:12-25），字段 byte action / short cashSlot /
//  int cashId / short equipSlot / short matSlot / byte mode。
//  结果回包 0x371E 仍由 WaveAShellHandlers.cpp EnhanceResultHandler 处理，
//  该类在 handler 内并行分发 apply_result（仅客户端接线，无协议改动）。
//
//  字体近似说明：高版本原生用「黑體14」（装备名）、「MD摩利斯9」（属性），
//  本端字库无这两款；按项目现成 Font 枚举选最接近的 A13B（装备名，粗黑近似）
//  / A11M（属性与状态，等宽可读），配色 WHITE / YELLOW / PURPLE / BLUE /
//  GREEN / RED 按 tab 语义区分。此为近似而非像素级还原，真机比对未做（如实标注）。
//
//  资源坐标走原生 Enchant.img 节点 origin / vector:itemLT-itemRB / button:confirm，
//  不新建位图、不改 Photoshop；布局契约见 cpp 顶部说明。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Texture.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Color.h"

#include <cstdint>
#include <string>
#include <vector>
#include <utility>

namespace ms
{
	class UIEnchantUnified : public UIDragElement<PosENHANCE>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::ENCHANTUNIFIED;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		// action = 族 id 1..27，对应 Enchant.img 顶层 27 类；越界退到族 1（starForce）。
		// node_override：可选，覆盖 Enchant.img 节点名（192 变体面板）；空串=按族默认节点。
		// 与 UIEnhance 同款签名，便于 UIItemInventory.cpp 双击分派直接替换 emplace 目标。
		explicit UIEnchantUnified(uint8_t action = 1, const std::string& node_override = "");

		void draw(float inter) const override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		bool send_icon(const Icon& icon, Point<int16_t> cursor_position) override;
		UIElement::Type get_type() const override;

		// 结果回写：0=失败 / 1=成功 / 2=破坏（与 UIEnhance::apply_result 同语义）。
		void apply_result(uint8_t result);

		void set_status(const std::string& msg);
		// 与 UIEnhance 同款 getter（双击分派/结果回写用）。
		uint8_t get_action() const { return family; }
		uint8_t get_family() const { return family; }  // 兼容旧调用
		const std::string& get_node_override() const { return node_override; }
		// is_active()/makeactive() 继承自 UIElement public 区（UIElement.h:342-344），直接可用。

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		enum Buttons : uint16_t {
			BtConfirm = 1,   // 确认发包（对应节点 button:confirm，id=9999 由节点自带）
			BtClose = 2      // 关闭：优先资源 button:close，缺则用 AreaButton 兜底
		};

		// 族元数据表在 cpp 内以 static 数组给出（27 项）。
		static const char* node_name_for(uint8_t family);
		static const char* cn_name_for(uint8_t family);
		static Color::Name color_for(uint8_t family);  // tab 语义配色（星力黄/卷轴紫/潜能蓝/bonus绿/exceptional红）

		uint8_t family;
		std::string node_override;  // 非空时覆盖族默认 Enchant.img 节点名（192 变体面板）
		int16_t equip_slot;
		int32_t equip_itemid;
		int16_t cashSlot;
		int32_t cashId;
		int16_t matSlot;

		bool has_assets;      // live 包是否命中该族节点（决定画真资源还是空态提示）
		bool has_close_art;   // 是否从资源加载到关闭按钮（否则 AreaButton 兜底）
		Texture backgrnd;     // 当前族 backgrnd（或通用 backgrnd 回退）
		Texture equip_icon;
		Texture cash_icon;
		Texture mat_icon;
		// 装备槽原生矢量坐标 vector:itemLT / vector:itemRB（live 节点有则读取，缺省用 9,32 / 418,251）
		Point<int16_t> item_lt;
		Point<int16_t> item_rb;

		Text title;           // 族中文名（黑體近似 A13B / WHITE）
		Text hint;            // 族提示（属性文字近似 A11M）
		Text status;          // 动态状态：槽位 / 发包 / 结果
		Text empty_notice;    // 空态：资源缺失提示（A13B / WHITE 居中）

		Rectangle<int16_t> drop_area() const;
		void send_action();   // 统一构造并 dispatch EnhanceActionPacket（零协议改动）
	};
}
