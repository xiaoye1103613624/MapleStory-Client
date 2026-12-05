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

#include "../UIDragElement.h"

#include "../Components/Textfield.h"

#include "../../Graphics/SpecialText.h"

namespace ms
{
	class UINotice : public UIDragElement<PosNOTICE>
	{
	public:
		static constexpr Type TYPE = UIElement::Type::NOTICE;
		static constexpr bool FOCUSED = true;
		static constexpr bool TOGGLED = false;

	protected:
		enum NoticeType : uint8_t
		{
			YESNO,
			ENTERNUMBER,
			OK
		};

		UINotice(std::string message, NoticeType type, Text::Alignment alignment);
		UINotice(std::string message, NoticeType type);

		void draw(bool textfield) const;

		// 多分辨率：视口变化时按新屏幕居中重锚（弹窗族 UINotice/UIYesNo/UIEnterNumber/UIOk）。
		void update_screen(int16_t new_width, int16_t new_height) override;

	protected:
		// Notice3/4 三段式（t + N×c + s）布局辅助，供派生类定位按钮/输入框。
		// 用三段式替换原来缺失于 live 的 Notice6（c_box/box/box2/s_box）。
		int16_t panel_bottom() const;
		int16_t button_row_y() const;
		// 2026-12-04 五项审计⑥：输入框在 s 段内垂直居中的统一几何。
		// UIEnterNumber / UIEnterString 共用，避免同类弹窗一个居中一个固定偏移。
		// field_h=16（A11M 输入框实测行高），下限 panel_bottom() 防负偏移。
		int16_t field_row_y() const;
		int16_t box_width() const;

	private:
		Texture top;
		Texture center;
		Texture bottom;
		int16_t center_tiles;
		Text question;
		// OK tip：IDA sub_9929DD→Draw sub_99311B duration=1000 用 font style 19 白字 + style 20 描边 #355A84（A12）。
		OutlinedText tip_question;
		int16_t height;
		NoticeType type;
		Text::Alignment alignment;
	};

	class UIYesNo : public UINotice
	{
	public:
		UIYesNo(std::string message, std::function<void(bool yes)> yesnohandler, Text::Alignment alignment);
		UIYesNo(std::string message, std::function<void(bool yes)> yesnohandler);

		void draw(float alpha) const override;

		void send_key(int32_t keycode, bool pressed, bool escape) override;

		UIElement::Type get_type() const override;

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		enum Buttons : int16_t
		{
			YES, NO
		};

		std::function<void(bool yes)> yesnohandler;
	};

	class UIEnterNumber : public UINotice
	{
	public:
		UIEnterNumber(std::string message, std::function<void(int32_t number)> numhandler, int32_t max, int32_t quantity);

		void draw(float alpha) const override;
		void update() override;

		Cursor::State send_cursor(bool pressed, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;

		UIElement::Type get_type() const override;

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		void handlestring(std::string numstr);

		enum Buttons : int16_t
		{
			OK, CANCEL
		};

		std::function<void(int32_t number)> numhandler;
		Textfield numfield;
		int32_t max;
	};

	// 物理键盘输名/公告对话框（Notice4 + Textfield）。
	// SoftKey 口径：禁止 SoftKeyboard.img；对位 Angel CUtilDlgEx INPUT_STR。
	class UIEnterString : public UINotice
	{
	public:
		UIEnterString(std::string message, std::function<void(std::string text)> handler,
			size_t limit = 12, bool accept_unicode = true);

		void draw(float alpha) const override;
		void update() override;

		Cursor::State send_cursor(bool pressed, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;

		UIElement::Type get_type() const override;

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		void handlestring(std::string text);

		enum Buttons : int16_t
		{
			OK, CANCEL
		};

		std::function<void(std::string)> strhandler;
		Textfield strfield;
		size_t maxlen = 12;
	};

	class UIOk : public UINotice
	{
	public:
		static constexpr Type TYPE = UIElement::Type::NOTICE_OK; // 2026-12-05
		UIOk(std::string message, std::function<void(bool ok)> okhandler);

		void draw(float alpha) const override;

		void send_key(int32_t keycode, bool pressed, bool escape) override;

		UIElement::Type get_type() const override;

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		enum Buttons : int16_t
		{
			OK
		};

		std::function<void(bool ok)> okhandler;
	};
}