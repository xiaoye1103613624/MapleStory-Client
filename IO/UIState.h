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

#include "Keyboard.h"
#include "UIElement.h"

#include "Components/Tooltip.h"

#include <list>

namespace ms
{
	class UIState
	{
	public:
		using Iterator = EnumMap<UIElement::Type, std::unique_ptr<UIElement>, UIElement::Type::NUM_TYPES>::iterator;

		virtual ~UIState() {}

		virtual void draw(float inter, Point<int16_t> cursor) const = 0;
		virtual void update() = 0;

		virtual void doubleclick(Point<int16_t> pos) = 0;
		virtual void rightclick(Point<int16_t> pos) = 0;
		virtual void send_key(KeyType::Id type, int32_t action, bool pressed, bool escape) = 0;
		virtual Cursor::State send_cursor(Point<int16_t> cursor_position, Cursor::State cursor_state) = 0;
		virtual void send_scroll(double yoffset) = 0;
		virtual void send_close() = 0;
		// 四源深核 2026-11-24：Esc 通用兜底——关闭最上层的 active 功能窗
		// （不含常驻 HUD）。返回 true 表示确实关掉了一个窗，UI::send_key 据此
		// 决定是否还要落到全局主菜单/退出确认。基类默认 false。
		virtual bool close_top_window() { return false; }

		virtual void drag_icon(Icon* icon) = 0;
		// 2026-12-01 UAF 根治：对称 drag_icon 的清理入口。关闭拖拽来源窗时
		// 由 UI::remove_icon() 调用，清掉 UIStateGame::draggedicon 中指向
		// 即将析构窗口 Icon 的裸指针（Optional<Icon> 只存指针，无生命周期管理）。
		virtual void remove_icon() = 0;
		/// 仅当当前 draggedicon 指针 == from 时清除，避免误清其它来源的拖拽图标。
		virtual void remove_icon_if(Icon* from) = 0;
		virtual void clear_tooltip(Tooltip::Parent parent) = 0;
		virtual void show_equip(Tooltip::Parent parent, int16_t slot) = 0;
		virtual void show_equip_slot(Tooltip::Parent parent, int16_t slot) = 0; // 2026-12-02 双装备
		virtual void show_item(Tooltip::Parent parent, int32_t itemid) = 0;
		virtual void show_skill(Tooltip::Parent parent, int32_t skill_id, int32_t level, int32_t masterlevel, int64_t expiration) = 0;
		virtual void show_text(Tooltip::Parent parent, std::string text) = 0;
		virtual void show_map(Tooltip::Parent parent, std::string name, std::string description, int32_t mapid, bool bolded, bool portal,
			const std::vector<MapTooltipPlayer>& players = {}) = 0;

		virtual Iterator pre_add(UIElement::Type type, bool toggled, bool focused) = 0;
		// 元素构造完成后的钩子：登录态用它把步进窗口延迟到补间结束再激活。
		virtual void post_add(UIElement::Type, UIElement*) {}
		// 已存在的窗口在补间结束后再激活（用于“返回上一页”这类不重建窗口的切换）。
		virtual void activate_after_transition(UIElement::Type) {}
		// 把窗口移到绘制队列末尾（最上层）。登录态没有层级表，默认空实现。
		virtual void bring_to_front(UIElement::Type) {}
		// 回车派发：当前焦点窗存在且 active。登录态无层级表，默认 false；
		// UIStateGame 重写为真实判断（UI::send_key 的「焦点窗优先于 chatbar」）。
		// 22:20 并发会话在 UI.cpp:486 用 state->has_active_focused() 调此方法，
		// 但只在派生类声明，基类缺失导致整树 C2039 编译断链，此处补齐。
		virtual bool has_active_focused() { return false; }
		virtual void remove(UIElement::Type type) = 0;
		virtual UIElement* get(UIElement::Type type) = 0;
		virtual UIElement* get_front(std::list<UIElement::Type> types) = 0;
		virtual UIElement* get_front(Point<int16_t> cursor_position) = 0;
	};

	class UIStateNull : public UIState
	{
		void draw(float, Point<int16_t>) const override {}
		void update() override {}
		void doubleclick(Point<int16_t>) override {}
		void rightclick(Point<int16_t>) override {}
		void send_key(KeyType::Id, int32_t, bool, bool) override {}
		Cursor::State send_cursor(Point<int16_t>, Cursor::State) override { return Cursor::State::IDLE; }
		void send_scroll(double) override {}
		void send_close() override {}
		bool close_top_window() override { return false; }
		void drag_icon(Icon*) override {}
		void remove_icon() override {}
		void remove_icon_if(Icon*) override {}
		void clear_tooltip(Tooltip::Parent) override {}
		void show_equip(Tooltip::Parent, int16_t) override {}
		void show_equip_slot(Tooltip::Parent, int16_t) override {}
		void show_item(Tooltip::Parent, int32_t) override {}
		void show_skill(Tooltip::Parent, int32_t, int32_t, int32_t, int64_t) override {}
		void show_text(Tooltip::Parent, std::string) override {}
		void show_map(Tooltip::Parent, std::string, std::string, int32_t, bool, bool, const std::vector<MapTooltipPlayer>& = {}) override {}
		Iterator pre_add(UIElement::Type, bool, bool) override { return { nullptr, UIElement::Type::NUM_TYPES }; }
		void remove(UIElement::Type) override {}
		UIElement* get(UIElement::Type) override { return nullptr; }
		UIElement* get_front(std::list<UIElement::Type>) override { return nullptr; }
		UIElement* get_front(Point<int16_t>) override { return nullptr; }
	};
}