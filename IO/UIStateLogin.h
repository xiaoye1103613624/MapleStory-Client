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

#include <vector>

#include "../../Net/Login.h"

#include "Components/TextTooltip.h"

namespace ms
{
	class UIStateLogin : public UIState
	{
	public:
		UIStateLogin();

		void draw(float inter, Point<int16_t> cursor) const override;
		void update() override;

		void doubleclick(Point<int16_t> pos) override;
		void rightclick(Point<int16_t>) override {}
		void send_key(KeyType::Id type, int32_t action, bool pressed, bool escape) override;
		Cursor::State send_cursor(Point<int16_t> cursor_position, Cursor::State cursor_state) override;
		void send_scroll(double) override {}
		void send_close() override;

		void drag_icon(Icon*) override {}
		void remove_icon() override {}
		void remove_icon_if(Icon*) override {}
		void clear_tooltip(Tooltip::Parent parent) override;
		void show_equip(Tooltip::Parent, int16_t) override {}
		void show_equip_slot(Tooltip::Parent, int16_t) override {}
		void show_item(Tooltip::Parent, int32_t) override {}
		void show_skill(Tooltip::Parent, int32_t, int32_t, int32_t, int64_t) override {}
		void show_text(Tooltip::Parent parent, std::string text) override;
		void show_map(Tooltip::Parent, std::string, std::string, int32_t, bool, bool,
			const std::vector<MapTooltipPlayer>& = {}) override {}

		// VIEW_ALL_CHAR 累积缓冲：由 ViewAllCharHandler 填充（按世界收集角色列表），
		// 由 UIViewAllChar（view-all-char todo 落地）消费后展示。
		struct ViewAllCharWorld
		{
			uint8_t worldid;
			bool use_pic;
			std::vector<CharEntry> chars;
		};
		static std::vector<ViewAllCharWorld> viewall_worlds;
		static bool viewall_ready;
		/// 概览包下发的世界总数；详情包收齐到该数时触发 UIViewAllChar 展示。
		static int32_t viewall_expected_worlds;

		Iterator pre_add(UIElement::Type type, bool toggled, bool focused) override;
		void post_add(UIElement::Type type, UIElement* element) override;
		void activate_after_transition(UIElement::Type type) override;
		void remove(UIElement::Type type) override;
		UIElement* get(UIElement::Type type) override;
		UIElement* get_front();
		UIElement* get_front(std::list<UIElement::Type> types) override;
		UIElement* get_front(Point<int16_t> cursor_position) override;

	private:
		void remove_cursor(UIElement::Type type);
		static bool is_step_window(UIElement::Type type);

		template <class T, typename...Args>
		void emplace(Args&& ...args);

		EnumMap<UIElement::Type, UIElement::UPtr, UIElement::Type::NUM_TYPES> elements;
		UIElement::Type focused;
		// 补间结束后需要激活的步进窗口（LOGIN/WORLDSELECT/CHARSELECT/...）。
		UIElement::Type pending_activation = UIElement::Type::NONE;

		// VIEWALLCHAR 独占显示时被失活的下层窗口；窗口关闭后由 update() 恢复。
		std::vector<UIElement::Type> viewall_hidden;

		// 用于检测视口变化，向登录弹窗广播 update_screen（与 UIStateGame 对齐）。
		int16_t VWIDTH;
		int16_t VHEIGHT;

		TextTooltip tetooltip;
		Optional<Tooltip> tooltip;
		Tooltip::Parent tooltipparent;
	};
}