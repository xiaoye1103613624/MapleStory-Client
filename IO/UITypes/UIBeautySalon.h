//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon — 美容院造型槽窗（3 tab × 6 槽）。数据源 BeautyState（0x174 DATA）。
// 2026-11-30：接原生 UI —— live Data/UI/New.img/beautyRoom 全套精灵（背景/tab/
// 槽位/锁头/应用保存/删除/关闭/头像预览帧）替换旧 ColorBox+Text+AreaButton。
// 协议 tab 索引保持 0=Hair / 1=Face / 2=Skin 不变（与 BeautyState/BeautyPackets 对齐），
// 仅显示文案按参考端重映射为 造型/整容/发型。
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
			BtSave = 100,    // + slot
			BtApply = 200,   // + slot
			BtDelete = 300   // + slot
		};

		// 原生底板 397×370；槽位 121×153，3 列 × 2 行。
		static constexpr int16_t WIN_W = 397;
		static constexpr int16_t WIN_H = 370;
		static constexpr int16_t SLOT_W = 121;
		static constexpr int16_t SLOT_H = 153;
		static constexpr int16_t SLOT_X0 = 10;
		static constexpr int16_t SLOT_Y0 = 45;
		static constexpr int16_t SLOT_GAP_X = 121;
		static constexpr int16_t SLOT_GAP_Y = 155;
		static constexpr int16_t TAB_X0 = 8;
		static constexpr int16_t TAB_Y = 24;

		int32_t tab = 0;
		void rebuild();

		// 原生精灵
		Texture backgrnd;      // beautyRoom/backgrnd（含烤字标题「美容室」）
		Texture slotNormal;    // Slot/layer:slot
		Texture slotLocked;    // Slot/layer:unavailableSlot
		Texture closeBtn;      // BtClose/normal/0
		std::array<Texture, 3> tabNormal;    // tab:Tab/normal/{0,1,3}
		std::array<Texture, 3> tabSelected;  // tab:Tab/selected/{0,1,3}
		// 每 tab 的应用/保存按钮（95×24 四态，简化取 normal 贴图 + MapleButton 态）
		std::array<Texture, 3> applyBtn;
		std::array<Texture, 3> saveBtn;
		std::array<Texture, 3> applyBtnDisabled;  // 未解锁格仍显示按钮（disabled 态）
		std::array<Texture, 3> saveBtnDisabled;
		Texture deleteBtn;     // Slot/button:Delete/normal/0
		// 2026-11-30：角色头像预览（第一解锁格画玩家 CharLook 头部）。
		CharLook avatar_look;
		bool has_avatar_look = false;
		// 头像预览框（enableHM/FM/SM，60×66）——按 tab 显示对应预览背景；
		// 实际角色头像需 CharLook 集成，本轮以预览框 + 文本 id 占位。
		std::array<Texture, 3> previewFrame;

		bool has_native = false;
		mutable std::vector<Text> row_texts;
		mutable std::vector<Point<int16_t>> row_pos;
		Text info;
	};
}
