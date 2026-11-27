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
#include "Textfield.h"

#include "../UI.h"

#include <sstream>
#include <iostream>
#include <algorithm>

namespace ms
{
	Textfield::Textfield()
	{
		text = "";
	}

	Textfield::Textfield(Text::Font font, Text::Alignment alignment, Color::Name text_color, Rectangle<int16_t> b, size_t limit, int16_t marker_height) : bounds(b), limit(limit), text_shift(0, 0)
	{
		textlabel = Text(font, alignment, text_color, "", 0, false);
		composition_label = Text(font, alignment, text_color, "", 0, false);
		marker = ColorLine(marker_height, text_color, 1.0f, true);
		// [IME] 预编辑文字下划线（水平线，长度随 composition 宽度更新）。
		composition_underline = ColorLine(1, text_color, 0.8f, false);

#if LOG_LEVEL >= LOG_UI
		boundsoutline = ColorBox(bounds.width(), bounds.height(), Color::Name::RED, 0.5f);
#endif

		text = "";
		markerpos = 0;
		crypt = 0;
		state = State::NORMAL;
	}

	void Textfield::draw(Point<int16_t> position) const
	{
		draw(position, Point<int16_t>(0, 0));
	}

	void Textfield::draw(Point<int16_t> position, Point<int16_t> marker_adjust) const
	{
		Point<int16_t> absp = bounds.get_left_top();

#if LOG_LEVEL >= LOG_UI
		boundsoutline.draw(absp);
#endif

		if (state == State::DISABLED)
			return;

		absp.shift(position);

		// FreeType 以 y 为基线：矮输入槽若不下移，字形大半画在槽外，槽内只剩竖线/白线伪影。
		Point<int16_t> text_pos = absp + text_shift;

		if (text.size() > 0)
			textlabel.draw(text_pos);

		// [IME] 组合中的预编辑文字：画在光标处并加下划线（未提交，不进 text）。
		if (state == State::FOCUSED && has_composition())
		{
			const int16_t pre_x = text_pos.x() + static_cast<int16_t>(textlabel.advance(markerpos));
			composition_label.draw(Point<int16_t>(pre_x, text_pos.y()));
			const int16_t pre_w = static_cast<int16_t>(composition_label.advance(composition.size()));
			// 下划线画在文字墨迹底部（text_pos.y + ink_offset + 字高）。
			const int16_t ul_y = text_pos.y() + composition_label.ink_offset()
				+ static_cast<int16_t>(composition_label.height() - composition_label.ink_offset()) - 1;
			composition_underline.draw(DrawArgument(Point<int16_t>(pre_x, ul_y), Point<int16_t>(pre_w, 1)));
		}

		if (state == State::FOCUSED && showmarker)
		{
			// [对齐] 竖线顶 = 文字墨迹顶：让光标竖线与已输入文字同一垂直基准
			// （用户要求「名字和待输入竖线同一水平位置 = 输入框垂直居中」）。
			// text_pos 是 draw 原点，墨迹顶 = text_pos.y + ink_offset()。
			// 竖线从墨迹顶起笔、覆盖整个字形高度，两者中心天然一致，且与各窗口
			// 的 text_shift 无关，通用修复所有输入框。
			const int16_t marker_y = textlabel.ink_offset();
			Point<int16_t> mpos = text_pos + Point<int16_t>(textlabel.advance(markerpos) - 1, marker_y) + marker_adjust;

			if (crypt > 0)
				mpos.shift(1, 0);

			marker.draw(mpos);
		}
	}

	void Textfield::update()
	{
		if (state == State::DISABLED)
			return;

		elapsed += Constants::TIMESTEP;

		if (elapsed > 256)
		{
			showmarker = !showmarker;
			elapsed = 0;
		}
	}

	void Textfield::update(Point<int16_t> position, Point<int16_t> dimensions)
	{
		if (state == State::DISABLED)
			return;

		bounds = Rectangle<int16_t>(position, position + dimensions);

#if LOG_LEVEL >= LOG_UI
		boundsoutline.setwidth(bounds.width());
		boundsoutline.setheight(bounds.height());
#endif

		elapsed += Constants::TIMESTEP;

		if (elapsed > 256)
		{
			showmarker = !showmarker;
			elapsed = 0;
		}
	}

	void Textfield::set_state(State st)
	{
		if (state != st)
		{
			const State previous = state;
			state = st;

			if (state != State::DISABLED)
			{
				elapsed = 0;
				showmarker = true;
			}
			else
			{
				UI::get().remove_textfield();
			}

			if (state == State::FOCUSED)
			{
				UI::get().focus_textfield(this);
			}
			else if (previous == State::FOCUSED && state == State::NORMAL)
			{
				// Click-away / explicit blur: drop SDL text input as well.
				UI::get().remove_textfield();
			}
		}
	}

	void Textfield::set_enter_callback(std::function<void(std::string)> onr)
	{
		onreturn = onr;
	}

	void Textfield::set_key_callback(KeyAction::Id key, std::function<void(void)> action)
	{
		callbacks[key] = action;
	}

	void Textfield::set_text_callback(std::function<void(void)> action)
	{
		ontext = action;
	}

	void Textfield::send_key(KeyType::Id type, int32_t action, bool pressed)
	{
		if (pressed)
		{
			if (type == KeyType::Id::ACTION)
			{
				switch (action)
				{
					case KeyAction::Id::LEFT:
					{
						if (markerpos > 0)
						{
							// 与 BACK/DELETE 的码点对齐同口径：markerpos 是 UTF-8 字节
							// 索引（GraphicsGL::LayoutBuilder::advances 按字节记槽），
							// 左移须回退到前一个码点的首字节；否则光标落在续字节上，
							// 之后 add_string 会把多字节字符从中间劈开成非法序列（乱码）。
							size_t start = markerpos - 1;
							while (start > 0 && (static_cast<unsigned char>(text[start]) & 0xC0) == 0x80)
								start--;

							markerpos = start;
						}

						break;
					}
					case KeyAction::Id::RIGHT:
					{
						if (markerpos < text.size())
						{
							// 右移须跳过当前码点的全部续字节，落到下一个码点首字节。
							size_t end = markerpos + 1;
							while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
								end++;

							markerpos = end;
						}

						break;
					}
					case KeyAction::Id::BACK:
					{
						if (text.size() > 0 && markerpos > 0)
						{
							// 按 UTF-8 码点删除：回退到光标前最近的非续字节处，
							// 避免把多字节汉字拆成半截导致乱码。
							size_t start = static_cast<size_t>(markerpos) - 1;
							while (start > 0 && (static_cast<unsigned char>(text[start]) & 0xC0) == 0x80)
								start--;

							text.erase(start, static_cast<size_t>(markerpos) - start);
							markerpos = static_cast<int32_t>(start);

							modifytext(text);
						}

						break;
					}
					case KeyAction::Id::RETURN:
					{
						if (onreturn)
							onreturn(text);

						break;
					}
					case KeyAction::Id::SPACE:
					{
						add_string(" ");
						break;
					}
					case KeyAction::Id::HOME:
					{
						markerpos = 0;
						break;
					}
					case KeyAction::Id::END:
					{
						markerpos = text.size();
						break;
					}
					case KeyAction::Id::DELETE:
					{
						if (text.size() > 0 && markerpos < text.size())
						{
							size_t end = static_cast<size_t>(markerpos) + 1;
							while (end < text.size() && (static_cast<unsigned char>(text[end]) & 0xC0) == 0x80)
								end++;

							text.erase(static_cast<size_t>(markerpos), end - static_cast<size_t>(markerpos));

							modifytext(text);
						}

						break;
					}
					default:
					{
						if (callbacks.count(action))
							callbacks.at(action)();

						break;
					}
				}
			}
			else if (type == KeyType::Id::TEXT)
			{
				if (ontext)
				{
					if (isdigit(action) || isalpha(action))
					{
						ontext();
						return;
					}
				}

				// Printable ASCII only — signed int8_t cast used to corrupt
				// high bytes into negative chars (mojibake / OOB font index).
				if (action >= 32 && action < 128)
				{
					char c = static_cast<char>(static_cast<unsigned char>(action));
					add_string(std::string(1, c));
				}
			}
		}
	}

	namespace
	{
		// UTF-8 首字节 → 该码点字节数；非法首字节按 1 处理，避免越界。
		size_t utf8_char_len(unsigned char lead)
		{
			if (lead < 0x80)
				return 1;
			if ((lead & 0xE0) == 0xC0)
				return 2;
			if ((lead & 0xF0) == 0xE0)
				return 3;
			if ((lead & 0xF8) == 0xF0)
				return 4;
			return 1;
		}

		// 按 UTF-8 码点（而非字节）统计字符数，用于字符级长度限制。
		size_t utf8_length(const std::string& s)
		{
			size_t n = 0;
			size_t i = 0;
			while (i < s.size())
			{
				i += utf8_char_len(static_cast<unsigned char>(s[i]));
				n++;
			}
			return n;
		}
	}

	void Textfield::add_string(const std::string& str)
	{
		size_t i = 0;
		while (i < str.size())
		{
			unsigned char lead = static_cast<unsigned char>(str[i]);
			size_t cl = utf8_char_len(lead);

			// 防御 src 末尾被截断的非法序列越界。
			if (cl > str.size() - i)
				cl = str.size() - i;

			// 过滤以「首字节」为单位判定（多字节字符的续字节恒 >= 0x80，不会单独出现）：
			// Unicode 字段仅丢控制符（<32）；ASCII 字段保留 32..127，其余（含 CJK）丢弃。
			bool keep = digits_only ? (lead >= '0' && lead <= '9')
				: (accept_unicode ? (lead >= 32) : (lead >= 32 && lead < 128));

			if (keep)
			{
				// 字符级上限：整码点必须完整落进上限，否则停在码点边界，
				// 不再把多字节字符从中间劈断成非法 UTF-8（乱码）发给服务端。
				if (!belowlimit())
					break;

				text.insert(markerpos, str, i, cl);
				markerpos += static_cast<int32_t>(cl);
				modifytext(text);
			}

			i += cl;
		}
	}

	void Textfield::set_composition(const std::string& str, int32_t start, int32_t length)
	{
		composition = str;
		composition_start = start;
		composition_length = length;
		// 逐字节过滤：与 add_string 的 unicode 口径一致，去控制符。
		std::string filtered;
		filtered.reserve(str.size());
		for (unsigned char c : str)
			if (accept_unicode ? (c >= 32) : (c >= 32 && c < 128))
				filtered.push_back(static_cast<char>(c));
		composition_label.change_text(filtered);
	}

	void Textfield::modifytext(const std::string& t)
	{
		// 与 add_string 一致：FreeType atlas 仅 ASCII 32–127。
		// 从 Settings 回填账号时若含 UTF-8/GBK，不经过 add_string 会画出竖线/白线伪影。
		std::string filtered;
		filtered.reserve(t.size());

		for (unsigned char c : t)
		{
			if (accept_unicode)
			{
				if (c >= 32)
					filtered.push_back(static_cast<char>(c));
			}
			else
			{
				if (c >= 32 && c < 128)
					filtered.push_back(static_cast<char>(c));
			}
		}

		if (crypt > 0)
		{
			std::string crypted;
			crypted.insert(0, filtered.size(), static_cast<char>(crypt));
			textlabel.change_text(crypted);
		}
		else
		{
			textlabel.change_text(filtered);
		}

		text = filtered;
	}

	Cursor::State Textfield::send_cursor(Point<int16_t> cursorpos, bool clicked)
	{
		if (state == State::DISABLED)
			return Cursor::State::IDLE;

		if (bounds.contains(cursorpos))
		{
			if (clicked)
			{
				if (state == State::NORMAL)
					set_state(State::FOCUSED);

				return Cursor::State::CLICKING;
			}
			else
			{
				return Cursor::State::CANCLICK;
			}
		}
		else
		{
#if LOG_LEVEL >= LOG_UI
			Point<int16_t> lt = bounds.get_left_top();
			int16_t lt_x = lt.x();
			int16_t lt_y = lt.y();

			Point<int16_t> rb = bounds.get_right_bottom();
			int16_t rb_x = rb.x();
			int16_t rb_y = rb.y();

			int16_t cur_x = cursorpos.x();
			int16_t cur_y = cursorpos.y();

			LOG(LOG_UI,
				"(" << lt_x << ", " << lt_y << ") != (" << rb_x << ", " << rb_y << ") && "
				<< cur_x << " >= (" << lt_x << ") && "
				<< cur_x << " <= (" << rb_x << ") && "
				<< cur_y << " >= (" << lt_y << ") && "
				<< cur_y << " <= (" << rb_y << ")");
#endif

			if (clicked && state == State::FOCUSED)
				set_state(State::NORMAL);

			return Cursor::State::IDLE;
		}
	}

	void Textfield::change_text(const std::string& t)
	{
		modifytext(t);

		if (markerpos > text.size())
			markerpos = text.size();
		else
			markerpos = text.size();
	}

	void Textfield::set_cryptchar(int8_t character)
	{
		crypt = character;
	}

	void Textfield::set_limit(size_t l)
	{
		limit = l;
	}

	bool Textfield::belowlimit() const
	{
		if (limit > 0)
		{
			// 字符级上限：中文 1 字 = 1 码点（3 字节），不再按字节计数，
			// 否则 70 字节上限只能塞约 23 汉字，且易在多字节边界劈断成乱码。
			return utf8_length(text) < limit;
		}
		else
		{
			uint16_t advance = textlabel.advance(utf8_length(text));

			return (advance + 50) < bounds.get_horizontal().length();
		}
	}

	const std::string& Textfield::get_text() const
	{
		return text;
	}

	bool Textfield::can_copy_paste() const
	{
		if (ontext)
		{
			ontext();

			return false;
		}
		else
		{
			return true;
		}
	}

	bool Textfield::empty() const
	{
		return text.empty();
	}

	Textfield::State Textfield::get_state() const
	{
		return state;
	}
}