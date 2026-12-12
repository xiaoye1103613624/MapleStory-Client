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
#include "UINpcTalk.h"

#include "UINotice.h"
#include "UIStatusBar.h"

#include "../UI.h"

#include "../Components/MapleButton.h"
#include "../KeyAction.h"

#include "../../Gameplay/Stage.h"

#include "../../Data/ItemData.h"
#include "../../Data/SkillData.h"
#include "../../Net/Packets/NpcInteractionPackets.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Locale.h"
#include "../../Util/Misc.h"
#include "../../Util/DiagTrace.h"
#include "../../Util/ResolutionTiers.h"

#include "../../Constants.h"
#include "../../MapleStory.h"
#include "../../Graphics/Geometry.h"

#include <cctype>
#include <climits>
#include <cstdio>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace
	{
		void try_add_button(std::map<uint16_t, std::unique_ptr<Button>>& buttons, uint16_t id, nl::node src)
		{
			if (src)
				buttons[id] = std::make_unique<MapleButton>(src);
		}

		// BeiDou StringPool（tools/beidou_stringpool.py / IDA sub_406455）：校验 tip 817–821。
		// 2026-11-21 i18n 收口：改为 locale 键，format_tip 经 Locale::format 替换 {}。
		constexpr const char* TIP_817 = "uinpctalk.tip817";
		constexpr const char* TIP_818 = "uinpctalk.tip818";
		constexpr const char* TIP_819 = "uinpctalk.tip819";
		constexpr const char* TIP_820 = "uinpctalk.tip820";
		constexpr const char* TIP_821 = "uinpctalk.tip821";

		std::string format_tip(const char* key, int32_t value)
		{
			return Locale::format(key, std::to_string(value));
		}

		std::string tip_text(const char* key)
		{
			return Locale::text(key);
		}
	}

	UINpcTalk::UINpcTalk() :
		offset(0),
		unitrows(0),
		rowmax(0),
		text_draw_y(0),
		text_block_height(0),
		dlg_speaker(0),
		show_slider(false),
		draw_text(false),
		formatted_text(""),
		formatted_text_pos(0),
		timestep(0),
		type(TalkType::NONE),
		msgtype_wire(0),
		input_active(false),
		input_box_y(0)
	{
		nl::node UtilDlgEx = UiAssetResolve::window("UtilDlgEx");

		if (!UiAssetResolve::usable(UtilDlgEx))
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		top = UtilDlgEx["t"];
		fill = UtilDlgEx["c"];
		bottom = UtilDlgEx["s"];
		nametag = UtilDlgEx["bar"];

		min_height = 8 * fill.height() + 14;

		try_add_button(buttons, Buttons::ALLLEVEL, UtilDlgEx["BtAllLevel"]);
		try_add_button(buttons, Buttons::CLOSE, UtilDlgEx["BtClose"]);
		try_add_button(buttons, Buttons::MYLEVEL, UtilDlgEx["BtMyLevel"]);
		try_add_button(buttons, Buttons::NEXT, UtilDlgEx["BtNext"]);
		try_add_button(buttons, Buttons::NO, UtilDlgEx["BtNo"]);
		try_add_button(buttons, Buttons::OK, UtilDlgEx["BtOK"]);
		try_add_button(buttons, Buttons::PREV, UtilDlgEx["BtPrev"]);
		try_add_button(buttons, Buttons::QAFTER, UtilDlgEx["BtQAfter"]);
		try_add_button(buttons, Buttons::QCNO, UtilDlgEx["BtQCNo"]);
		try_add_button(buttons, Buttons::QCYES, UtilDlgEx["BtQCYes"]);
		try_add_button(buttons, Buttons::QGIVEUP, UtilDlgEx["BtQGiveup"]);
		try_add_button(buttons, Buttons::QNO, UtilDlgEx["BtQNo"]);
		try_add_button(buttons, Buttons::QSTART, UtilDlgEx["BtQStart"]);
		try_add_button(buttons, Buttons::QYES, UtilDlgEx["BtQYes"]);
		try_add_button(buttons, Buttons::YES, UtilDlgEx["BtYes"]);

		// AskAvatar 专用钮（IDA StringPool 2268–2272/2724/1257–1258）
		nl::node AvatarDlg = UiAssetResolve::window("UtilDlgEx_Avatar");
		if (UiAssetResolve::usable(AvatarDlg))
		{
			if (AvatarDlg["backgrnd"])
				avatar_backgrnd = AvatarDlg["backgrnd"];
			if (AvatarDlg["nameTag"])
				avatar_nametag = AvatarDlg["nameTag"];
			try_add_button(buttons, Buttons::AVATAR_PREV, AvatarDlg["BtPrev"]);
			try_add_button(buttons, Buttons::AVATAR_NEXT, AvatarDlg["BtNext"]);
			try_add_button(buttons, Buttons::AVATAR_EXIT, AvatarDlg["BtExit"]);
			try_add_button(buttons, Buttons::AVATAR_OFF, AvatarDlg["BtOff"]);
			try_add_button(buttons, Buttons::AVATAR_ON, AvatarDlg["BtOn"]);
		}
		try_add_button(buttons, Buttons::AVATAR_YES, nl::nx::UI["Basic.img"]["BtOK2"]);
		try_add_button(buttons, Buttons::AVATAR_NO, nl::nx::UI["Basic.img"]["BtCancel2"]);

		name = Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE);
		avatar_style_name = Text(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE);

		onmoved = [&](bool upwards)
		{
			int16_t shift = upwards ? -unitrows : unitrows;
			bool above = offset + shift >= 0;
			bool below = offset + shift <= rowmax - unitrows;

			if (above && below)
				offset += shift;
		};

		UI::get().remove_textfield();
	}

	void UINpcTalk::draw(float inter) const
	{
		// AskAvatar：整窗 backgrnd 419×306（IDA sub_9A3CED / UtilDlgEx_Avatar）
		if (is_avatar_talk() && avatar_backgrnd.is_valid())
		{
			avatar_backgrnd.draw(position);
			UIElement::draw(inter);

			text.draw(position + Point<int16_t>(AVATAR_TEXT_X, text_draw_y));

			const CharLook& look = avatar_show_new ? avatar_preview : avatar_base;
			look.draw(DrawArgument(position + Point<int16_t>(AVATAR_LOOK_X, AVATAR_LOOK_Y)), inter);

			if (avatar_category != 2 && avatar_nametag.is_valid())
			{
				const Point<int16_t> tag_pos = position + Point<int16_t>(AVATAR_NAMETAG_X, AVATAR_NAMETAG_Y);
				avatar_nametag.draw(tag_pos);
				const int16_t name_x = static_cast<int16_t>(
					tag_pos.x() + avatar_nametag.width() / 2);
				avatar_style_name.draw(Point<int16_t>(name_x, static_cast<int16_t>(tag_pos.y() + 2)));
			}
			return;
		}

		Point<int16_t> drawpos = position;
		top.draw(drawpos);
		drawpos.shift_y(top.height());
		// 原生按 c 纹理原始高度（529x20）竖向平铺：正确端截图白区逐行噪声与 c 的 20 行序列
		// 逐像素周期吻合。拉伸会把 20px 薄片放大成粗横条纹（GL_NEAREST 放大噪声行）。
		// 末片不足整片时按实际高度压缩绘制（≤20px 噪声，肉眼无感）。
		const int16_t cph = fill.height() > 0 ? fill.height() : 20;
		for (int16_t ty = 0; ty < height; ty += cph)
		{
			const int16_t tph = static_cast<int16_t>((height - ty < cph) ? height - ty : cph);
			fill.draw(DrawArgument(drawpos + Point<int16_t>(0, ty), Point<int16_t>(0, tph)));
		}
		drawpos.shift_y(height);
		bottom.draw(drawpos);
		drawpos.shift_y(bottom.height());

		UIElement::draw(inter);

		int16_t speaker_y = (top.height() + height + bottom.height()) / 2;
		Point<int16_t> speaker_pos = position + Point<int16_t>(22, 11 + speaker_y);
		Point<int16_t> center_pos = speaker_pos + Point<int16_t>(nametag.width() / 2, 0);

		// [DIAG] 真机取证：立绘绘制位置 + 有效性 + 窗口几何（限频 30 条）。
		{
			static int talk_draw_n = 0;
			if (talk_draw_n < 30)
			{
				diag::trace("[NPC-talk-draw] speaker_valid=" + std::to_string(speaker.is_valid())
					+ " center=" + std::to_string(center_pos.x()) + "," + std::to_string(center_pos.y())
					+ " wh=" + std::to_string(speaker.width()) + "x" + std::to_string(speaker.height())
					+ " winpos=" + std::to_string(position.x()) + "," + std::to_string(position.y())
					+ " top_h=" + std::to_string(top.height()) + " body_h=" + std::to_string(height)
					+ " bottom_h=" + std::to_string(bottom.height()));
				++talk_draw_n;
			}
		}

		// 立绘不镜像：原生参考帧里 希娜(Npc/0002101/stand/0) 原图就是朝右、面向正文的，
		// 之前恒传 flip=true 会把她翻成背对正文。DrawArgument 的 bool 位就是 flip。
		speaker.draw(DrawArgument(center_pos));
		nametag.draw(speaker_pos);
		name.draw(center_pos + Point<int16_t>(0, -4));

		if (show_slider)
		{
			int16_t text_min_height = position.y() + top.height() - 1;
			// 每翻一页恰好滚动一屏（可见高 = height - TEXT_SLACK）。原来是固定 400px，
			// 而可见区最多 248-18=230px，翻页会把中间约 170px 的正文直接跳过去。
			text.draw(position + Point<int16_t>(TEXT_X, text_draw_y - offset * scroll_step), Range<int16_t>(text_min_height, text_min_height + height - TEXT_SLACK));
			slider.draw(position);
		}
		else
		{
			// 正文 Y：IDA sub_9A64FC 按 content 高度居中（见 change_text 写入的 text_draw_y）。
			text.draw(position + Point<int16_t>(TEXT_X, text_draw_y));
		}

		// SENDSIMPLE 选中态：IDA sub_9A3E9F 在匹配 list[cur] 的正文元素下画
		// 黑 1px 实线 + #919191 虚线（3px 实 / 3px 空），宽 = 标签宽+8。
		if (type == TalkType::SENDSIMPLE
			&& !simple_choices.empty()
			&& simple_selected >= 0
			&& static_cast<size_t>(simple_selected) < simple_choices.size())
		{
			const SimpleChoice& c = simple_choices[static_cast<size_t>(simple_selected)];
			const int16_t scroll = show_slider ? offset * scroll_step : 0;
			const int16_t vline = static_cast<int16_t>(text_draw_y + c.pos.y() - scroll);
			// 墨迹对齐：drawtext 按基线画字形（char_y = draw_y + line.y - bt），
			// 本行可见墨迹 = [line.y - bt, line.y - bt + bh]，基线到下一行基线差 linespace。
			// 旧框 [line.y, line.y + label.height] 比可见文字低大半行：虚线正好落到
			// 下一行文字中部（「点上面选中的却是下一行」的根因）。
			const int16_t ls = Text::linespace(Text::Font::A12M);
			// 2026-11-26 修复「选项下划线落到下一行字上方」：
			// drawtext 按基线画字形，墨迹顶 = 基线 - bitmap_top（GraphicsGL::get_ink_offset）。
			// 旧写法 vline - (ls - ink_offset) 把 bt 与行距相减，随后 row_bottom=ink_top+ls
			// 中 ls 被抵消，实际横线落在 vline + bt（约基线下方 12px），正好压到下一行墨迹。
			// 正确取墨迹顶 = 基线 - bt，row_bottom = vline - bt + ls ≈ 基线下方 2px。
			// 2026-11-28 二次修复（推翻 11-26 改法）：坐标语义已用 GraphicsGL.cpp 钉死——
			// line.position.y()/c.pos.y() 是【基线】(GraphicsGL.cpp:1879 ay=position.y)，
			// 字形 char_y = y + ay - bt (:1922)，故墨迹底 = 基线 - bt + bh ≈ 基线+2
			// (宋体 bt≈10,bh≈12)。11-26 版 row_bottom = vline - ink_offset + ls，
			// 而 ink_offset = linespace - maxbt (:487)，代入 = vline + maxbt ≈ 基线下方
			// 10px → 正是用户实拍「横线跑到下一行」。11-26 之前版 vline+3 也偏低。
			// 正解：画在基线下方 2px（字底）。
			// 2026-12-10 严格还原 083：IDA sub_9A3E9F(选中绘制)/sub_9ABEBD(命中)
			// 都以「行框」为单位——elem[28]=行框顶(=基线-bt)，elem[36]=行高(≈行距)。
			// 此前用基线盒+墨迹盒混合，与原生差一个 bt(≈10px)：下划线画在基线+2
			// (原生在行框顶+2)、命中盒在基线上方，故「字下没横线/整行选不中」。
			const int16_t bt = static_cast<int16_t>(ls - text.ink_offset());
			const int16_t frame_top = static_cast<int16_t>(vline - bt);
			const int16_t band_top = top.height() - 1;
			const int16_t band_bottom = static_cast<int16_t>(band_top + height - TEXT_SLACK);
			// 原生可见判 sub_9A3E9F:0x9a3f8c `v7=elem[28]-offset; if(v7<-48||v7>=band+24) continue`。
			// draw 与 send_cursor 必须用**同一个**判据，否则出现「画得出点不到/反之」。
			const auto band_visible = [&](int16_t ftop) {
				return !show_slider || (ftop >= band_top - 48 && ftop < band_bottom + 24);
			};
			const bool visible = band_visible(frame_top);

			// 2026-12-10 严格还原 083 选中下划线：IDA sub_9A3E9F case4
			// 0x9a4174 y=内容原点-offset+elem[28]+2（=行框顶+2），
			// 0x9a47df 宽=elem[8]+8（=行宽+8），黑1px实线 + #919191 虚线(3实3空)。
			// 之前画在基线+2、宽去掉+8 → 横线高于字/偏短，与"字下没横线"观感吻合。
			auto draw_underline = [&](int16_t lx, int16_t lbaseline, int16_t lw) {
				// 2026-12-10 23:00 修复：下划线画在【字底】=基线+2，不是行框顶。
				// 命中框用行框(elem[28]..+elem[36]，覆盖整行含空隙，好点)是对的，
				// 但下划线是视觉元素必须贴合文字底部、宽度=文字实宽，二者用途不同、
				// 不必同源。前几轮强行同源：把 elem[28](=基线-bt=字顶)当下划线 y，
				// 横线就跑到字上方；再 +8 宽度就超出字数。这里 lx/uy 均为绝对屏幕坐标。
				const int16_t uy = static_cast<int16_t>(position.y() + lbaseline + 2);
				ColorBox(lw, 1, Color::Name::BLACK, 1.0f)
					.draw(DrawArgument(Point<int16_t>(lx, uy)));
				const Color dash(SIMPLE_DASH_R, SIMPLE_DASH_G, SIMPLE_DASH_B, 255);
				for (int16_t dx = 0; dx + 3 <= lw; dx = static_cast<int16_t>(dx + 6))
				{
					ColorBox(3, 1, dash, 1.0f)
						.draw(DrawArgument(Point<int16_t>(
							static_cast<int16_t>(lx + dx), uy)));
				}
			};
			if (visible)
			{
				if (!c.hit_lines.empty())
				{
					// 单行选项：用同一段 Text 量出的精确渲染宽 c.size.x()。
					// hl.w=(maxx-minx)+12 是命中兜底宽(末字按12px估)，对 ASCII 结尾
					// (如"高版本BOSS")偏大 → 横线超出字数，故单行不用它。
					const bool single_line = c.size.y() <= ls + 2 || c.hit_lines.size() <= 1;
					for (const SimpleChoice::HitLine& hl : c.hit_lines)
					{
						const int16_t hl_baseline = static_cast<int16_t>(text_draw_y + hl.y - scroll);
						const int16_t hl_frame_top = static_cast<int16_t>(hl_baseline - bt);
						if (!band_visible(hl_frame_top))
							continue;
						draw_underline(
							static_cast<int16_t>(position.x() + TEXT_X + hl.x),
							hl_baseline,
							single_line ? c.size.x() : hl.w);
					}
				}
				else if (c.size.x() > 0)
				{
					draw_underline(
						static_cast<int16_t>(position.x() + TEXT_X + c.pos.x()),
						vline,
						c.size.x());
				}
			}
		}

		// GetText/GetNumber/AskBoxText 输入槽：
		//   非 Avatar GetText/Number：IDA sub_9A83F6 黑框 + 白底 + Edit；
		//   AskBoxText：IDA sub_9A8910 按 cols/rows 定黑白框；
		//   Avatar：GetText/Number 无框；BoxText Avatar 亦无框。
		if (input_active)
		{
			if (!input_avatar_layout)
			{
				const int16_t dlg_w = top.width() > 0 ? top.width() : static_cast<int16_t>(529);
				const int16_t ileft = input_content_left();
				const int16_t bx = static_cast<int16_t>(position.x() + ileft - 1);
				const int16_t by = static_cast<int16_t>(position.y() + input_box_y);
				const int16_t wx = static_cast<int16_t>(position.x() + ileft);
				const int16_t wy = static_cast<int16_t>(by + 1);
				int16_t bw;
				int16_t ww;
				int16_t bh;
				int16_t wh;
				if (type == TalkType::SENDBOXTEXT && input_box_w > 0 && input_box_h > 0)
				{
					// IDA：黑 w=v3+3、h=v43+4；白 w=v3+1、h=v43+2；v3=6*cols+4
					bw = input_box_w;
					bh = input_box_h;
					ww = static_cast<int16_t>(input_box_w - 2);
					wh = static_cast<int16_t>(input_box_h - 2);
				}
				else
				{
					bw = static_cast<int16_t>(dlg_w - 2 * ileft + 3);
					ww = static_cast<int16_t>(dlg_w - 2 * ileft + 1);
					bh = INPUT_BLACK_H;
					wh = INPUT_WHITE_H;
				}
				ColorBox(bw, bh, Color::Name::BLACK, 1.0f)
					.draw(DrawArgument(Point<int16_t>(bx, by)));
				ColorBox(ww, wh, Color::Name::WHITE, 1.0f)
					.draw(DrawArgument(Point<int16_t>(wx, wy)));
			}
			input_field.draw(Point<int16_t>(0, 0));
		}
	}

	void UINpcTalk::update()
	{
		UIElement::update();

		if (is_avatar_talk() && avatar_active)
		{
			avatar_base.update(Constants::TIMESTEP);
			avatar_preview.update(Constants::TIMESTEP);
		}

		if (input_active)
			input_field.update();

		if (draw_text)
		{
			if (timestep > 4)
			{
				if (formatted_text_pos < formatted_text.size())
				{
					std::string t = text.get_text();
					// 字符按 UTF-8 码点整段喂入（CJK 3 字节），否则逐字节会让排版吃到半截
					// UTF-8 序列（npc-talk-triage §3.2）—— 中间态是半截空格、且 #b/#L 等标记在
					// 只喂到 '#' 的那一拍会闪现字面 '#'。令牌仍原子喂入。
					size_t take = 1;
					const size_t pos = formatted_text_pos;

					if (pos < formatted_text.size() && formatted_text[pos] == '#')
					{
						const char tag = formatted_text[pos + 1];

						if (tag == 'i' || tag == 'v' || tag == 's' || tag == 'f' || tag == 'F'
							|| tag == 'B' || tag == 'm' || tag == 'o' || tag == 'x')
						{
							const size_t end = formatted_text.find('#', pos + 2);

							if (end != std::string::npos)
								take = end - pos + 1;
						}
						else if (tag == 'b' || tag == 'c' || tag == 'd' || tag == 'e' || tag == 'E'
							|| tag == 'g' || tag == 'k' || tag == 'K' || tag == 'n' || tag == 'N'
							|| tag == 'r' || tag == 'l' || tag == 'I' || tag == 'S')
						{
							// 含 P3 KEY_ANI 大写标签（若剥漏仍原子跳过，不闪字面）
							take = 2;
						}
					}
					else if (pos < formatted_text.size())
					{
						// 普通字符：按首字节判断 UTF-8 码点长度，整段喂入，避免拆碎汉字。
						const unsigned char uc = static_cast<unsigned char>(formatted_text[pos]);
						if (uc < 0x80) take = 1;
						else if ((uc & 0xE0) == 0xC0) take = 2;
						else if ((uc & 0xF0) == 0xE0) take = 3;
						else if ((uc & 0xF8) == 0xF0) take = 4;
						else take = 1;
					}

					text.change_text(t + formatted_text.substr(pos, take));
					formatted_text_pos += take;
					timestep = 0;
				}
				else
				{
					draw_text = false;
				}
			}
			else
			{
				timestep++;
			}
		}
	}

	int8_t UINpcTalk::wire_msgtype() const
	{
		if (type == TalkType::SENDNEXT || type == TalkType::SENDNEXTPREV || type == TalkType::SENDPREV)
			return static_cast<int8_t>(TalkType::SENDOK);

		return msgtype_wire;
	}

	Button::State UINpcTalk::button_pressed(uint16_t buttonid)
	{
		// AskAvatar：左右切换 / 原貌·新样式 不关窗；Yes/No/Exit 才收口。
		if (is_avatar_talk())
		{
			switch (buttonid)
			{
				case Buttons::AVATAR_PREV:
					cycle_avatar_style(-1);
					return Button::State::NORMAL;
				case Buttons::AVATAR_NEXT:
					cycle_avatar_style(1);
					return Button::State::NORMAL;
				case Buttons::AVATAR_OFF:
					// IDA 8194：切回原貌（this+67=0），BtOff 隐藏 / BtOn 显示
					avatar_show_new = false;
					refresh_avatar_toggle_buttons();
					return Button::State::NORMAL;
				case Buttons::AVATAR_ON:
					avatar_show_new = true;
					refresh_avatar_toggle_buttons();
					return Button::State::NORMAL;
				case Buttons::AVATAR_YES:
					dispatch_avatar_ok();
					clear_avatar_preview();
					deactivate();
					return Button::State::NORMAL;
				case Buttons::AVATAR_NO:
				case Buttons::AVATAR_EXIT:
					dispatch_avatar_cancel();
					clear_avatar_preview();
					deactivate();
					return Button::State::NORMAL;
				default:
					break;
			}
		}

		// GetText/GetNumber/AskBoxText 点 OK：先校验；失败则保持开窗（对齐 IDA sub_9AB50A）。
		const bool submit_input = input_active
			&& buttonid == Buttons::OK
			&& is_input_talk();
		if (submit_input)
		{
			if (!dispatch_input_field())
			{
				LOG(LOG_DEBUG, "UINpcTalk: input OK reject; keep dialog");
				return Button::State::NORMAL;
			}
			clear_input_field();
			deactivate();
			return Button::State::NORMAL;
		}

		clear_input_field();
		// P2/T4：关对话清 KEY_ANI（对齐 OnChildNotify/开子窗清 blink）。
		if (auto sb = UI::get().get_element<UIStatusBar>())
			sb->stop_all_guide_blinks();
		deactivate();

		int8_t lastmsg = wire_msgtype();

		switch (type)
		{
			case TalkType::SENDNEXT:
			case TalkType::SENDOK:
			{
				switch (buttonid)
				{
					case Buttons::CLOSE:
						NpcTalkMorePacket(lastmsg, -1).dispatch();
						break;
					case Buttons::NEXT:
					case Buttons::OK:
						NpcTalkMorePacket(lastmsg, 1).dispatch();
						break;
				}

				break;
			}
			case TalkType::SENDPREV:
			{
				switch (buttonid)
				{
					case Buttons::CLOSE:
						NpcTalkMorePacket(lastmsg, -1).dispatch();
						break;
					case Buttons::PREV:
						NpcTalkMorePacket(lastmsg, 0).dispatch();
						break;
				}

				break;
			}
			case TalkType::SENDNEXTPREV:
			{
				switch (buttonid)
				{
					case Buttons::CLOSE:
						if (auto sb = UI::get().get_element<UIStatusBar>())
							sb->stop_all_guide_blinks();
						NpcTalkMorePacket(lastmsg, -1).dispatch();
						break;
					case Buttons::NEXT:
						NpcTalkMorePacket(lastmsg, 1).dispatch();
						break;
					case Buttons::PREV:
						NpcTalkMorePacket(lastmsg, 0).dispatch();
						break;
				}

				break;
			}
			case TalkType::SENDYESNO:
			{
				switch (buttonid)
				{
					case Buttons::CLOSE:
						if (auto sb = UI::get().get_element<UIStatusBar>())
							sb->stop_all_guide_blinks();
						NpcTalkMorePacket(lastmsg, -1).dispatch();
						break;
					case Buttons::NO:
					case Buttons::QNO:
					case Buttons::QCNO:
					case Buttons::QGIVEUP:
						NpcTalkMorePacket(lastmsg, 0).dispatch();
						break;
					case Buttons::YES:
					case Buttons::QYES:
					case Buttons::QCYES:
					case Buttons::QSTART:
						NpcTalkMorePacket(lastmsg, 1).dispatch();
						break;
				}

				break;
			}
			case TalkType::SENDACCEPTDECLINE:
			{
				switch (buttonid)
				{
					case Buttons::CLOSE:
						NpcTalkMorePacket(lastmsg, -1).dispatch();
						break;
					case Buttons::QNO:
					case Buttons::QCNO:
					case Buttons::QGIVEUP:
					case Buttons::NO:
						NpcTalkMorePacket(lastmsg, 0).dispatch();
						break;
					case Buttons::QYES:
					case Buttons::QCYES:
					case Buttons::QSTART:
					case Buttons::QAFTER:
					case Buttons::YES:
						NpcTalkMorePacket(lastmsg, 1).dispatch();
						break;
				}

				break;
			}
			case TalkType::SENDGETTEXT:
			case TalkType::SENDGETNUMBER:
			case TalkType::SENDBOXTEXT:
			{
				// OK 已在入口经 dispatch_input_field 收口；此处仅处理关闭。
				// AskBoxText：IDA Close(result==3) 静默；本仓发 (13,0) 防脚本挂死。
				if (buttonid == Buttons::CLOSE)
					NpcTalkMorePacket(lastmsg, 0).dispatch();
				break;
			}
			case TalkType::SENDSIMPLE:
			{
				switch (buttonid)
				{
					case Buttons::CLOSE:
						// 原生 BtClose id=2 → 收口取消；本端仍发 response=0
						NpcTalkMorePacket(lastmsg, 0).dispatch();
						break;
					case Buttons::NEXT:
						// IDA sub_9AB92A case dlgType==4：BtNext(8193) 取当前高亮项
						// selection 后收口。点 #L 直发不变；下项钮走同一封包。
						if (!dispatch_simple_selection())
						{
							// 无选项时下项等同关闭，避免「看得见点了没反应」
							NpcTalkMorePacket(lastmsg, 0).dispatch();
						}
						break;
					default:
						break;
				}

				break;
			}
			default:
			{
				break;
			}
		}

		return Button::State::NORMAL;
	}

	Cursor::State UINpcTalk::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		Point<int16_t> cursor_relative = cursorpos - position;

		// 标题带拖拽：按住顶部标题区（t 帧高度）拖动整窗。顶带内无按钮/选项，故不与其它命中冲突。
		if (dlg_dragging)
		{
			if (clicked)
			{
				position = cursorpos - dlg_drag_offset;
				return Cursor::State::CLICKING;
			}
			dlg_dragging = false;
		}
		else if (clicked
			&& cursor_relative.y() >= 0
			&& cursor_relative.y() < top.height()
			&& cursor_relative.x() >= 0
			&& cursor_relative.x() < top.width()
			&& dlg_speaker != 1)
		{
			dlg_dragging = true;
			dlg_drag_offset = cursor_relative;
			return Cursor::State::CLICKING;
		}

		if (input_active)
		{
			Cursor::State istate = input_field.send_cursor(cursorpos, clicked);
			if (istate != Cursor::State::IDLE)
				return istate;
		}

		if (type == TalkType::SENDSIMPLE && !simple_choices.empty())
		{
			// 选项随正文一起滚动，命中框必须跟着同一套偏移；否则翻页后点的是
			// 屏幕上的空位，真正被选中的是另一行。
			const int16_t scroll = show_slider ? offset * scroll_step : 0;
			// 2026-12-10 严格还原 083：命中用「行框」= [基线-bt, 基线-bt+行高]，
			// 与 draw() 的选中下划线同一原点、与原生 CheckMousePoint@0x9ABEBD
			// (elem[28]..elem[28]+elem[36]) 一致。整行区域（含字上空隙）均可命中。
			const int16_t ls = Text::linespace(Text::Font::A12M);
			const int16_t bt = static_cast<int16_t>(ls - text.ink_offset());
			const int16_t band_top = top.height() - 1;
			const int16_t band_bottom = static_cast<int16_t>(band_top + height - TEXT_SLACK);
			const auto band_visible = [&](int16_t ftop) {
				return !show_slider || (ftop >= band_top - 48 && ftop < band_bottom + 24);
			};

			for (size_t i = 0; i < simple_choices.size(); ++i)
			{
				const SimpleChoice& c = simple_choices[i];
				// 2026-12-09 083对照 P1：优先用逐物理行命中片段（折行选项每行独立命中）。
				// 原生 sub_9ABEBD 命中 Y=[elem[28]-offset, elem[28]+elem[36]-offset)，
				// X 右界 +8（0x9abf46）。无 hit_lines 时退回整段 box 保持旧行为。
				if (!c.hit_lines.empty())
				{
					for (const SimpleChoice::HitLine& hl : c.hit_lines)
					{
						const int16_t baseline = static_cast<int16_t>(text_draw_y + hl.y - scroll);
						const int16_t frame_top = static_cast<int16_t>(baseline - bt);
						const int16_t y = frame_top;
						const int16_t y2 = static_cast<int16_t>(frame_top + ls);
						if (!band_visible(frame_top))
							continue;
						Rectangle<int16_t> box(
							TEXT_X + hl.x,
							TEXT_X + hl.x + hl.w + 8,
							y,
							y2);
						if (box.contains(cursor_relative))
						{
							simple_selected = static_cast<int32_t>(i);
							if (clicked)
							{
								deactivate();
								NpcTalkMorePacket(c.selection).dispatch();
								LOG(LOG_DEBUG, "UINpcTalk: SENDSIMPLE click sel=" << c.selection);
							}
							return Cursor::State::CANCLICK;
						}
					}
					// 2026-12-09：不再 continue —— hit_lines 采样若有缺口，继续走下面的
					// 整段 box 兜底，避免"采样漏字节→整项点不到"。
				}

				// 兜底 box 同样用行框 [frame_top, frame_top+行高]，与 hit_lines/draw 同源。
				const int16_t baseline = static_cast<int16_t>(text_draw_y + c.pos.y() - scroll);
				const int16_t frame_top = static_cast<int16_t>(baseline - bt);
				const int16_t hit_h = static_cast<int16_t>(std::max<int16_t>(ls, c.size.y()));
				const int16_t y = frame_top;
				const int16_t y2 = static_cast<int16_t>(frame_top + hit_h);

				if (!band_visible(frame_top))
					continue;

				// 2026-12-05：X右界+8padding对齐原生CUtilDlgEx::CheckMousePoint@0x9ABF46
				//（原生this[32]+elem[8]+8），修选项最右几个像素点不到。
				Rectangle<int16_t> box(
					TEXT_X + c.pos.x(),
					TEXT_X + c.pos.x() + c.size.x() + 8,
					y,
					y2);
				if (box.contains(cursor_relative))
				{
					// 悬停即高亮索引，供「下项」钮提交（对齐原生 list[cur]）
					simple_selected = static_cast<int32_t>(i);
					if (clicked)
					{
						deactivate();
						NpcTalkMorePacket(c.selection).dispatch();
						LOG(LOG_DEBUG, "UINpcTalk: SENDSIMPLE click sel=" << c.selection);
					}
					return Cursor::State::CANCLICK;
				}
			}
		}

		if (show_slider && slider.isenabled())
			if (Cursor::State sstate = slider.send_cursor(cursor_relative, clicked))
				return sstate;

		Cursor::State estate = UIElement::send_cursor(clicked, cursorpos);

		if (estate == Cursor::State::CLICKING && clicked && draw_text)
		{
			draw_text = false;
			text.change_text(formatted_text);
		}

		return estate;
	}

	void UINpcTalk::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape)
		{
			if (is_avatar_talk())
			{
				dispatch_avatar_cancel();
				clear_avatar_preview();
				deactivate();
				return;
			}
			clear_input_field();
			deactivate();

			// ESC 收口 response 必须与 Close 按钮逐类型一致：
			//   Say/NEXT/PREV/YesNo/AcceptDecline → -1（原生 DoModal==close；MinMS close/escape=-1；
			//   s9 NPCScriptManager.nextLevel:221 仅 mode==-1 才 dispose，mode==0 是回退上一页）；
			//   GetText/GetNumber/AskBoxText/Simple → 0（与 button_pressed 各 CLOSE 分支同形）。
			// 旧实现恒发 0 → Say/YesNo 下 ESC 走 status-- 而非关闭，与点 Close(-1) 行为不一致。
			// 注：is_avatar_talk() 已在上方分支 return，其 cancel=0 不受此处影响。
			const int8_t last_msg = wire_msgtype();
			const bool end_as_zero = is_input_talk() || type == TalkType::SENDSIMPLE;
			NpcTalkMorePacket(last_msg, end_as_zero
				? static_cast<int8_t>(0) : static_cast<int8_t>(-1)).dispatch();
			return;
		}
		if (!pressed) return;

		if (is_avatar_talk())
		{
			if (keycode == KeyAction::Id::LEFT)
			{
				cycle_avatar_style(-1);
				return;
			}
			if (keycode == KeyAction::Id::RIGHT)
			{
				cycle_avatar_style(1);
				return;
			}
			if (keycode == KeyAction::Id::RETURN)
			{
				dispatch_avatar_ok();
				clear_avatar_preview();
				deactivate();
				return;
			}
		}

		// UI 路由传入的是 KeyAction::Id（见 UI.cpp），不是 GLFW 原始键码。
		if (is_input_talk())
		{
			if (keycode == KeyAction::Id::RETURN)
			{
				if (dispatch_input_field())
				{
					clear_input_field();
					deactivate();
				}
				return;
			}
		}

		if (type == TalkType::SENDSIMPLE)
		{
			// Wave2 2-3：键盘导航把高亮移到滚出可视带的行时，draw() 的选中虚线因
			// visible=false 不画、send_cursor 也点不到，但回车 dispatch_simple_selection()
			// 仍会提交这个不可见项——与 round34 UIWorldSelect / round35 UICharSelect /
			// round36 Textfield 同族：主体路径有守卫，旁路分支漏守卫。
			// 这里用与 draw()/send_cursor() 同源的可视带判据把选中项滚回视野，并同步滑块 thumb。
			auto ensure_visible = [&]()
			{
				if (!show_slider
					|| simple_choices.empty()
					|| simple_selected < 0
					|| static_cast<size_t>(simple_selected) >= simple_choices.size())
					return;
	
				const SimpleChoice& c = simple_choices[static_cast<size_t>(simple_selected)];
				const int16_t ls = Text::linespace(Text::Font::A12M);
				const int16_t band_top = static_cast<int16_t>(top.height() - 1);
				const int16_t band_bottom = static_cast<int16_t>(band_top + height - TEXT_SLACK);
				int16_t maxoffset = static_cast<int16_t>(rowmax - unitrows);
				if (maxoffset < 0)
					maxoffset = 0;
	
				// vline 与 draw():234 / send_cursor():636 逐字同源。
				int16_t vline = static_cast<int16_t>(text_draw_y + c.pos.y() - offset * scroll_step);
				if (vline + ls > band_bottom)
				{
					while (offset < maxoffset && vline + ls > band_bottom)
					{
						++offset;
						vline = static_cast<int16_t>(text_draw_y + c.pos.y() - offset * scroll_step);
					}
				}
				else if (vline < band_top)
				{
					while (offset > 0 && vline < band_top)
					{
						--offset;
						vline = static_cast<int16_t>(text_draw_y + c.pos.y() - offset * scroll_step);
					}
				}
				// Slider::row 与 UINpcTalk::offset 同源；setrows 只回写 row，不触发 onmoved。
				slider.setrows(offset, unitrows, rowmax);
			};
	
			if (keycode == KeyAction::Id::UP)
			{
				if (simple_selected > 0)
					--simple_selected;
				ensure_visible();
				return;
			}
			if (keycode == KeyAction::Id::DOWN)
			{
				if (!simple_choices.empty()
					&& simple_selected + 1 < static_cast<int32_t>(simple_choices.size()))
					++simple_selected;
				ensure_visible();
				return;
			}
			// 回车：等同下项钮（IDA sub_9AC0B6 Enter → 提交 list[cur]）
			if (keycode == KeyAction::Id::RETURN)
			{
				if (dispatch_simple_selection())
				{
					clear_input_field();
					deactivate();
				}
				return;
			}
		}
	}

	void UINpcTalk::send_scroll(double yoffset)
	{
		if (!is_in_range(UI::get().get_cursor_position()))
			return;

		// 无极滚动只在内容超出行数时出现，与 draw():673 / send_cursor():673 同源。
		if (show_slider && slider.isenabled())
			slider.send_scroll(yoffset);
	}

	UIElement::Type UINpcTalk::get_type() const
	{
		return TYPE;
	}

	UINpcTalk::TalkType UINpcTalk::get_by_value(int8_t value)
	{
		switch (value)
		{
			case 0: return TalkType::SENDOK;
			case 1: return TalkType::SENDYESNO;
			case 2: return TalkType::SENDGETTEXT;
			case 3: return TalkType::SENDGETNUMBER;
			case 4: return TalkType::SENDSIMPLE;
			case 7: return TalkType::SENDAVATAR;
			case 8: return TalkType::SENDMEMBERSHOPAVATAR;
			case 12: return TalkType::SENDACCEPTDECLINE;
			case 13: return TalkType::SENDBOXTEXT;
			default: return TalkType::NONE;
		}
	}

	UINpcTalk::TalkType UINpcTalk::resolve_say_style(int16_t style) const
	{
		// endBytes as little-endian short: low = prev, high = next
		bool prev = (style & 0xFF) != 0;
		bool next = ((style >> 8) & 0xFF) != 0;

		if (prev && next)
			return TalkType::SENDNEXTPREV;

		if (next)
			return TalkType::SENDNEXT;

		if (prev)
			return TalkType::SENDPREV;

		return TalkType::SENDOK;
	}

	std::string UINpcTalk::format_text(const std::string& tx, const int32_t& npcid)
	{
		// C6 收口：#p/#h/#t/#z/#q/#m/#o/#c/#x 必须**逐处**展开（旧实现各只替第一处）；
		// 闭合 `#` 一并吃掉（旧写法留下悬空 `#`）；#t/#z 走 ItemData 全品类名，
		// #q 走 SkillData 名（IDA case17 + '%07d' → String/Skill.img）；
		// #m→mapName，#o→Mob 名，#c→持有数（保留 #c 橙色素标），
		// #x→任务进度（命中 +N / 未命中 N%，见 pool 1942/1941）。
		// #i/#v/#s/#f/#B 留给 LayoutBuilder 行内画图标/进度条（勿剥除）。
		std::string formatted_text = tx;

		auto trim_body = [](std::string body) {
			while (!body.empty() && (body.front() == ' ' || body.front() == '\t'))
				body.erase(body.begin());
			while (!body.empty() && (body.back() == ' ' || body.back() == '\t'))
				body.pop_back();
			return body;
		};

		auto replace_named = [&](char tag, const auto& resolve) {
			size_t search = 0;
			for (int guard = 0; guard < 256; ++guard)
			{
				const size_t begin = formatted_text.find(std::string("#") + tag, search);
				if (begin == std::string::npos)
					break;
				const size_t end = formatted_text.find('#', begin + 2);
				if (end == std::string::npos)
					break;

				const std::string body = trim_body(
					formatted_text.substr(begin + 2, end - (begin + 2)));
				std::string replacement;
				const bool ok = resolve(body, replacement);
				if (!ok)
				{
					// 解析失败（如 id 不在数据里）：整段令牌移除，原生即掉落该标记；
					// 否则会把 "#tag...#" 残片留给布局器，屏幕上出现字面 # 与数字
					//（npc-talk-triage §3.1：汉字里夹一串数字和 #）。
					formatted_text.replace(begin, end - begin + 1, "");
					search = begin;
					continue;
				}

				formatted_text.replace(begin, end - begin + 1, replacement);
				search = begin + replacement.size();
			}
		};

		replace_named('h', [&](const std::string&, std::string& out) {
			out = Stage::get().get_player().get_name();
			return true;
		});

		replace_named('p', [&](const std::string& body, std::string& out) {
			int32_t id = npcid;
			if (!body.empty())
			{
				try
				{
					id = std::stoi(body);
				}
				catch (const std::exception&)
				{
					return false;
				}
			}
			if (id <= 0)
				return false;
			out = nl::nx::String["Npc.img"][std::to_string(id)]["name"];
			return !out.empty();
		});

		auto resolve_item = [](const std::string& body, std::string& out) {
			if (body.empty())
				return false;
			try
			{
				out = ItemData::get(std::stoi(body)).get_name();
				return !out.empty();
			}
			catch (const std::exception&)
			{
				return false;
			}
		};
		replace_named('t', resolve_item);
		replace_named('z', resolve_item);

		// IDA sub_99DD54 case17：tag=='q' → atoi(token+2) → %07d → Skill 名串，插入为正文元素。
		replace_named('q', [](const std::string& body, std::string& out) {
			if (body.empty())
				return false;
			try
			{
				out = SkillData::get(std::stoi(body)).get_name();
				return !out.empty();
			}
			catch (const std::exception&)
			{
				return false;
			}
		});

		// IDA case17 'm'：string pool 1730=mapName → sub_5CF792(mapid)。
		replace_named('m', [](const std::string& body, std::string& out) {
			if (body.empty())
				return false;
			try
			{
				out = NxHelper::Map::get_map_info_by_id(std::stoi(body)).name;
				return !out.empty();
			}
			catch (const std::exception&)
			{
				return false;
			}
		});

		// IDA case17 'o'（111）：与 #p 同族正文名，读 String/Mob.img/<id>/name。
		replace_named('o', [](const std::string& body, std::string& out) {
			if (body.empty())
				return false;
			try
			{
				const int32_t id = std::stoi(body);
				if (id <= 0)
					return false;
#ifdef USE_NX
				out = nl::nx::String["Mob.img"][std::to_string(id)]["name"].get_string();
#endif
				return !out.empty();
			}
			catch (const std::exception&)
			{
				return false;
			}
		});

		// IDA case17 'c'：sub_A2858C(itemid) 汇总背包数量 → 橙色素插入。
		// 展开为「#c」色标 + 十进制数，LayoutBuilder 对 #c 仍 ORANGE+skip+=2。
		replace_named('c', [](const std::string& body, std::string& out) {
			if (body.empty())
			{
				// 2026-12-09 083对照 P2：裸 #c 不是占位符，是色标（原生 case'c'
				// sub_A2858C 是持有数占位符，裸 c 由色标路径渲染）。旧实现 return false
				// → replace_named 把 "#c...#" 整段删除，连色标一起吞掉。保留 #c 让
				// LayoutBuilder 继续按色标处理（GraphicsGL.cpp:1080-1085 case'c'）。
				out = "#c";
				return true;
			}
			try
			{
				const int32_t id = std::stoi(body);
				if (id <= 0)
					return false;
				const int16_t n = Stage::get().get_player().get_inventory().get_total_item_count(id);
				out = std::string("#c") + std::to_string(static_cast<int>(n));
				return true;
			}
			catch (const std::exception&)
			{
				return false;
			}
		});

		// IDA case17 'x'→sub_9A2557→sub_4E6A98：
		//   查任务进度串，按 '/' 切三段 a/b/c（sub_4E6ED1）；
		//   b!=0 → pool 1942="+%d" 填 c；否则 pool 1941="%d%%" 填 c（未接/解析失败 c=0 → "0%"）。
		replace_named('x', [](const std::string& body, std::string& out) {
			// 非法 body 仍吃掉令牌，避免残片；语义等同未命中 → "0%"。
			int b = 0;
			int c = 0;

			try
			{
				if (!body.empty())
				{
					const int32_t qid = std::stoi(body);

					if (qid > 0 && qid <= 32767)
					{
						const std::string progress =
							Stage::get().get_player().get_quests().get_progress(static_cast<int16_t>(qid));

						if (!progress.empty())
						{
							// 原生 sub_4E6ED1：必须成功拆出 3 段才算命中表项。
							size_t p0 = 0;
							int parts[3] = { 0, 0, 0 };
							int n = 0;

							for (; n < 3; ++n)
							{
								const size_t slash = progress.find('/', p0);
								const std::string piece = (slash == std::string::npos)
									? progress.substr(p0)
									: progress.substr(p0, slash - p0);

								try
								{
									parts[n] = std::stoi(piece);
								}
								catch (const std::exception&)
								{
									parts[n] = 0;
								}

								if (slash == std::string::npos)
								{
									++n;
									break;
								}

								p0 = slash + 1;
							}

							if (n >= 3)
							{
								b = parts[1];
								c = parts[2];
							}
						}
					}
				}
			}
			catch (const std::exception&)
			{
				b = 0;
				c = 0;
			}

			if (b != 0)
				out = std::string("+") + std::to_string(c);
			else
				out = std::to_string(c) + "%";

			return true;
		});

		// #i/#v/#s/#f/#B 保留给 LayoutBuilder（IDA type1/2 行内 icon/bar）；#L 仍在下方剥除。
		// P3：Angel 把大写 #E/#I/#S/#K 吃成 CT 指引元，不进可见字（小写 #e/#i/#s/#k 是
		// 色标/图标令牌，不在此列）。必须在 strip_simple_choices 之前剥除——选项的
		// c.first/c.last 记的是本串的字节偏移，正文也用本串布局；若等到 change_text
		// 之后再剥，指引标签出现在选项之前时偏移全部前移，命中框/标签子串整体错位
		// （悬停选中错行）。KEY_ANI 检测另走 apply_guide_blinks_from_text(原始 tx)，不受影响。
		for (size_t i = 0; i + 1 < formatted_text.size(); )
		{
			if (formatted_text[i] == '#' && (formatted_text[i + 1] == 'E'
				|| formatted_text[i + 1] == 'I' || formatted_text[i + 1] == 'S'
				|| formatted_text[i + 1] == 'K'))
			{
				formatted_text.erase(i, 2);
				continue;
			}
			++i;
		}
		return strip_simple_choices(formatted_text);
	}

	bool UINpcTalk::dispatch_simple_selection()
	{
		if (simple_choices.empty())
			return false;

		const size_t idx = (simple_selected >= 0
			&& static_cast<size_t>(simple_selected) < simple_choices.size())
			? static_cast<size_t>(simple_selected)
			: 0;
		const int32_t sel = simple_choices[idx].selection;
		NpcTalkMorePacket(sel).dispatch();
		LOG(LOG_DEBUG, "UINpcTalk: SENDSIMPLE next/confirm sel=" << sel
			<< " idx=" << idx);
		return true;
	}

	std::string UINpcTalk::strip_simple_choices(const std::string& tx)
	{
		simple_choices.clear();
		simple_selected = 0;

		std::string out;
		out.reserve(tx.size());

		size_t pos = 0;

		while (true)
		{
			size_t l = tx.find("#L", pos);

			if (l == std::string::npos)
			{
				out.append(tx, pos, std::string::npos);
				break;
			}

			size_t num_end = tx.find('#', l + 2);

			if (num_end == std::string::npos)
			{
				out.append(tx, pos, std::string::npos);
				break;
			}

			int32_t sel;

			try
			{
				sel = std::stoi(tx.substr(l + 2, num_end - l - 2));
			}
			catch (const std::exception&)
			{
				// 非法 #L 令牌：原样保留，不吞掉正文，也不留半个令牌。
				out.append(tx, pos, num_end + 1 - pos);
				pos = num_end + 1;
				continue;
			}

			size_t label_begin = num_end + 1;
			size_t label_end = tx.find("#l", label_begin);
			const size_t next_l = tx.find("#L", label_begin);

			// 规范写法是 #L<n>#label#l，但移植过来的原生脚本大量写成
			// "#L0#选项\r\n#L1#选项"——**没有闭合 #l**（全服 779 段含 #L 的字面量里
			// 残留令牌几乎都来自这一类）。这类标签的右界取「下一个 #L / 断行 / 文本末尾」
			// 里最早的那个；否则要么整段正文被当成一个标签吞掉（命中框横跨全文），
			// 要么 #L 令牌原样漏进布局器画成乱码。
			const bool terminated = label_end != std::string::npos
				&& (next_l == std::string::npos || label_end < next_l);

			if (!terminated)
			{
				label_end = tx.size();

				if (next_l != std::string::npos && next_l < label_end)
					label_end = next_l;

				const size_t brk = tx.find_first_of("\r\n", label_begin);

				if (brk != std::string::npos && brk < label_end)
					label_end = brk;
			}

			out.append(tx, pos, l - pos);

			if (label_end > label_begin)
			{
				SimpleChoice c;
				c.selection = sel;
				c.first = out.size();
				out.append(tx, label_begin, label_end - label_begin);
				c.last = out.size();
				simple_choices.push_back(c);
			}

			pos = terminated ? label_end + 2 : label_end;
		}

		return out;
	}

	void UINpcTalk::layout_simple_choices(const Text& body)
	{
		for (SimpleChoice& c : simple_choices)
		{
			c.pos = body.position_of(c.first);

			// 宽高都另用量：正文是整段折行的结果，拿不到「只有这一段」的边界。
			// maxwidth=0 ⇒ 不折行，量出的就是标签的自然宽；色标由同一段 Text
			// 自己解释，所以 #e 加粗之类的宽度也对得上。
			Text label(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::DARKGREY,
				formatted_text.substr(c.first, c.last - c.first));

			// 高度取布局自身而不是单行行距：带闭合 #l 的标签可以合法跨行
			// （npc/2040030.js 的「我的宠物变成了玩偶\r\n请帮我让它再次活动起来！」），
			// 写死一行高会让下半截点不到。
			c.size = Point<int16_t>(label.width(), label.height());

			// 2026-12-09 083对照 P1：按正文真实折行结果逐物理行记命中片段。
			// position_of 是「字节 pos 落在哪一行」的权威接口（Text.cpp:226-245），
			// 用它在 [first,last) 上采样，按基线 y 归并成若干 (x,w) 段。
			// 这样折行选项第二行回到 TEXT_X 起笔的部分也能点到，对齐原生
			// sub_9A2D01 的跨行合成单逻辑项 + 每行独立命中。
			c.hit_lines.clear();
			if (c.last > c.first)
			{
				const size_t N = c.last - c.first;
				// 逐字节采样即可（标签通常几十字节）：记录每行的 x 最小/最大。
				// y 用基线；宽度是最大 x - 最小 x + 1，另加字宽兜底（advance 跨度）。
				struct Acc { int16_t minx; int16_t maxx; int16_t y; };
				std::vector<Acc> accs;
				for (size_t k = 0; k < N; ++k)
				{
					const size_t bp = c.first + k;
					const Point<int16_t> p = body.position_of(bp);
					// position_of 对落在行外的字节（\r\n、令牌残片）返回 (0,0) 哨兵；
					// 真实行的基线 y 初值就是 linespace(>0)，故 (0,0) 必是哨兵，跳过。
					if (p.x() == 0 && p.y() == 0)
						continue;
					const int16_t ay = p.y();
					Acc* acc = nullptr;
					for (Acc& a : accs)
						if (a.y == ay) { acc = &a; break; }
					if (!acc)
					{
						accs.push_back(Acc{ p.x(), p.x(), ay });
						acc = &accs.back();
					}
					if (p.x() < acc->minx) acc->minx = p.x();
					if (p.x() > acc->maxx) acc->maxx = p.x();
				}
				// A12M 的 CJK 字形推进约 12px（行距 18、宋体 12 号）；作为末字宽兜底。
				const int16_t glyphw = 12;
				for (const Acc& a : accs)
				{
					const int16_t w = static_cast<int16_t>(
						std::max<int16_t>(static_cast<int16_t>(a.maxx - a.minx + glyphw), glyphw));
					c.hit_lines.push_back(SimpleChoice::HitLine{ a.minx, a.y, w });
				}
			}
		}
	}

	void UINpcTalk::apply_dlg_skin(int8_t speaker)
	{
		const char* node = "UtilDlgEx";
		if (speaker == 1)
			node = "UtilDlgEx_Avatar";
		else if (speaker == 2)
			node = "UtilDlgEx_Pet";

		nl::node root = UiAssetResolve::window(node);
		if (!UiAssetResolve::usable(root))
			root = UiAssetResolve::window("UtilDlgEx");
		if (!UiAssetResolve::usable(root))
			return;

		if (root["t"]) top = root["t"];
		if (root["c"]) fill = root["c"];
		if (root["s"]) bottom = root["s"];
		if (root["bar"]) nametag = root["bar"];
		min_height = 8 * fill.height() + 14;
		LOG(LOG_DEBUG, "UINpcTalk: skin=" << node << " speaker=" << static_cast<int>(speaker));
	}

	void UINpcTalk::apply_guide_blinks_from_text(const std::string& tx)
	{
		// Angel sub_9A2DE0：`#` + 'E'/'I'/'S'/'K' → tag code 2/3/4/5
		// → AnalyzeText CT_INFO.type=3、+0x34 = 0/1/2/3 → Draw SetButtonBlink。
		// 小写 #e/#i/#s/#k 是色/图标令牌，不进 KEY_ANI（与原生大小写分叉一致）。
		bool seen[4] = {};
		for (size_t i = 0; i + 1 < tx.size(); ++i)
		{
			if (tx[i] != '#')
				continue;
			uint8_t idx = 0xFF;
			switch (tx[i + 1])
			{
			case 'E': idx = 0; break; // EquipKey
			case 'I': idx = 1; break; // InvenKey
			case 'S': idx = 2; break; // StatKey
			case 'K': idx = 3; break; // SkillKey
			default: break;
			}
			if (idx < 4 && !seen[idx])
			{
				seen[idx] = true;
				if (auto sb = UI::get().get_element<UIStatusBar>())
					sb->start_guide_blink(idx);
				LOG(LOG_DEBUG, "UINpcTalk: KEY_ANI from text tag #"
					<< tx[i + 1] << " idx=" << static_cast<int>(idx));
			}
		}
	}

	void UINpcTalk::change_text(int32_t npcid, int8_t msgtype, int16_t style, int8_t speakerbyte, const std::string& tx)
	{
		change_text(npcid, msgtype, style, speakerbyte, tx, TalkInputParams{});
	}

	void UINpcTalk::change_text(int32_t npcid, int8_t msgtype, int16_t style, int8_t speakerbyte, const std::string& tx,
		const TalkInputParams& input)
	{
		// P2/T4：上一句对话若启过 KEY_ANI，先清；本句再按证据条件重启。
		if (auto sb = UI::get().get_element<UIStatusBar>())
			sb->stop_all_guide_blinks();

		clear_avatar_preview();
		apply_dlg_skin(speakerbyte);
		dlg_speaker = speakerbyte;
		input_params = input;
		input_box_w = 0;
		input_box_h = 0;
		// speaker==1 → UtilDlgEx_Avatar；GetText/Number 走 9A8716，BoxText 走 9A8910 Avatar 支。
		{
			const TalkType wire_ty = get_by_value(msgtype);
			input_avatar_layout = (speakerbyte == 1)
				&& (wire_ty == TalkType::SENDGETTEXT
					|| wire_ty == TalkType::SENDGETNUMBER
					|| wire_ty == TalkType::SENDBOXTEXT);
		}

		msgtype_wire = msgtype;
		type = get_by_value(msgtype);

		if (type == TalkType::SENDOK)
			type = resolve_say_style(style);

		timestep = 0;
		formatted_text_pos = 0;
		// 2026-12-09 083对照 P0：换对话必须把滚动偏移归零。原生每次对话初始化
		// sub_9AC552 清 this[144]/[140]（:9ac59e/:9ac5a4/:9ac5aa）、sub_746DFF 清 :0x746e82。
		// 旧实现 offset 只在构造 :85 初始化一次，上一句滚过后下一句正文按旧偏移上移、
		// 而 slider 每次重建 row=0（:1480）→ 内容/滑块错位。此处归零使两者同源。
		offset = 0;
		formatted_text = format_text(tx, npcid);
		// 大写 #E/#I/#S/#K 已在 format_text 内、strip_simple_choices 之前剥除，
		// 保证选项字节偏移与布局字符串同源（此处不可再 erase，否则偏移错位）。
		// 选项菜单（SENDSIMPLE 且含 choice）关闭打字机：选项命中框是按**全文**布局
		// 反取的，而打字机期间正文是逐步显现的「前缀」，前缀与全文折行不同 → 可见选项
		// 与命中框错位、点不到（拍卖行 9900001 等长菜单 / GM 段尤甚）。选项需立即可点，
		// 故正文直接整段显示，命中框与绘制严格同源。
		draw_text = !(type == TalkType::SENDSIMPLE && !simple_choices.empty());

		const bool avatar_talk = is_avatar_talk();
		const int16_t body_width = avatar_talk ? AVATAR_TEXT_W : TEXT_WIDTH;

		// 折行宽度 = 原生三帧量出来的正文块右缘(474..476) - TEXT_X(166)。
		// 原来 maxwidth=320 起笔在 x162，正文右缘铺到 x482，和右下角「确定」(474..520) 叠住。
		// AskAvatar：IDA sub_9ACC20 a2!=0 → left=110，窗宽 419。
		text = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::DARKGREY, formatted_text, body_width);

		text_block_height = text.height();
		const int16_t text_height = text_block_height;

		// 命中框必须在正文被清空前反取：下面 change_text("") 会把布局丢掉，
		// 而选项的落点只存在于整段文本的折行结果里。
		layout_simple_choices(text);

		// 选项菜单保留全文（draw_text 已为 false，正文即刻整段显示，命中框与绘制同源）；
		// 其余类型清空，交由打字机逐步显现。
		if (draw_text)
			text.change_text("");

		if (avatar_talk)
		{
			// AskAvatar 无 NPC 立绘；预览角色走 setup_avatar_preview。
			speaker = Texture();
			name.change_text("");
		}
		else if ((speakerbyte & 6) == 0)
		{
			// NPC 说话（含 speaker&4 的 npcid override：handler 已按 &4 换了 npcid，
			// 旧代码用 ==0 判会把 speaker=4 误当「无立绘」并清空名牌，自相矛盾）。
			// &1=Avatar、&2=Pet，这两类本来就没有 NPC 立绘。
			// 与 Npc.cpp 对齐用 extend_id：原来的 7 - strid.size() 遇到 8 位 npcid 会无符号下溢，
			// insert(0, 巨值, '0') 抛 length_error，整条对话直接打不开。
			std::string strid = string_format::extend_id(npcid, 7) + ".img";
			nl::node src = entity::node("Npc", strid);
			// 与场上 Npc.cpp:66-72 对齐：跟随 info.link，否则链接模板的 NPC
			// 「场上有立绘、对话无立绘」。
			std::string link = src["info"]["link"];
			if (link.size() > 0)
			{
				nl::node linked = entity::node("Npc", link + ".img");
				if (linked)
					src = linked;
			}
			speaker = src["stand"]["0"];
			// [DIAG] 真机取证：对话框立绘加载结果（节点 OK 但仍不显示 → 是 draw 位置/尺寸问题）。
			diag::trace("[NPC-talk] npcid=" + std::to_string(npcid) + " speaker="
				+ std::to_string(static_cast<int>(speakerbyte)) + " path=" + strid
				+ " src=" + (src ? "OK" : "NULL")
				+ " portrait=" + (speaker.is_valid() ? "OK" : "INVALID")
				+ " wh=" + std::to_string(speaker.width()) + "x" + std::to_string(speaker.height()));
			if (!speaker.is_valid())
			{
				// 缺帧占位，避免对话框左侧一片空白。
				speaker = entity::node("Npc", "0000000.img")["stand"]["0"];
				LOG(LOG_WARN, "[NPC] dialog portrait missing npcid=" << npcid
					<< " path=" << strid << "; fallback 0000000");
			}

			std::string namestr = nl::nx::String["Npc.img"][std::to_string(npcid)]["name"];
			name.change_text(namestr);
			diag::trace("[NPC-talk-name] npcid=" + std::to_string(npcid)
				+ " name=" + namestr);
		}
		else
		{
			speaker = Texture();
			name.change_text("");
		}

		height = min_height;
		show_slider = false;

		if (avatar_talk)
		{
			// 固定窗高 306；正文区高 100（IDA sub_9A3D71 case5），Y=(area-th-6)/2+28。
			height = AVATAR_H;
			if (text_block_height <= AVATAR_TEXT_AREA_H)
				text_draw_y = static_cast<int16_t>(
					(AVATAR_TEXT_AREA_H - text_block_height - 6) / 2 + 28);
			else
				text_draw_y = 22;
		}
		else if (text_height + TEXT_BOTTOM_PAD > height)
		{
			if (text_height + TEXT_BOTTOM_PAD > MAX_HEIGHT)
			{
				// 超上限才考虑滑条；且只有真有超出量（over>0）才挂——旧实现内容仅
				// 略超时也会挂出 rowmax=1 的退化滑条，拖动只能在上下两端跳。
				const int16_t over = static_cast<int16_t>(text_height - (MAX_HEIGHT - TEXT_SLACK));
				height = MAX_HEIGHT;
				if (over > 0)
				{
					show_slider = true;
					// 无极滚动：offset 每格 = 一行行距（正确端实测行距 18px，A12M 同源）。
					// 旧实现按「页」算 rowmax，内容只超一两行时滑条只有上下两档。
					scroll_step = Text::linespace(Text::Font::A12M);
					rowmax = static_cast<int16_t>((over + scroll_step - 1) / scroll_step + 1);
					unitrows = 1;

					// 2026-12-09 下箭头对齐白底：旧 second=slider_y+height-20 使下箭头
					// 左上角落在 top.height()+height-27，箭头纹理（origin 绘制）整体上移，
					// 比白色内容区底边高出一截。把轨道下界下移，使下箭头底边贴近白底底边。
					int16_t slider_y = top.height() - 7;
					slider = Slider(Slider::Type::DEFAULT_SILVER, Range<int16_t>(slider_y, slider_y + height - 4), top.width() - 26, unitrows, rowmax, onmoved);
				}
			}
			else
			{
				// 底部留按钮带：正确端实测 fill_h=244 ≈ 正文布局高 +34。
				height = static_cast<int16_t>(text_height + TEXT_BOTTOM_PAD);
			}
		}

		// IDA sub_9A64FC：装得下 → (content_h - text_h)/2 + t.height + 7；滑条 → 贴顶 +7。
		if (!avatar_talk)
		{
			if (show_slider)
				text_draw_y = static_cast<int16_t>(top.height() + TEXT_Y_PAD);
			else
				text_draw_y = static_cast<int16_t>(
					top.height() + (height - text_block_height) / 2 + TEXT_Y_PAD);
		}

		// GetText/GetNumber/AskBoxText：正文下方留输入栈，正文在剩余区内再居中。
		//   GetText 非 Avatar：9A83F6；BoxText：9ACDF3/9A8910（rows>1 扣 12*rows）。
		input_box_y = 0;
		if (is_input_talk())
		{
			const int16_t stack = input_avatar_layout
				? INPUT_AVATAR_STACK
				: (type == TalkType::SENDBOXTEXT ? box_input_stack() : INPUT_STACK);
			const int16_t need = static_cast<int16_t>(text_block_height + stack);
			if (need > height)
				height = need;
			const int16_t text_area = static_cast<int16_t>(height - stack);
			if (text_area > text_block_height)
				text_draw_y = static_cast<int16_t>(
					top.height() + (text_area - text_block_height) / 2 + TEXT_Y_PAD);
			else
				text_draw_y = static_cast<int16_t>(top.height() + TEXT_Y_PAD);
			input_box_y = static_cast<int16_t>(text_draw_y + text_block_height + 2);
		}

		clear_input_field();

		for (auto& button : buttons)
		{
			button.second->set_active(false);
			button.second->set_state(Button::State::NORMAL);
		}

		// 底带（OK/Close/Yes/No）：y = height + BTN_DY（R25 = wnd≈height+86 的 -26 校准）。
		// Next/Prev：IDA 相对 Close 高 51px ⇒ height + BTN_DY_NEXT。
		// 按钮锚在 s 帧起点（top.height()+height）：见头文件 BTN_*_FROM_S 的实测说明。
		// Avatar 皮肤（dlg_speaker==1）用整块背景、无 t/c/s 拼接，保持旧式 height+const。
		const bool avatar_win = (dlg_speaker == 1);
		const int16_t s_top = static_cast<int16_t>(top.height() + height);
		const int16_t y_bottom = avatar_win ? static_cast<int16_t>(height + BTN_DY)
							   : static_cast<int16_t>(s_top + BTN_DY_FROM_S);
		const int16_t y_next = avatar_win ? static_cast<int16_t>(height + BTN_DY_NEXT)
							   : static_cast<int16_t>(s_top + BTN_NEXT_FROM_S);
		const int16_t dlg_w = top.width() > 0 ? top.width() : static_cast<int16_t>(529);
		const int16_t edge = (dlg_speaker == 1) ? BTN_EDGE_INSET_AVATAR : BTN_EDGE_INSET;
		const int16_t x_ok = static_cast<int16_t>(dlg_w - BTN_OK_RIGHT_INSET);
		const int16_t x_next = static_cast<int16_t>(dlg_w - edge - BTN_NEXT_RIGHT_INSET);
		const int16_t x_prev = static_cast<int16_t>(dlg_w - edge - BTN_PREV_RIGHT_INSET);
		const int16_t x_close = (type == TalkType::SENDSIMPLE) ? BTN_X_CLOSE_LIST : BTN_X_CLOSE;
		const int16_t x_pair_wide = static_cast<int16_t>(BTN_X_RIGHT_WIDE - BTN_PAIR_PITCH);
		// Avatar GetText/Number：OK/Close 用 sub_9A8716 固定槽（H-30 ⇒ y_bottom-4）。
		const int16_t y_input_btn = input_avatar_layout
			? static_cast<int16_t>(y_bottom - BTN_AVATAR_Y_DELTA) : y_bottom;
		if (input_avatar_layout)
			input_box_y = static_cast<int16_t>(y_input_btn - INPUT_AVATAR_EDIT_ABOVE_OK);

		if (buttons.count(Buttons::CLOSE) && (!avatar_talk || input_avatar_layout))
		{
			const int16_t cx = input_avatar_layout ? BTN_AVATAR_CLOSE_X : x_close;
			const int16_t cy = input_avatar_layout ? y_input_btn : y_bottom;
			buttons[Buttons::CLOSE]->set_position(Point<int16_t>(cx, cy));
			buttons[Buttons::CLOSE]->set_active(true);
		}

		auto activate = [&](uint16_t id, Point<int16_t> pos)
		{
			if (!buttons.count(id))
				return;

			buttons[id]->set_position(pos);
			buttons[id]->set_active(true);
		};

		switch (type)
		{
			case TalkType::SENDOK:
			{
				// IDA sub_9A7C8B：无 Next 时 BtOK @ (W-54, H-26)。
				activate(Buttons::OK, Point<int16_t>(x_ok, y_bottom));
				break;
			}
			case TalkType::SENDNEXT:
			{
				activate(Buttons::NEXT, Point<int16_t>(x_next, y_next));
				break;
			}
			case TalkType::SENDPREV:
			{
				activate(Buttons::PREV, Point<int16_t>(x_prev, y_next));
				break;
			}
			case TalkType::SENDNEXTPREV:
			{
				activate(Buttons::PREV, Point<int16_t>(x_prev, y_next));
				activate(Buttons::NEXT, Point<int16_t>(x_next, y_next));
				break;
			}
			case TalkType::SENDYESNO:
			{
				// IDA sub_9A8062：Yes @ W-(2*44+20)、No @ W-44-10；主操作在左。
				// 46 宽钮与 44 槽接近；Q* 回退仍走 R25 宽钮常量。
				const int16_t x_no = x_ok;
				const int16_t x_yes = static_cast<int16_t>(dlg_w - (2 * 44 + 20));
				activate(Buttons::YES, Point<int16_t>(x_yes, y_bottom));
				activate(Buttons::NO, Point<int16_t>(x_no, y_bottom));

				if (!buttons.count(Buttons::YES))
					activate(Buttons::QYES, Point<int16_t>(x_pair_wide, y_bottom));
				if (!buttons.count(Buttons::NO))
					activate(Buttons::QNO, Point<int16_t>(BTN_X_RIGHT_WIDE, y_bottom));
				break;
			}
			case TalkType::SENDACCEPTDECLINE:
			{
				// Angel 无独立 ACCEPT OnCreate；AcceptDecline 复用 OnCreate_YESNO 槽：
				// BtYes @ W-(2*44+20)、BtNo @ W-44-10（正确截图「接受/拒绝」）。
				// 勿优先 QYes/QNo（任务态 this+42），否则会偏离截图橙/粉钮。
				const int16_t x_no_ad = x_ok;
				const int16_t x_yes_ad = static_cast<int16_t>(dlg_w - (2 * 44 + 20));
				activate(Buttons::YES, Point<int16_t>(x_yes_ad, y_bottom));
				activate(Buttons::NO, Point<int16_t>(x_no_ad, y_bottom));

				if (!buttons.count(Buttons::YES))
					activate(Buttons::QYES, Point<int16_t>(x_pair_wide, y_bottom));
				if (!buttons.count(Buttons::NO))
					activate(Buttons::QNO, Point<int16_t>(BTN_X_RIGHT_WIDE, y_bottom));
				break;
			}
			case TalkType::SENDGETNUMBER:
			case TalkType::SENDGETTEXT:
			case TalkType::SENDBOXTEXT:
			{
				// GetText 非 Avatar：9A83F6 OK@(W-54,H-26)；Avatar：9A8716 OK@158。
				// BoxText Avatar：9A8910 OK@176 / Close@218。
				int16_t ok_x = x_ok;
				if (input_avatar_layout)
					ok_x = (type == TalkType::SENDBOXTEXT) ? BTN_BOX_AVATAR_OK_X : BTN_AVATAR_OK_X;
				if (type == TalkType::SENDBOXTEXT && input_avatar_layout && buttons.count(Buttons::CLOSE))
				{
					buttons[Buttons::CLOSE]->set_position(
						Point<int16_t>(BTN_BOX_AVATAR_CLOSE_X, y_input_btn));
				}
				activate(Buttons::OK, Point<int16_t>(ok_x, y_input_btn));
				setup_input_field();
				LOG(LOG_DEBUG, "UINpcTalk: input OK x=" << ok_x
					<< " type=" << static_cast<int>(type)
					<< " input_y=" << input_box_y
					<< " avatar=" << (input_avatar_layout ? 1 : 0)
					<< " box=" << box_cols_eff() << "x" << box_rows_eff());
				break;
			}
			case TalkType::SENDSIMPLE:
			{
				// IDA sub_9A8FEF：BtNext(8193) @ (W-edge-68, H-77) + BtClose(2) @ (10, H-26)。
				activate(Buttons::NEXT, Point<int16_t>(x_next, y_next));
				simple_selected = 0;
				LOG(LOG_DEBUG, "UINpcTalk: SENDSIMPLE activate NEXT x=" << x_next
					<< " y=" << y_next << " choices=" << simple_choices.size());
				break;
			}
			case TalkType::SENDAVATAR:
			case TalkType::SENDMEMBERSHOPAVATAR:
			{
				// IDA sub_9A92C9 固定槽（窗 419×306）
				activate(Buttons::AVATAR_PREV, Point<int16_t>(AVATAR_BTN_PREV_X, AVATAR_BTN_PREV_Y));
				activate(Buttons::AVATAR_NEXT, Point<int16_t>(AVATAR_BTN_NEXT_X, AVATAR_BTN_NEXT_Y));
				activate(Buttons::AVATAR_YES, Point<int16_t>(AVATAR_BTN_YES_X, AVATAR_BTN_BOTTOM_Y));
				activate(Buttons::AVATAR_NO, Point<int16_t>(AVATAR_BTN_NO_X, AVATAR_BTN_BOTTOM_Y));
				activate(Buttons::AVATAR_EXIT, Point<int16_t>(AVATAR_BTN_EXIT_X, AVATAR_BTN_BOTTOM_Y));
				setup_avatar_preview();
				LOG(LOG_INFO, "UINpcTalk: AskAvatar styles=" << avatar_styles.size()
					<< " cat=" << static_cast<int>(avatar_category)
					<< " msgtype=" << static_cast<int>(msgtype_wire));
				break;
			}
			default:
			{
				break;
			}
		}

		// P3/T4 · Angel 真链：CTextAnalyzer::AnalyzeText @0x99e4f1..528
		//   `#E/#I/#S/#K` → CT_INFO.type=3、+0x34=idx0..3 → CUtilDlgEx::Draw @0x9a4256
		//   → SetButtonBlink(idx,1)。本句正文扫标签启 KEY_ANI；关/换句已 stop_all。
		// style 高字节 0..3 作次要回退（脚本偶发塞窗号，不发明默认）。
		apply_guide_blinks_from_text(tx);
		{
			const int guide = (style >> 8) & 0xFF;
			if (guide >= 0 && guide < 4)
			{
				if (auto sb = UI::get().get_element<UIStatusBar>())
					sb->start_guide_blink(static_cast<uint8_t>(guide));
			}
		}

		if (avatar_talk && avatar_backgrnd.is_valid())
		{
			dimension = Point<int16_t>(avatar_backgrnd.width(), avatar_backgrnd.height());
			position = Point<int16_t>(
				static_cast<int16_t>(400 - dimension.x() / 2),
				static_cast<int16_t>(240 - dimension.y() / 2));
		}
		else
		{
			position = Point<int16_t>(400 - top.width() / 2, 240 - height / 2);
			// 命中区 = 壳体重绘高度（t + 正文 + s）。原来写死 height + 120，比实际绘制高出 30 余px，
			// 那段空白会白白吞掉点击（点不到下层的窗口/世界）。
			dimension = Point<int16_t>(top.width(), top.height() + height + bottom.height());
		}

		// Center 策略：上面的 (400,240) 是 800×600 时代常量；非 1280×720 视口居中。
		set_layout_policy(LayoutPolicy::Center);
		reanchor_talk();
		if (input_active)
			setup_input_field();
	}

	void UINpcTalk::update_screen(int16_t, int16_t)
	{
		reanchor_talk();
		if (input_active)
			setup_input_field();
	}

	void UINpcTalk::reanchor_talk()
	{
		// UtilDlgEx 缺失时构造早退，dimension 为 0，居中会把窗口挪出视口。
		if (dimension.x() <= 0)
			return;
		if (!is_avatar_talk() && top.width() <= 0)
			return;

		// 按当前视口居中。原先 1280×720 走 (400,240) 硬编码，那是 800×600 时代的
		// 中心（真中心应为 vieww/2,viewh/2），在大窗口下必然偏左上；且纵向只用
		// height（正文块）忽略了 top/bottom 边条，进一步偏上。统一改为按视口中心，
		// 覆盖所有档位，切回 1280×720 时也重算而非沿用旧坐标。
		center_on_screen();
	}

	bool UINpcTalk::is_input_talk() const
	{
		return type == TalkType::SENDGETTEXT
			|| type == TalkType::SENDGETNUMBER
			|| type == TalkType::SENDBOXTEXT;
	}

	int16_t UINpcTalk::box_cols_eff() const
	{
		return input_params.box_cols > 0 ? input_params.box_cols : static_cast<int16_t>(1);
	}

	int16_t UINpcTalk::box_rows_eff() const
	{
		return input_params.box_rows > 0 ? input_params.box_rows : static_cast<int16_t>(1);
	}

	int16_t UINpcTalk::box_input_stack() const
	{
		// 黑框 h=12*rows+6，外加上下余量（对齐 GetText INPUT_STACK 精神）。
		const int16_t rows = box_rows_eff();
		return static_cast<int16_t>(2 + (12 * rows + 6) + 8);
	}

	void UINpcTalk::setup_input_field()
	{
		if (!is_input_talk())
			return;

		const int16_t dlg_w = top.width() > 0 ? top.width() : static_cast<int16_t>(529);
		int16_t edit_x;
		int16_t edit_y;
		int16_t edit_w;
		int16_t edit_h;
		if (type == TalkType::SENDBOXTEXT)
		{
			const int16_t cols = box_cols_eff();
			const int16_t rows = box_rows_eff();
			const int16_t v3 = static_cast<int16_t>(6 * cols + 4);
			const int16_t v43 = static_cast<int16_t>(12 * rows + 2);
			input_box_w = static_cast<int16_t>(v3 + 3);
			input_box_h = static_cast<int16_t>(v43 + 4);
			if (input_avatar_layout)
			{
				// IDA sub_9A8910 Avatar：Edit @ (19, H-73)，尺寸 (v3, v43)
				edit_x = static_cast<int16_t>(position.x() + INPUT_AVATAR_EDIT_X);
				edit_y = static_cast<int16_t>(position.y() + input_box_y);
				edit_w = v3;
				edit_h = v43;
			}
			else
			{
				const int16_t ileft = input_content_left();
				edit_x = static_cast<int16_t>(position.x() + ileft + 2);
				edit_y = static_cast<int16_t>(position.y() + input_box_y + 3);
				edit_w = static_cast<int16_t>(v3 - 2);
				edit_h = v43;
			}
		}
		else if (input_avatar_layout)
		{
			// IDA sub_9A8716：Edit @ (19, H-73)，226×15
			edit_x = static_cast<int16_t>(position.x() + INPUT_AVATAR_EDIT_X);
			edit_y = static_cast<int16_t>(position.y() + input_box_y);
			edit_w = INPUT_AVATAR_EDIT_W;
			edit_h = INPUT_AVATAR_EDIT_H;
		}
		else
		{
			// IDA sub_9A83F6 / sub_9ACC20：Edit @ (left+2, …)；left = (speaker&6)?25:157
			const int16_t ileft = input_content_left();
			edit_x = static_cast<int16_t>(position.x() + ileft + 2);
			edit_y = static_cast<int16_t>(position.y() + input_box_y + 3);
			edit_w = static_cast<int16_t>(dlg_w - (2 * ileft + 2));
			edit_h = INPUT_EDIT_H;
		}
		const Point<int16_t> tl(edit_x, edit_y);
		const Point<int16_t> br(static_cast<int16_t>(edit_x + edit_w),
			static_cast<int16_t>(edit_y + edit_h));
		size_t limit = (type == TalkType::SENDGETNUMBER) ? 10u : 64u;
		if (type == TalkType::SENDBOXTEXT)
		{
			const int32_t cap = static_cast<int32_t>(box_cols_eff()) * static_cast<int32_t>(box_rows_eff());
			limit = cap > 0 ? static_cast<size_t>(cap) : 64u;
		}
		else if (input_params.edit_maxlen > 0)
		{
			limit = static_cast<size_t>(input_params.edit_maxlen);
		}
		const std::string keep = input_active ? input_field.get_text() : std::string();
		std::string initial = keep;
		if (initial.empty())
		{
			if (type == TalkType::SENDGETTEXT || type == TalkType::SENDBOXTEXT)
				initial = input_params.def_text;
			else if (input_params.has_number_bounds || input_params.def_number != 0)
				initial = std::to_string(input_params.def_number);
		}

		const int16_t marker_h = (type == TalkType::SENDBOXTEXT && edit_h > 14)
			? static_cast<int16_t>(edit_h - 2) : static_cast<int16_t>(12);
		input_field = Textfield(
			Text::Font::A12M,
			Text::Alignment::LEFT,
			Color::Name::BLACK,
			Rectangle<int16_t>(tl, br),
			limit,
			marker_h);
		input_field.set_accept_unicode(type == TalkType::SENDGETTEXT || type == TalkType::SENDBOXTEXT);
		input_field.set_text_shift(Point<int16_t>(1, 11));
		if (!initial.empty())
			input_field.change_text(initial);
		input_field.set_enter_callback(
			[this](std::string)
			{
				if (dispatch_input_field())
				{
					clear_input_field();
					deactivate();
				}
			});
		input_field.set_state(Textfield::State::FOCUSED);
		UI::get().focus_textfield(&input_field);
		input_active = true;
	}

	void UINpcTalk::clear_input_field()
	{
		if (!input_active && input_field.get_state() == Textfield::State::DISABLED)
			return;

		input_field.set_state(Textfield::State::DISABLED);
		UI::get().remove_textfield();
		input_active = false;
	}

	int16_t UINpcTalk::input_content_left() const
	{
		// IDA sub_9ACC20：this[441]=(speaker&6)!=0 → content_left 25，否则 157。
		// Pet speaker=2 置位；Avatar speaker=1 的 (1&6)==0 仍 157（且走 9A8716 固定槽）。
		if ((static_cast<uint8_t>(dlg_speaker) & 6u) != 0)
			return INPUT_LEFT_PET;
		return INPUT_LEFT;
	}

	void UINpcTalk::show_input_tip(const std::string& message)
	{
		// IDA sub_9AB50A 失败 → sub_9929DD（Notice tip，不关对话窗）。
		input_field.set_state(Textfield::State::DISABLED);
		UI::get().emplace<UIOk>(message, [this](bool)
		{
			if (input_active)
			{
				input_field.set_state(Textfield::State::FOCUSED);
				UI::get().focus_textfield(&input_field);
			}
			if (buttons.count(Buttons::OK))
				buttons[Buttons::OK]->set_state(Button::State::NORMAL);
		});
		LOG(LOG_DEBUG, "UINpcTalk: input tip len=" << message.size());
	}

	bool UINpcTalk::dispatch_input_field()
	{
		if (!input_active)
			return false;

		const std::string s = input_field.get_text();
		if (type == TalkType::SENDBOXTEXT)
		{
			// IDA sub_9AB50A dlgType==8：无 minLen 校验，直接收口。
			NpcTalkMorePacket(NpcTalkMorePacket::AskBoxText{}, s).dispatch();
			LOG(LOG_INFO, "UINpcTalk: AskBoxText OK len=" << s.size()
				<< " cols=" << box_cols_eff() << " rows=" << box_rows_eff());
			return true;
		}
		if (type == TalkType::SENDGETTEXT)
		{
			// IDA sub_9AB50A：内部 dlgType==3 时 len < this+0xDC → tip 821；线参常为 0。
			if (static_cast<int32_t>(s.size()) < input_params.text_min_len)
			{
				LOG(LOG_DEBUG, "UINpcTalk: GetText reject len=" << s.size()
					<< " min=" << input_params.text_min_len);
				show_input_tip(format_tip(TIP_821, input_params.text_min_len));
				return false;
			}
			NpcTalkMorePacket(s).dispatch();
			LOG(LOG_DEBUG, "UINpcTalk: GetText enter len=" << s.size());
			return true;
		}
		if (type == TalkType::SENDGETNUMBER)
		{
			// IDA sub_9AB50A：内部 dlgType==2 — 全数字、atoi64、min/max（this+0xD0/0xD4）。
			// tip 817 非数字；818 <min；819 >max / 越界负；空串 → atoi64=0 再走 min。
			for (unsigned char ch : s)
			{
				if (ch < '0' || ch > '9')
				{
					LOG(LOG_DEBUG, "UINpcTalk: GetNumber reject non-digit");
					show_input_tip(tip_text(TIP_817));
					return false;
				}
			}
			try
			{
				const long long n64 = s.empty() ? 0LL : std::stoll(s);
				if (n64 < 0 || n64 > static_cast<long long>(INT32_MAX))
				{
					const int32_t tip_max = input_params.has_number_bounds
						? input_params.max_number : INT32_MAX;
					show_input_tip(format_tip(TIP_819, tip_max));
					return false;
				}
				const int32_t n = static_cast<int32_t>(n64);
				if (input_params.has_number_bounds)
				{
					if (n < input_params.min_number)
					{
						LOG(LOG_DEBUG, "UINpcTalk: GetNumber reject <min " << n
							<< "<" << input_params.min_number);
						show_input_tip(format_tip(TIP_818, input_params.min_number));
						return false;
					}
					if (n > input_params.max_number)
					{
						LOG(LOG_DEBUG, "UINpcTalk: GetNumber reject >max " << n
							<< ">" << input_params.max_number);
						show_input_tip(format_tip(TIP_819, input_params.max_number));
						return false;
					}
				}
				// IDA sub_9AB50A：min/max 通过后 len(this+0xE8) < this+0xDC → tip 820。
				// 线路径 9AC732 a5=0，正常 AskNumber 不弹；仅 number_min_digits>0 可见。
				if (input_params.number_min_digits > 0
					&& static_cast<int32_t>(s.size()) < input_params.number_min_digits)
				{
					LOG(LOG_DEBUG, "UINpcTalk: GetNumber reject digits=" << s.size()
						<< " min=" << input_params.number_min_digits);
					show_input_tip(format_tip(TIP_820, input_params.number_min_digits));
					return false;
				}
				NpcTalkMorePacket(NpcTalkMorePacket::GetNumber{}, n).dispatch();
				LOG(LOG_DEBUG, "UINpcTalk: GetNumber enter=" << n);
				return true;
			}
			catch (...)
			{
				show_input_tip(tip_text(TIP_817));
				return false;
			}
		}
		return false;
	}

	bool UINpcTalk::is_avatar_talk() const
	{
		return type == TalkType::SENDAVATAR || type == TalkType::SENDMEMBERSHOPAVATAR;
	}

	void UINpcTalk::clear_avatar_preview()
	{
		avatar_active = false;
		avatar_styles.clear();
		avatar_selected = 0;
		avatar_show_new = true;
		avatar_category = 1;
		avatar_style_name.change_text("");
	}

	void UINpcTalk::setup_avatar_preview()
	{
		avatar_styles = input_params.style_ids;
		avatar_selected = 0;
		avatar_show_new = true;
		avatar_active = !avatar_styles.empty();

		if (avatar_styles.empty())
		{
			LOG(LOG_WARN, "UINpcTalk: AskAvatar empty styles");
			return;
		}

		// IDA sub_9AC92C：style/10000 → 2=face(0) / 3=hair(1) / else=skin(2)
		const int32_t first = avatar_styles.front();
		const int32_t kind = first / 10000;
		if (kind == 2)
			avatar_category = 0;
		else if (kind == 3)
			avatar_category = 1;
		else
			avatar_category = 2;

		avatar_base = Stage::get().get_player().get_look();
		avatar_base.set_direction(false);
		avatar_preview = avatar_base;
		apply_avatar_selection();
		refresh_avatar_toggle_buttons();
	}

	void UINpcTalk::apply_avatar_selection()
	{
		if (avatar_styles.empty())
			return;

		if (avatar_selected < 0)
			avatar_selected = static_cast<int32_t>(avatar_styles.size()) - 1;
		if (static_cast<size_t>(avatar_selected) >= avatar_styles.size())
			avatar_selected = 0;

		const int32_t style_id = avatar_styles[static_cast<size_t>(avatar_selected)];
		avatar_preview = avatar_base;
		avatar_preview.set_direction(false);

		// IDA sub_9AA69E：cat0→face / cat1→hair / cat2→skin
		if (avatar_category == 0)
			avatar_preview.set_face(style_id);
		else if (avatar_category == 1)
			avatar_preview.set_hair(style_id);
		else
			avatar_preview.set_body(style_id);

		std::string style_label;
		if (avatar_category == 0 && avatar_preview.get_face())
			style_label = avatar_preview.get_face()->get_name();
		else if (avatar_category == 1 && avatar_preview.get_hair())
			style_label = avatar_preview.get_hair()->get_name();
		else if (avatar_category == 2 && avatar_preview.get_body())
			style_label = avatar_preview.get_body()->get_name();
		avatar_style_name.change_text(style_label);
	}

	void UINpcTalk::refresh_avatar_toggle_buttons()
	{
		// IDA：show_new(this+67)==1 → BtOff 可见；==0 → BtOn 可见（互斥）
		if (buttons.count(Buttons::AVATAR_OFF))
		{
			buttons[Buttons::AVATAR_OFF]->set_position(
				Point<int16_t>(AVATAR_BTN_TOGGLE_X, AVATAR_BTN_BOTTOM_Y));
			buttons[Buttons::AVATAR_OFF]->set_active(avatar_show_new);
			buttons[Buttons::AVATAR_OFF]->set_state(Button::State::NORMAL);
		}
		if (buttons.count(Buttons::AVATAR_ON))
		{
			buttons[Buttons::AVATAR_ON]->set_position(
				Point<int16_t>(AVATAR_BTN_TOGGLE_X, AVATAR_BTN_BOTTOM_Y));
			buttons[Buttons::AVATAR_ON]->set_active(!avatar_show_new);
			buttons[Buttons::AVATAR_ON]->set_state(Button::State::NORMAL);
		}
	}

	void UINpcTalk::cycle_avatar_style(int delta)
	{
		if (avatar_styles.empty())
			return;

		const int32_t n = static_cast<int32_t>(avatar_styles.size());
		avatar_selected = (avatar_selected + delta) % n;
		if (avatar_selected < 0)
			avatar_selected += n;
		apply_avatar_selection();
		LOG(LOG_DEBUG, "UINpcTalk: AskAvatar sel=" << avatar_selected
			<< " id=" << avatar_styles[static_cast<size_t>(avatar_selected)]);
	}

	void UINpcTalk::dispatch_avatar_ok()
	{
		const int8_t sel = static_cast<int8_t>(avatar_selected & 0xFF);
		NpcTalkMorePacket(NpcTalkMorePacket::AskAvatar{}, msgtype_wire, sel).dispatch();
		LOG(LOG_INFO, "UINpcTalk: AskAvatar OK msgtype=" << static_cast<int>(msgtype_wire)
			<< " sel=" << static_cast<int>(sel));
	}

	void UINpcTalk::dispatch_avatar_cancel()
	{
		// IDA AskAvatar(74713D) Close 静默；MembershopAvatar(74730B) 恒发 (8,0)。
		// 本仓统一发 (msgtype,0)，对齐 Membershop 与 s9 NPCMoreTalkHandler，避免脚本挂死。
		NpcTalkMorePacket(msgtype_wire, 0).dispatch();
		LOG(LOG_INFO, "UINpcTalk: AskAvatar cancel msgtype=" << static_cast<int>(msgtype_wire));
	}
}
