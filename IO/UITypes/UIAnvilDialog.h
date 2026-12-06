////////////////////////////////////////////////////////////////////////////////////
// UIAnvilDialog — 融合外观窗（Fusion Anvil）。左槽 skin（被牺牲）/ 右槽 base（保留）。
//
// 【资源口径 · 参考包原生 Synthesizing 窗】本窗使用从参考包
// （E:\MXD\扩展改动\融合外观\Anvil WZ\UI.wz 的 UIWindow.img/Synthesizing）导入 live 的
// 独立 img：nl::nx::UI["Synthesizing.img"]["Synthesizing"]（GMS key，已由 lead 导入
// E:\MXD\BeiDou-Client-xy\Data\UI\Synthesizing.img，orange-wz 实证真 PNG）。
// 素材依据（contract.md:134-144 + orange-wz query_nodes 2026-11-30 全量核对）：
//   · backgrnd   186x195 ARGB8888，origin=(0,0)        —— 与契约窗尺寸完全一致，无需拉伸
//   · backgrnd1  174x168 origin=(-6,-20) / SubTitle 168x48 origin=(-9,-24)（内框/标题，可选叠层）
//   · BtOk/BtCancel/BtExit 各四态 normal/pressed/disabled/mouseOver/0：
//       BtOk 40x16 origin(-51,-167)、BtCancel 40x16 origin(-95,-167)、
//       BtExit 13x13 origin(-166,-6) —— origin 取负号得原生布局 (51,167)/(95,167)/(166,6)
//   · Effect/0..11 共 12 帧 172x86 origin=(-7,-76)，按契约:139/任务书 100ms/帧循环
//     （资源节点实测 delay=120ms，差 20ms 不可辨，取舍见 cpp update 注释）
// 槽位无独立底图，用 ColorBox 描边格 + ItemData::get_display_icon() 画装备图标
// （沿用 UIColorPrism/UIViciousHammer 范式）。
//
// 尺寸 186x195（契约:143，与 backgrnd 原生一致）。槽命中矩形按契约 {37,98,80,141} 左 /
// {106,98,149,141} 右，图标基线 y=135、x 中心 42/111。
//
// 校验（契约:154-162）：两件都必须是 Equip、bodyPart 相同、武器子型相同（若都是武器）、
// itemId 不同；四类全过才点亮 OK。拖放 send_icon + 点选（装备栏已选槽）双入口。
// 发包（契约:43-67,164-166）：short cashSlot | int 5900000 | short skin | short base，
// cashSlot 从 CASH 栏 find_item(5900000) 取，不写死 0。发包前播 UI 音
// （本端无 anvil 专用音效资源，复用 BUTTONCLICK，等价实现见 cpp 注释）。
// 结果展示：原生 UIOk 提示（成功/四类拒绝原因），不空。
//
// 【S→C 视觉替换分工】anvilItemId 的 S→C 落库/视觉替换走独立 FUSION_ANVIL_SYNC 包 +
// Equip/ItemParser 等链路（lead 维护），本文件与本窗只负责 C→S 发包与 UI 展示，
// 不读取/不写回 ItemParser 的 anvilItemId（服务端 PacketCreator.java:788-790 不下发该字段）。
////////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Texture.h"
#include "../../Graphics/Text.h"

#include <cstdint>

#ifdef USE_NX
#include <nlnx/node.hpp>
#endif

namespace ms
{
	class UIAnvilDialog : public UIDragElement<PosANVILDIALOG>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::ANVILDIALOG;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		/// 打开时携带双击的现金道具槽（cashSlot）；<=0 时发包前自动从 CASH 栏找 5900000。
		explicit UIAnvilDialog(int16_t cash_slot = 0);

		void draw(float inter) const override;
		void update() override;
		// 按钮命中优先于窗口拖拽（BtClose 压在标题条内）。
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursor) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		// 从装备栏/背包拖入装备填左/右槽（契约:154-158 落点分左右）。
		bool send_icon(const Icon& icon, Point<int16_t> cursor_position) override;
		Button::State button_pressed(uint16_t buttonid) override;
		UIElement::Type get_type() const override;

		/// 侧栏入口调用：确保单例窗口存在并激活（无 cashSlot 上下文时传 0，发包前自查 CASH 栏）。
		static void ensure_open(int16_t cash_slot = 0);

	private:
		enum Buttons : uint16_t
		{
			BtOK = 1,      // 确定（校验全过后点亮，发包 + 提示）
			BtCancel = 2,  // 取消（不发包，关窗）
			BtExit = 3     // 标题条关闭（不发包）
		};

		// —— 窗口几何（契约:143 186x195；与 Synthesizing/backgrnd 原生 186x195 一致）——
		static constexpr int16_t WIN_W = 186;
		static constexpr int16_t WIN_H = 195;
		static constexpr int16_t TITLE_H = 18;           // 可拖标题条高度（原生 SubTitle 顶部装饰带）
		// BtExit 用 Synthesizing 原生钮：origin(-166,-6) 反号得左上角 (166,6)（orange-wz 实证 13x13）。
		static constexpr int16_t CLOSE_X = 166;
		static constexpr int16_t CLOSE_Y = 6;

		// 双槽命中矩形（契约:143-144，窗口内局部坐标，左开右闭）：
		// 左 skin {37,98,80,141} / 右 base {106,98,149,141}；图标基线 y=135、x 中心 42/111。
		static constexpr int16_t SLOT_SKIN_L = 37, SLOT_SKIN_T = 98, SLOT_SKIN_R = 80, SLOT_SKIN_B = 141;
		static constexpr int16_t SLOT_BASE_L = 106, SLOT_BASE_T = 98, SLOT_BASE_R = 149, SLOT_BASE_B = 141;
		static constexpr int16_t ICON_SIZE = 32;         // 装备图标绘制边长（32x32，与装备栏一致）

		// 底部按钮：Synthesizing 原生布局 = -origin（BtOk(-51,-167)→(51,167)，
		// BtCancel(-95,-167)→(95,167)），四态 40x16；见头注释资源依据。
		static constexpr int16_t BTN_OK_X = 51, BTN_OK_Y = 167;
		static constexpr int16_t BTN_CANCEL_X = 95, BTN_CANCEL_Y = 167;

		// Effect 装饰动画：Effect/0..11 共 12 帧（orange-wz 实证 172x86 origin(-7,-76)）。
		static constexpr int16_t FX_FRAMES = 12;
		// 帧间隔 100ms（任务书 + 契约:139 口径）；资源节点实测 delay=120ms，
		// 按任务书取 100ms（差 20ms 肉眼不可辨），证据与取舍见 cpp update 注释。
		static constexpr uint16_t FX_DELAY_MS = 100;

		// —— 一个选中槽 ——
		struct SlotItem
		{
			bool filled = false;
			int8_t inv_type = 0;      // InventoryType::Id：-1 = EQUIPPED（wire），其余为正
			int16_t slot = 0;         // wire 槽（已穿戴为负；背包为正）
			int32_t item_id = 0;
			Texture icon;
		};

		SlotItem skin;   // 左：被牺牲（外观模板来源）
		SlotItem base;   // 右：保留本体（anvilItemId 打在这一件上）

		int16_t cash_slot = 0;        // 双击带进来的现金道具槽；0 = 发包前自动查 CASH 栏
		bool result_ok = false;       // 本次 OK 校验是否通过（决定 OK 态 + 提示）
		bool has_result = false;      // 是否已有结果展示（最近一次 OK 的提示）

		Texture backgrnd;             // Synthesizing/backgrnd 186x195 origin(0,0)（原生尺寸，直接 draw 无需拉伸）
		Texture effect[FX_FRAMES];    // Synthesizing/Effect/0..11 装饰动画帧
		size_t fx_frame = 0;          // 当前动画帧
		uint32_t fx_delay = 0;        // 当前帧已持续的 update 次数（60fps → 7 次≈117ms）
		Text hint;                    // 槽位说明（皮肤/本体/校验提示）
		mutable Text skin_label;
		mutable Text base_label;

		// —— 行为 ——
		bool is_in_skin(Point<int16_t> local) const;
		bool is_in_base(Point<int16_t> local) const;
		bool button_contains(uint16_t id, Point<int16_t> local) const;
		// 四类校验（契约:159-161），全过返回 true；失败经 reason 输出中文提示 key 对应文案。
		bool validate(std::string& reason) const;
		// 用「当前选中槽」填指定槽（EquipSlot::Id / UIItemInventory 选中槽）。
		bool fill_from_selection(SlotItem& target, Point<int16_t> local);
		void apply_packet();          // 校验 + 播音效 + 发包 + 结果提示
		void refresh_buttons();       // 校验结果 → OK disabled/normal

#ifdef USE_NX
		bool has_assets = false;      // Synthesizing.img 资源是否加载成功（失败时纯色底 + 文案降级）
#endif
	};
}
