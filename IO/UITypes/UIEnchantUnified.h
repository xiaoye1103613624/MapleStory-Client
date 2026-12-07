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

		// 【G2 双字段模型】action = 服务端操作号 1..22（EnhanceHandler.java:76-102），
		// family = Enchant.img 面板族 1..27（cpp FAMILIES[]）。二者坐标系不同，禁止互推：
		// 例：family 18~22 是结果页/资源族，与 action 18~22（物品罐/铁砧/灵魂/星力/火焰）纯属撞号。
		// node_override：可选，覆盖 Enchant.img 节点名（192 变体面板）；空串=按族默认节点。
		// 双击分派按道具同时传入两个号（UIItemInventory.cpp §4/§5 映射表），发包只用 action，开面板只用 family。
		// 默认值仅供 FeatureRegistry 无参注册（:100）使用；双击分派必须显式传双号。
		explicit UIEnchantUnified(uint8_t action = 1, uint8_t family = 1, const std::string& node_override = "");

		void draw(float inter) const override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		bool send_icon(const Icon& icon, Point<int16_t> cursor_position) override;
		// 【G1】面板内双击装备槽：命中 item_lt..item_rb 时从背包读选中 EQUIP 槽放入。
		void doubleclick(Point<int16_t> cursorpos) override;
		UIElement::Type get_type() const override;

		// 结果回写：0=失败 / 1=成功 / 2=破坏（与 UIEnhance::apply_result 同语义）。
		// p1/p2/p3=回包潜能值（0x371E），用于结果区显示实际强化结果；star=星力等级。
		void apply_result(uint8_t result, int16_t p1 = 0, int16_t p2 = 0, int16_t p3 = 0, uint8_t star = 0);
		// [TMS282 2026-12-06] 强化演出：animType 1=潜能升阶 2=星力 3=卷轴；
		// successRate 千分比、cost 消耗数、bonus 保底——来自服务端权威回包。
		void play_enhance_fx(uint8_t animType, int32_t successRate, int32_t cost, uint8_t bonus);
		void update() override;

		void set_status(const std::string& msg);
		// 双字段 getter：幂等重建判定（G5）用 action+family+node_override 三元组。
		uint8_t get_action() const { return action; }
		uint8_t get_family() const { return family; }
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

		uint8_t action;             // 服务端操作号 1..22，唯一用于 EnhanceActionPacket 第 1 字段
		uint8_t family;             // Enchant.img 面板族 1..27，唯一用于 FAMILIES[] 索引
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
		// [2026-12-07] 高版本权威控件（live Enchant.img 均有真 canvas）：
		Texture summary_box;    // summaryBox/layer:summaryRare 396x25（结果品级框）
		Texture cost_box;       // costItem/layer:costItemBox 396x116（消耗道具框）
		Texture prob_box;       // layer:wz2ProbBox（概率框）
		Texture tier_up;        // tierUpgrade/rare|epic|unique（品级升级指示）
		Texture tab_normal;     // tab/normal/0 120px（页签）
		Texture stat_icons;     // statIcon（属性图标）
		// 装备槽原生矢量坐标 vector:itemLT / vector:itemRB（live 节点有则读取，缺省用 9,32 / 418,251）
		Point<int16_t> item_lt;
		Point<int16_t> item_rb;
		// [2026-12-06] 装备图标/名字锚点：280/282 Enchant.img/<族>/item/vector:itemIcon(166,112)
		// 与 vector:itemName(200,155)。原代码画在 item_lt+(8,8)=(17,40) → 图标跑到窗口外看不见。
		Point<int16_t> item_icon_pos;
		Point<int16_t> item_name_pos;

		Text title;           // 族中文名（黑體近似 A13B / WHITE）
		Text hint;            // 族提示（属性文字近似 A11M）
		Text status;          // 动态状态：槽位 / 发包 / 结果
		Text empty_notice;    // 空态：资源缺失提示（A13B / WHITE 居中）
		Text confirm_label;   // 【G4】确认按钮兜底文字（裸 AreaButton 时覆盖"确认"，禁止空长条）
		bool has_confirm_label;  // confirm_label 是否已赋值（空 Text 无 get_text 布尔语义）
		Text close_label;     // 【2026-12-06】关闭按钮兜底文字"X"（AreaButton 空 draw 不可见时覆盖）
		bool has_close_label;
		Text equip_name;      // [2026-12-06] 装备名（item/vector:itemName 锚点）
		Text result_detail;   // [2026-12-06] 结果区：回包潜能/星力数值显示
		Text prob_cost;       // [2026-12-06-2] 成功率/消耗（服务端权威回包）
		// [2026-12-06-2] 强化升阶演出：从 UIWindow2Enh.img/<族>/Effect/GradeUp 逐帧加载。
		std::vector<Texture> gradeup_frames;
		size_t gradeup_frame = 0;      // 当前帧
		uint32_t gradeup_delay = 0;    // 帧延时计数器
		bool gradeup_playing = false;
		// [2026-12-07] 额外演出帧（放大镜5帧 / 烟花绽放帧），与 gradeup 共用播放范式。
		std::vector<Texture> extra_fx_frames;
		size_t extra_fx_frame = 0;
		uint32_t extra_fx_delay = 0;
		bool extra_fx_playing = false;
		// [2026-12-07] 烟花真帧：live CharacterEff.img/event_fireworks/0/0..23（192源121帧的真像素）。
		std::vector<Texture> firework_frames;
		size_t firework_frame = 0;
		uint32_t firework_delay = 0;
		bool firework_playing = false;

		Rectangle<int16_t> drop_area() const;
		void send_action();   // 统一构造并 dispatch EnhanceActionPacket（零协议改动）
	};
}
