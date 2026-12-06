//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon — 美容院造型槽窗（3 tab × 6 槽）。数据源 BeautyState（0x174 DATA）。
// 2026-11-30 按契约 docs/features/side-menu-unified-entry-2026-11/notes/
//   beauty-contract.md（304 行）完整重写 UI 状态机，逐条闭环
//   UI-AUDIT-2026-11-30.md §1 的 6 条差距（占位图/avatar/坐标/名字/按钮/解锁）。
// 协议 tab 索引 0=Hair / 1=Face / 2=Skin 不变（与 BeautyState/BeautyPackets 对齐）；
// 显示文案按用户拍板图4对齐为 发型/脸型/皮肤（2026-11-30 修正，原 造型/整容/发型 与截图不符）。
// 坐标来源：beauty-contract.md:137（slot x={9,138,268} y={47,204}、占位中心
//   {39,167,297}/{76,233}、按钮 {32,164,293}/{172,330} 70×19）、:192（avatar +63,+90）。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIDragElement.h"
#include "../../Graphics/Geometry.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"
#include "../../Character/Look/CharLook.h"
#include "../../Util/BeautyState.h"

#include <array>
#include <vector>
#include <string>
#include <cstdint>

namespace ms
{
	class UIBeautySalon : public UIDragElement<PosBEAUTYSALON>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::BEAUTYSALON;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIBeautySalon();

		void draw(float inter) const override;
		void update() override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		Button::State button_pressed(uint16_t buttonid) override;
		UIElement::Type get_type() const override;

	private:
		enum Buttons : uint16_t
		{
			BtClose = 1,
			BtTab0 = 10, BtTab1, BtTab2,
			BtRequest = 20,
			BtUnlock = 21,
			// 修复5：同一矩形互斥 —— !saved=Save / saved=Apply，不再双按钮并画。
			BtMain = 100,       // + slot
			BtDelete = 300,     // + slot；仅 saved 槽可点
			BtConfirmYes = 400, // 删除二次确认（等价 UIOkCancel，复用 UIWitchForest 自绘弹窗范式）
			BtConfirmNo = 401
		};

		// —— 契约坐标（beauty-contract.md:137 逐字提取；用函数避免 static constexpr 数组成员 ODR 问题）——
		static constexpr int16_t WIN_W = 397;
		static constexpr int16_t WIN_H = 370;
		static constexpr int16_t SLOT_W = 121;
		static constexpr int16_t SLOT_H = 153;
		static constexpr int16_t slot_col_x(int c) { return c == 0 ? 9 : (c == 1 ? 138 : 268); }
		static constexpr int16_t slot_row_y(int r) { return r == 0 ? 47 : 204; }
		static constexpr int16_t btn_col_x(int c) { return c == 0 ? 32 : (c == 1 ? 164 : 293); }
		static constexpr int16_t btn_row_y(int r) { return r == 0 ? 172 : 330; }
		// 第二行错位量：契约:137 只给了绝对列/行坐标，未逐字写明第二行相对第一行的 x 偏移；
		// 按审计 §1.3「错位蜂窝」+ 任务约定的 x+16 量级实现，见 .cpp slot_origin() 注释。
		static constexpr int16_t SLOT_STAGGER_X = 16;
		// 占位图中心(39/167/297, 76/233) - slot 左上(9/138/268, 47/204) = (+30,+29)。
		static constexpr int16_t PREVIEW_OFF_X = 30;
		static constexpr int16_t PREVIEW_OFF_Y = 29;
		// avatar 绘制锚点：契约:192 x=slot.left+63, y=slot.top+90。
		static constexpr int16_t AVATAR_OFF_X = 63;
		static constexpr int16_t AVATAR_OFF_Y = 90;
		static constexpr int16_t BTN_W = 70;
		static constexpr int16_t BTN_H = 19;
		static constexpr int16_t TAB_X0 = 8;
		static constexpr int16_t TAB_Y = 24;
		static constexpr int16_t TAB_W = 43;
		static constexpr int32_t BEAUTY_ITEM_ID = 5920000; // 契约 §5：解锁道具 id

		int32_t tab = 0;

		void rebuild();                 // 重建按钮/名字/avatar（tab、DATA、确认态变化时）
		void rebuild_avatars();         // 修复2：每槽一个 CharLook，按 slot(tab,i) 覆写
		void refresh_names();           // 修复4：String/Eqp.img 名字 + 自适应字号
		uint64_t look_hash() const;     // 玩家外观 id 元组 hash，变化触发 avatar 重建
		Point<int16_t> slot_origin(int i) const;

		// —— 原生精灵 ——
		Texture backgrnd;      // beautyRoom/backgrnd（含烤字标题「美容室」）
		Texture slotNormal;    // Slot/layer:slot
		Texture slotLocked;    // Slot/disableSlot（修复1：锁定灰罩；layer:unavailableSlot 兜底）
		Texture closeBtn;      // BtClose/normal/0
		Texture deleteBtn;     // Slot/button:Delete/normal/0
		std::array<Texture, 3> tabNormal;    // tab:Tab/normal/{0,1,3}
		std::array<Texture, 3> tabSelected;  // tab:Tab/selected/{0,1,3}
		// 修复5：四态贴图 [tab][Button::State 0..3] = normal/disabled/mouseOver/pressed
		std::array<std::array<Texture, 4>, 3> applyBtn;
		std::array<std::array<Texture, 4>, 3> saveBtn;
		// 修复1：预览框按 tab 的 enable/disable 两套
		std::array<Texture, 3> previewEnable;  // Slot/enableHM|FM|SM
		std::array<Texture, 3> previewDisable; // Slot/disableHM|FM|SM

		// 修复2：每槽一个 avatar 预览
		std::array<CharLook, 6> avatars;
		std::array<bool, 6> avatar_valid{};
		uint64_t last_look_hash = 0;

		// 修复4：每槽名字（Hair/Face 有，Skin 跳过）
		std::array<Text, 6> slot_names;
		std::array<Point<int16_t>, 6> slot_name_pos;

		// 修复5：Delete 二次确认态（等价 UIWitchForest::show_popup）
		bool confirm_delete = false;
		int pending_delete_slot = -1;

		bool has_native = false;
		mutable std::vector<Text> row_texts; // 兼容旧信息行（当前未使用，保留字段避免 ABI 抖动）
		mutable std::vector<Point<int16_t>> row_pos;
		Text info;
		// 图4顶部预览尺寸标识「120x120」（用户拍板验收项 4）：原实现缺失，
		// 2026-11-30 补齐。位置在顶部信息条右侧，与 info 同一行。
		Text previewSizeText;
	};
}
