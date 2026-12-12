//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																				//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.											//
//																				//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of				//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the				//
//	GNU Affero General Public License for more details.							//
//																				//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "UIState.h"

#include "Components/EquipTooltip.h"
#include "Components/ItemTooltip.h"
#include "Components/MapTooltip.h"
#include "Components/SkillTooltip.h"
#include "Components/TextTooltip.h"

#include "../Character/CharStats.h"

namespace ms
{
	class UIStateGame : public UIState
	{
	public:
		UIStateGame();

		void draw(float inter, Point<int16_t> cursor) const override;
		void update() override;

		void doubleclick(Point<int16_t> pos) override;
		void rightclick(Point<int16_t> pos) override;
		void send_key(KeyType::Id type, int32_t action, bool pressed, bool escape) override;
		Cursor::State send_cursor(Point<int16_t> cursor_position, Cursor::State cursor_state) override;
		void send_scroll(double yoffset) override;
		void send_close() override;
		// Esc 通用兜底：关闭最上层 active 功能窗（排除常驻 HUD），返回是否关闭成功。
		bool close_top_window() override;

		void drag_icon(Icon* icon) override;
		void remove_icon() override;
		void remove_icon_if(Icon* from) override;
		/// ThemePack: rebuild StatusBar + ChatBar for the active ui.theme (runtime, no restart).
		void apply_hud_theme();
		void clear_tooltip(Tooltip::Parent parent) override;
		void show_equip(Tooltip::Parent parent, int16_t slot) override;
		// 2026-12-02：同槽双装备 tooltip 入口（按 EquipSlot::Id 部位，内部判 cash+普通）。
		void show_equip_slot(Tooltip::Parent parent, int16_t slot) override;
		void show_item(Tooltip::Parent parent, int32_t itemid) override;
		void show_skill(Tooltip::Parent parent, int32_t skill_id, int32_t level, int32_t masterlevel, int64_t expiration) override;
		void show_text(Tooltip::Parent parent, std::string text) override;
		void show_map(Tooltip::Parent parent, std::string title, std::string description, int32_t mapid, bool bolded, bool portal,
			const std::vector<MapTooltipPlayer>& players = {}) override;

		Iterator pre_add(UIElement::Type type, bool toggled, bool focused);
		void remove(UIElement::Type type) override;
		void bring_to_front(UIElement::Type type) override;
		UIElement* get(UIElement::Type type) override;
		UIElement* get_front(std::list<UIElement::Type> types) override;
		UIElement* get_front(Point<int16_t> cursor_position) override;
		/// 当前焦点窗存在且 active（目录/界面气球等）。UI::send_key 的回车分支
		/// 用它做「焦点窗优先于 chatbar」的判断。
		bool has_active_focused();

	private:
		const CharStats& stats;

		/// 焦点自愈：目录/界面气球关闭后再次打开走 `makeactive()` 复用实例，
		/// 不经过 pre_add，focused 标志丢失 —— 方向键随 KeyType::Id::ACTION
		/// 绑定穿透成玩家动作（按上下键角色趴下）。focused 已空但气球 active
		/// 时恢复指向；has_active_focused 与 send_key 开头都要调。
		void heal_balloon_focus();

		bool drop_icon(const Icon& icon, Point<int16_t> cursor_position);
		// remove_icon() 已提升为 public override（UIState.h:54 → UIStateGame.h:50），
		// 供 UI::remove_icon() 门面在关闭拖拽来源窗时清全局 draggedicon（UAF 根治）。
		void remove_cursors();
		void remove_cursor(UIElement::Type type);

		template <class T, typename...Args>
		void emplace(Args&& ...args);

		EnumMap<UIElement::Type, UIElement::UPtr, UIElement::Type::NUM_TYPES> elements;
		bool removing = false;  // 2026-11-30：remove 重入守卫，断 deactivate↔remove 递归
		std::list<UIElement::Type> elementorder;
		UIElement::Type focused;
		UIElement* dragged;

		EquipTooltip eqtooltip;
		EquipTooltip eqtooltip_under; // 2026-12-02：同槽双装备 tooltip 下件（普通装）
		bool dual_equip_tooltip = false;
		ItemTooltip ittooltip;
		SkillTooltip sktooltip;
		TextTooltip tetooltip;
		MapTooltip matooltip;
		Optional<Tooltip> tooltip;
		// 2026-12-09: 装备tooltip需画原件(Optional<Tooltip>切片会丢drawn_height)。
		bool equip_tooltip_active = false;
		Tooltip::Parent tooltipparent;

		Optional<Icon> draggedicon;

		// 方案 A（2026-11-22）：已删除本端自研的 macro_sticky 点击黏住态。
		// Angel/MinMS/192 三家原生均为 DragDrop（按住拖、松手落），无黏住态。

		std::map<Icon::IconType, UIElement::Type> icon_map =
		{
			{ Icon::IconType::NONE,			UIElement::Type::NONE			},
			{ Icon::IconType::SKILL,		UIElement::Type::SKILLBOOK		},
			{ Icon::IconType::EQUIP,		UIElement::Type::EQUIPINVENTORY	},
			{ Icon::IconType::ITEM,			UIElement::Type::ITEMINVENTORY	},
			{ Icon::IconType::KEY,			UIElement::Type::KEYCONFIG		},
			{ Icon::IconType::NUM_TYPES,	UIElement::Type::NUM_TYPES		}
		};

		int16_t VWIDTH;
		int16_t VHEIGHT;
	};
}