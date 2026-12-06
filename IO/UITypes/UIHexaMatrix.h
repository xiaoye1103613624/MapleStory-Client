////////////////////////////////////////////////////////////////////////////////
//  UIHexaMatrix — 6转 HEXA 矩阵窗（TMS282 HexaMatrixUI.img）
//
//  资源：nl::nx::UI["HexaMatrixUI.img"]：
//        main/backgrnd（862x624）、main/tab:mainTab（两页签）、
//        hexaSkill/backgrndAni/0（核心页）、hexaStat/backgrnd（属性页）。
//  数据：从 skillbook.collect_hexaskills() 动态发现已学6转技能
//        （H1尾号1500 + H2尾号1502/1503/1504/1505/1507，TSV权威），
//        六边形槽显示其实体 icon（Skill/114.img/skill/1141500|1141502/icon）。
//  协议：交互（激活/强化）预留——服务端 HEXA 核心列表下发尚未在 s9 实现，
//        本窗先做视觉与只读展示，按钮发包接口留空（不伪造协议）。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../UIElement.h"
#include "../../Character/Skillbook.h"

#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"

#include <cstdint>
#include <vector>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	class UIHexaMatrix : public UIElement
	{
	public:
		static constexpr Type TYPE = UIElement::Type::HEXAMATRIX;
		static constexpr bool FOCUSED = false;
		static constexpr bool TOGGLED = true;

		UIHexaMatrix();

		void draw(float inter) const override;
		void update() override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		Button::State button_pressed(uint16_t buttonid) override;
		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		UIElement::Type get_type() const override;

	private:
		enum Buttons : uint16_t
		{
			BT_TAB_SKILL = 0,   // HEXA核心页
			BT_TAB_STAT = 1,    // HEXA属性页
			BT_CLOSE = 2,
			BT_ACTIVATE = 3,    // 激活选中核心（type 0）
			BT_ENFORCE = 4,     // 强化选中核心（type 1）
		};

		// 六边形槽位坐标（TMS282 HexaMatrixUI.img hexaSkill/slotPos，skill 6槽）
		static constexpr int16_t SLOT_X[6] = { 204, 134, 169, 99, 134, 64 };
		static constexpr int16_t SLOT_Y[6] = { 181, 181, 121, 121, 61, 61 };
		static constexpr int16_t WIN_W = 822;
		static constexpr int16_t WIN_H = 507;

		uint8_t tab = 0;   // 0=核心 1=属性
		Texture backgrnd;
		Texture tab_sel[2];
		Texture tab_nor[2];
		Texture skill_bg;
		Texture stat_bg;
		bool has_bg = false;

		std::vector<int32_t> hexa_skills;  // 已学6转技能id（兜底）
		uint32_t last_info_seq = 0;
		uint32_t last_msg_seq = 0;
		uint32_t last_result_seq = 0;
		int32_t selected_index = -1;       // 当前选中的核心槽（点击六边形槽设置）
		Text hint;
		Text status;                       // 操作反馈（成功/失败/碎片数）

		void rebuild_skills();
		void refresh_status();             // 按 HexaState 的 msg/result seq 更新反馈
	};
}
