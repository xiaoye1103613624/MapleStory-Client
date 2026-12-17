//////////////////////////////////////////////////////////////////////////////////
// UIBeautySalon — 皇家美容院（UI/RoyalSalon.img 真实 083 素材整套）。
// 窗口 593×600，Config 权威：5 列×4 行=20 槽/页，翻页按钮，3 tab（脸型/发型/皮肤）。
// 协议 tab：0=Hair / 1=Face / 2=Skin（BeautyState/BeautyPackets 不变）；
//   RoyalSalon Tab 素材 0=脸型、1=发型，皮肤为新绘制节点 2；显示顺序按 Config（脸型 5,23 / 发型 39,23 / 皮肤 73,23）。
// 数据源 BeautyState（0x174 DATA，capacity 服务端配置 0..60，缩容只取 max）。
// 角色/人偶/下拉框不重绘（用现成素材/逻辑）。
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
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void remove_cursor() override;
		UIElement::Type get_type() const override;

	private:
		// RoyalSalon Config 权威坐标（左上角原点）
		static constexpr int16_t WIN_W = 593;
		static constexpr int16_t WIN_H = 600;
		static constexpr int16_t COLS = 5;
		static constexpr int16_t ROWS = 4;
		static constexpr int16_t PAGE_SLOTS = COLS * ROWS; // 20
		static constexpr int16_t GRID_X0 = 9;
		static constexpr int16_t GRID_Y0 = 49;
		static constexpr int16_t GRID_STEP_X = 116;
		static constexpr int16_t GRID_STEP_Y = 128;
		static constexpr int16_t SLOT_W = 110;
		static constexpr int16_t SLOT_H = 125;
		// slot 内相对坐标（Config.slot）
		static constexpr int16_t AVATAR_FOOT_X = 60;
		static constexpr int16_t AVATAR_FOOT_Y = 78;
		static constexpr int16_t NAME_X = 5;
		static constexpr int16_t NAME_Y = 87;
		static constexpr int16_t NAME_W = 100;
		static constexpr int16_t APPLY_X = 25;
		static constexpr int16_t APPLY_Y = 105;
		static constexpr int16_t APPLY_W = 60;
		static constexpr int16_t APPLY_H = 17;
		static constexpr int16_t EMPTY_MASK_X = 4;
		static constexpr int16_t EMPTY_MASK_Y = 87;
		// tab 显示位（Config：脸型 5,23 / 发型 39,23 / 皮肤 73,23），各 34×19
		static constexpr int16_t TAB_X0 = 5;
		static constexpr int16_t TAB_Y = 23;
		static constexpr int16_t TAB_STEP = 34;
		static constexpr int16_t TAB_W = 34;
		static constexpr int16_t TAB_H = 19;
		// 页脚（Config）
		static constexpr int16_t COUNT_X = 12, COUNT_Y = 565;
		static constexpr int16_t PAGE_X = 261, PAGE_Y = 565;
		static constexpr int16_t PREV_X = 196, PREV_Y = 566;
		static constexpr int16_t NEXT_X = 339, NEXT_Y = 566;
		static constexpr int16_t OUTFIT_X = 500, OUTFIT_Y = 568;
		static constexpr int16_t SEARCH_X = 371, SEARCH_Y = 24;
		static constexpr int16_t CLOSE_X = 574, CLOSE_Y = 4;
		static constexpr int32_t BEAUTY_ITEM_ID = 5920000;

		enum Buttons : uint16_t
		{
			BtClose = 1,
			BtTab0 = 10, BtTab1, BtTab2,   // 显示序：脸型/发型/皮肤
			BtPrev = 20, BtNext,
			BtOn = 30, BtOff,
			BtMain = 100,       // + visible slot index (0..PAGE_SLOTS-1)，应用造型
			BtConfirmYes = 400,
			BtConfirmNo = 401
		};

		// 显示序号 -> 协议 tab（0=Hair/1=Face/2=Skin）
		int32_t display_to_protocol(int32_t displayTab) const;
		// 显示序号 -> 素材 tab 节点索引（脸型=0/发型=1/皮肤=2）
		int32_t display_to_art(int32_t displayTab) const;

		int32_t tab = 0;            // 显示序：0=脸型 1=发型 2=皮肤
		int32_t page = 0;           // 当前页（20 槽/页）
		int32_t max_page() const;   // ceil(capacity/20)-1
		void rebuild();
		void rebuild_avatars();
		void refresh_names();
		uint64_t look_hash() const;
		Point<int16_t> slot_origin(int pageIndex) const;
		int32_t slot_at(int pageIndex) const; // 全局槽号 = page*20 + pageIndex

		int32_t last_map_id = -1;
		bool confirm_apply = false;
		int pending_apply_slot = -1;

		// —— RoyalSalon 原生精灵 ——
		Texture backgrnd;      // 593×600（4×5 槽位框已烘焙）
		std::array<Texture, 3> tabEnabled;   // 选中（粉底白字），索引=display
		std::array<Texture, 3> tabDisabled;  // 未选（灰底灰字）
		std::array<Texture, 4> applyFaceStates;  // BtApplyFace 四态
		std::array<Texture, 4> applyHairStates;  // BtApplyHair 四态
		std::array<Texture, 4> onStates;         // BtOn 恢复现状
		std::array<Texture, 4> offStates;        // BtOff 原型
		std::array<Texture, 4> prevStates;       // BtPrev 上一页
		std::array<Texture, 4> nextStates;       // BtNext 下一页
		std::array<Texture, 4> closeStates;      // BtClose
		Texture slotHM;        // 空槽女头占位 43×48
		Texture slotFM;        // 空槽脸占位 39×46
		Texture noticeBg;      // 确认框底 Notice3
		std::array<Texture, 4> okStates;      // BtOK2 确认按钮（47×19）
		std::array<Texture, 4> cancelStates;  // BtCancel2 取消按钮

		// 一屏 20 个 avatar（只渲染可见页）
		std::array<CharLook, PAGE_SLOTS> avatars;
		std::array<bool, PAGE_SLOTS> avatar_valid{};
		uint64_t last_look_hash = 0;

		std::array<Text, PAGE_SLOTS> slot_names;
		std::array<Point<int16_t>, PAGE_SLOTS> slot_name_pos;

		bool has_native = false;
		Text info;             // 页脚 count 文案
		Text pageText;         // 页脚 page 文案
		Text searchText;       // 搜索框提示文字（不实现搜索逻辑，仅显示）
	};
}
