////////////////////////////////////////////////////////////////////////////////
//  UIHexaMatrix 实现 — 见 .h
////////////////////////////////////////////////////////////////////////////////
#include "UIHexaMatrix.h"

#include "../../Gameplay/Stage.h"
#include "../../Data/SkillData.h"
#include "../UI.h"
#include "../Components/AreaButton.h"
#include "HexaState.h"
#include "../../Net/Packets/HexaPackets.h"

#include <algorithm>

namespace ms
{
	UIHexaMatrix::UIHexaMatrix()
	{
		nl::node ui = nl::nx::UI["HexaMatrixUI.img"];
		nl::node main = ui["main"];
		if (main)
		{
			if (main["backgrnd"]) backgrnd = Texture(main["backgrnd"]);
			nl::node t = main["tab:mainTab"];
			if (t)
			{
				if (t["selected"]["0"]) tab_sel[0] = Texture(t["selected"]["0"]);
				if (t["selected"]["1"]) tab_sel[1] = Texture(t["selected"]["1"]);
				if (t["normal"]["0"]) tab_nor[0] = Texture(t["normal"]["0"]);
				if (t["normal"]["1"]) tab_nor[1] = Texture(t["normal"]["1"]);
			}
		}
		nl::node sk = ui["hexaSkill"];
		if (sk && sk["backgrndAni"]["0"]) skill_bg = Texture(sk["backgrndAni"]["0"]);
		nl::node st = ui["hexaStat"];
		if (st && st["backgrnd"]) stat_bg = Texture(st["backgrnd"]);
		has_bg = static_cast<bool>(backgrnd);

		// 页签按钮（按 WZ tab:mainTab lt/rb：lt(20,46) rb(384,87)）
		buttons[BT_TAB_SKILL] = std::make_unique<AreaButton>(Point<int16_t>(20, 46), Point<int16_t>(182, 41));
		buttons[BT_TAB_STAT] = std::make_unique<AreaButton>(Point<int16_t>(202, 46), Point<int16_t>(182, 41));
		buttons[BT_CLOSE] = std::make_unique<AreaButton>(Point<int16_t>(WIN_W - 40, 6), Point<int16_t>(28, 28));

		// 激活/强化按钮（置于核心页底部，坐标为槽内下方空区）。
		buttons[BT_ACTIVATE] = std::make_unique<AreaButton>(Point<int16_t>(40, WIN_H - 62), Point<int16_t>(90, 26));
		buttons[BT_ENFORCE] = std::make_unique<AreaButton>(Point<int16_t>(140, WIN_H - 62), Point<int16_t>(90, 26));

		hint = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE,
			u8"HEXA 矩阵（6转）：点六边形槽选中，激活/强化按钮操作；Esc 关闭");
		status = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW, u8"");

		// UIElement 基类：构造时给默认位置与尺寸（居中交由 UI 布局，拖动非必需）。
		position = Point<int16_t>(120, 60);
		dimension = Point<int16_t>(WIN_W, WIN_H);
		active = true;

		rebuild_skills();
	}

	void UIHexaMatrix::rebuild_skills()
	{
		hexa_skills.clear();
		auto& state = HexaState::get();
		if (!state.skills.empty())
		{
			// 服务端下发的 HEXA 核心技能（含 level/enabled）优先。
			for (const auto& e : state.skills)
				if (e.level > 0)
					hexa_skills.push_back(e.skill_id);
		}
		else
		{
			// 兜底：服务端未下发时用玩家已学6转技能（简化版此前形态）。
			auto& pb = Stage::get().get_player().get_skills();
			hexa_skills = pb.collect_hexaskills();
		}
	}

	void UIHexaMatrix::refresh_status()
	{
		auto& state = HexaState::get();
		std::string text;
		if (state.msg_seq != last_msg_seq)
		{
			last_msg_seq = state.msg_seq;
			text = "HEXA 消息 type=" + std::to_string(state.last_type)
				+ " code=" + std::to_string(state.last_msg_type);
		}
		if (state.result_seq != last_result_seq)
		{
			last_result_seq = state.result_seq;
			text = state.last_result == 0 ? "操作成功" : "操作失败 code=" + std::to_string(state.last_result);
		}
		if (!text.empty())
			status = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW, text);
	}

	void UIHexaMatrix::update()
	{
		// 按 HexaState 的 seq 增量重建（仿 UIVMatrix），避免每帧全量重建。
		auto& state = HexaState::get();
		if (state.info_seq != last_info_seq)
		{
			last_info_seq = state.info_seq;
			rebuild_skills();
		}
		refresh_status();
	}

	void UIHexaMatrix::draw(float inter) const
	{
		if (has_bg)
			backgrnd.draw(position);
		if (tab == 0)
		{
			if (skill_bg) skill_bg.draw(position);
			// 六边形槽：把已学6转技能icon画在 skillPos 六槽（超出6个只画前6）。
			for (size_t i = 0; i < hexa_skills.size() && i < 6; ++i)
			{
				const Texture& tex = SkillData::get(hexa_skills[i]).get_icon(SkillData::Icon::NORMAL);
				if (tex.is_valid())
					tex.draw(position + Point<int16_t>(SLOT_X[i], SLOT_Y[i]));
			}
		}
		else
		{
			if (stat_bg) stat_bg.draw(position);
		}
		// 页签贴图
		for (int i = 0; i < 2; ++i)
		{
			const Texture& t = (i == tab) ? (tab_sel[i] ? tab_sel[i] : tab_nor[i]) : tab_nor[i];
			if (t) t.draw(position + Point<int16_t>(20 + i * 182, 46));
		}
		hint.draw(position + Point<int16_t>(20, WIN_H - 24));
		status.draw(position + Point<int16_t>(20, WIN_H - 46));
	}

	void UIHexaMatrix::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape)
			UI::get().remove(TYPE);
	}

	Button::State UIHexaMatrix::button_pressed(uint16_t buttonid)
	{
		switch (buttonid)
		{
		case BT_TAB_SKILL: tab = 0; return Button::State::PRESSED;
		case BT_TAB_STAT:  tab = 1; return Button::State::PRESSED;
		case BT_CLOSE:     UI::get().remove(TYPE); return Button::State::PRESSED;
		case BT_ACTIVATE:
		case BT_ENFORCE:
		{
			if (selected_index < 0 || static_cast<size_t>(selected_index) >= hexa_skills.size())
				return Button::State::NORMAL;
			const int32_t skill_id = hexa_skills[selected_index];
			if (buttonid == BT_ACTIVATE)
				HexaMatrixOperationPacket::activate(skill_id).dispatch();
			else
				HexaMatrixOperationPacket::enforce(skill_id, 1).dispatch();
			return Button::State::PRESSED;
		}
		}
		return Button::State::NORMAL;
	}

	Cursor::State UIHexaMatrix::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 核心页：点六边形槽选中（记录索引，供激活/强化发包）。
		if (tab == 0 && clicked)
		{
			const Point<int16_t> local = cursorpos - position;
			for (size_t i = 0; i < hexa_skills.size() && i < 6; ++i)
			{
				const Point<int16_t> slot(SLOT_X[i], SLOT_Y[i]);
				if (local.x() >= slot.x() && local.x() <= slot.x() + 32
					&& local.y() >= slot.y() && local.y() <= slot.y() + 32)
				{
					selected_index = static_cast<int32_t>(i);
					break;
				}
			}
		}
		return UIElement::send_cursor(clicked, cursorpos);
	}

	UIElement::Type UIHexaMatrix::get_type() const
	{
		return TYPE;
	}
}
