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

#include "../UIElement.h"

#include "../Components/Slider.h"
#include "../Components/Textfield.h"

#include "../../Graphics/Geometry.h"
#include "../../Graphics/Text.h"
#include "../../Character/Look/CharLook.h"

#include <string>
#include <utility>
#include <vector>

namespace ms
{
	class UINpcTalk : public UIElement
	{
	public:
		// Wire msgtype values (BeiDou / v83):
		// 0=Say(OK/Next/Prev via style), 1=YesNo, 2=GetText, 3=GetNumber,
		// 4=Simple, 7=AskAvatar, 8=MembershopAvatar, 12=AcceptDecline, 13=AskBoxText
		enum TalkType : int8_t
		{
			NONE = -1,
			SENDOK = 0,
			SENDYESNO = 1,
			SENDGETTEXT = 2,
			SENDGETNUMBER = 3,
			SENDSIMPLE = 4,
			SENDAVATAR = 7,
			SENDMEMBERSHOPAVATAR = 8,
			SENDACCEPTDECLINE = 12,
			SENDBOXTEXT = 13,
			// Style-derived variants of SENDOK (not wire values)
			SENDNEXT = 100,
			SENDNEXTPREV = 101,
			SENDPREV = 102
		};

		static constexpr Type TYPE = UIElement::Type::NPCTALK;
		static constexpr bool FOCUSED = true;
		static constexpr bool TOGGLED = false;

		UINpcTalk();

		void draw(float inter) const override;
		void update() override;
		// 多分辨率：视口变化后按新屏幕重锚对话窗。
		void update_screen(int16_t new_width, int16_t new_height) override;

		Cursor::State send_cursor(bool clicked, Point<int16_t> cursorpos) override;
		void send_key(int32_t keycode, bool pressed, bool escape) override;
		void send_scroll(double yoffset) override;

		UIElement::Type get_type() const override;

		// GetText/GetNumber 线参（BeiDou PacketCreator.getNPCTalkText/Num + IDA sub_9AC732/9AC7CB）
		struct TalkInputParams
		{
			std::string def_text;
			int32_t def_number = 0;
			int32_t min_number = 0;
			int32_t max_number = 0;
			// GetNumber 包内带了 def/min/max 时置位；未置位则只做本地空/非 int 校验
			bool has_number_bounds = false;
			// GetText：746A8B 首 short → 9AC7CB a3 → this+0xDC；仅当 >0 触发 tip 821
			int32_t text_min_len = 0;
			// Edit 字符上限：AskNumber 助手常传 10→this+0xCC；GetText 次 short 为 0 则用默认
			int32_t edit_maxlen = 0;
			// GetNumber：9AC732 a5 → this+0xDC；线路径恒 0，tip 820 仅人为 >0 时可见
			int32_t number_min_digits = 0;
			// AskAvatar / MembershopAvatar：style id 列表（发型/脸型/肤色）
			std::vector<int32_t> style_ids;
			// AskBoxText：746C46 → 9AC811 this+224/228（cols/rows）；容量 cols*rows
			int16_t box_cols = 0;
			int16_t box_rows = 0;
		};

		void change_text(int32_t npcid, int8_t msgtype, int16_t style, int8_t speaker, const std::string& text);
		void change_text(int32_t npcid, int8_t msgtype, int16_t style, int8_t speaker, const std::string& text,
			const TalkInputParams& input);

	protected:
		Button::State button_pressed(uint16_t buttonid) override;

	private:
		// 1280×720 保留原生 (400,240) 定位；其它档位按视口居中。
		void reanchor_talk();

		TalkType get_by_value(int8_t value);
		TalkType resolve_say_style(int16_t style) const;
		std::string format_text(const std::string& tx, const int32_t& npcid);
		int8_t wire_msgtype() const;
		// speaker 0=NPC→UtilDlgEx；1=玩家→UtilDlgEx_Avatar；2=宠物→UtilDlgEx_Pet
		void apply_dlg_skin(int8_t speaker);

		static constexpr int16_t MAX_HEIGHT = 248;

		// 正文块位置：三张原生对话帧（528x261 / 526x349 / 523x203）逐列量的暗字像素边界，
		// 左缘 163..170、右缘 474..476，取中位 166 + 折行宽 310（= 右缘 476）。
		// 原来写死 x=162/166 + maxwidth=320 会把正文铺到 x482，和右下角「确定」(474..520) 叠住。
		// 正文 Y：IDA CUtilDlgEx::LayoutControls 路径（BeiDou sub_9A64FC）在正文装得下时
		//   y = (content_h - text_h) / 2 + t.height + 7；装不下（滑条）则贴 content 顶 +7。
		// 运行时写入 text_draw_y，禁止再写死 48。
		static constexpr int16_t TEXT_X = 166;
		static constexpr int16_t TEXT_WIDTH = 310;
		// 正文可视区上下各留的余量（沿用原实现的 18px），翻页步长 = 壳高 - 该余量。
		static constexpr int16_t TEXT_SLACK = 18;
		// 正文块下缘到 fill 底的按钮留白：正确端截图实测 fill_h=244、正文墨迹底距
		// fill 底 ≈31px（折算布局高度 +34）。不加时 fill 恰好被正文占满，下页钮压末行。
		static constexpr int16_t TEXT_BOTTOM_PAD = 34;
		// IDA sub_9A64FC 非 Avatar/Pet 时正文绘制点相对几何居中再 +7。
		static constexpr int16_t TEXT_Y_PAD = 7;

		// 底带按钮槽位（窗口左上为原点）。UtilDlgEx 里每个按钮的 origin 都是 (0,0)，
		// 所以位置只能由这里给；不给就会全部叠在窗口左上角。
		// 尺寸取自 .nxcache/UI.nx：BtClose 85x19 / BtOK,BtYes,BtNo,BtNext,BtPrev 46x18 / BtQ* 57x17。
		// 纵向底带 BTN_DY=49：两张独立原生帧互证（R25）。
		//（并行会话重校 BTN_DY_NEXT 时把这一行连带删了，cpp:1284 仍在用 ⇒ 补回）
		static constexpr int16_t BTN_DY = 49;
		// Next/Prev 纵向：按正确端截图逐像素实测重校——下页钮顶 = fill 底上方 21px
		// （fill 底 y=264、钮顶 y=243）。窗内坐标 = top.height() + height - 21，
		// top.height()≈11（UtilDlgEx t 帧，与原生同资产）⇒ -10。旧值 -2 会压到末行正文上。
		// Next/Prev 纵向：按正确端截图逐像素实测，相对 s 帧（底帧 58px、蓝条即其下半段）起点定位。
		// 旧实现用 height+const 假设顶帧 11px（实测 UtilDlgEx t=28 / s=58），故改为 s 边界：
		//   下页/上页 顶 = s 起点 -25（白区右下角）；Close/OK/Yes/No 顶 = s 起点 +26（蓝条上）。
		static constexpr int16_t BTN_DY_NEXT = -10;  // 仅 Avatar 皮肤沿用旧式（其无 t/c/s 拼接）
		static constexpr int16_t BTN_NEXT_FROM_S = -25;
		// 2026-11-28 用户确认「偏上」，按实拍像素实测（按钮中心249 vs 蓝带中心254）
		// 下移 5px：26 → 31。注意 08-31-42 首轮我因读数方向与你体感矛盾而未改，
		// 现你明确确认偏上，按读数执行。
		static constexpr int16_t BTN_DY_FROM_S = 31;
		// 横向（IDA，相对窗宽 W=top.width()）：
		//   BtOK          = W - 54          （R25 参考帧 474 = 528-54，曾误当成 Next）
		//   BtNext/BtPrev = W - inset - 68 / W - inset - 122（inset=10；Avatar 皮肤 inset=140）
		//   BtClose       = 9（TEXT）/ 10（LIST）
		// QYes/QNo 仍用 R25 像素：宽钮右位 466、成对间距 65。
		static constexpr int16_t BTN_OK_RIGHT_INSET = 54;
		static constexpr int16_t BTN_NEXT_RIGHT_INSET = 68;
		static constexpr int16_t BTN_PREV_RIGHT_INSET = 122;
		static constexpr int16_t BTN_EDGE_INSET = 10;
		static constexpr int16_t BTN_EDGE_INSET_AVATAR = 140;
		static constexpr int16_t BTN_X_CLOSE = 9;
		static constexpr int16_t BTN_X_CLOSE_LIST = 10;
		static constexpr int16_t BTN_X_RIGHT_WIDE = 466;
		static constexpr int16_t BTN_PAIR_PITCH = 65;

		// GetText/GetNumber 输入槽（IDA sub_9A83F6 / sub_9ACC20）：
		//   content_left = (speaker&6)!=0 ? 25 : 157（Pet speaker=2 置位；非 Avatar 布局）；
		//   黑框 h=18、白底 h=16、Edit h=14；
		//   黑框 y = content_top + text_h + 2，白底 +3，Edit +5；宽 = W - 2*left ± 边。
		static constexpr int16_t INPUT_LEFT = 157;
		static constexpr int16_t INPUT_LEFT_PET = 25; // IDA sub_9ACC20 + this[441]
		static constexpr int16_t INPUT_BLACK_H = 18;
		static constexpr int16_t INPUT_WHITE_H = 16;
		static constexpr int16_t INPUT_EDIT_H = 14;
		static constexpr int16_t INPUT_STACK = static_cast<int16_t>(2 + INPUT_BLACK_H + 8);
		// Avatar 变体（IDA sub_9A8716，a1[41]/speaker 头像态）：无黑白框；
		//   Edit(1000)=(19, H-73) 226×15；BtOK=(158,H-30)；BtClose=(208,H-30)。
		// 本仓 H-26 ≈ height+BTN_DY ⇒ H-30 = height+BTN_DY-4；Edit 相对 OK 高 43。
		static constexpr int16_t INPUT_AVATAR_EDIT_X = 19;
		static constexpr int16_t INPUT_AVATAR_EDIT_W = 226;
		static constexpr int16_t INPUT_AVATAR_EDIT_H = 15;
		static constexpr int16_t INPUT_AVATAR_EDIT_ABOVE_OK = 43;
		static constexpr int16_t BTN_AVATAR_OK_X = 158;
		static constexpr int16_t BTN_AVATAR_CLOSE_X = 208;
		static constexpr int16_t BTN_AVATAR_Y_DELTA = 4; // H-30 vs 非 Avatar H-26
		static constexpr int16_t INPUT_AVATAR_STACK = 56; // 预留正文下输入带（约 H-73 带）
		// AskBoxText Avatar（IDA sub_9A8910 this+164!=0）：BtOK/Close 与 GetText Avatar 不同。
		static constexpr int16_t BTN_BOX_AVATAR_OK_X = 176;
		static constexpr int16_t BTN_BOX_AVATAR_CLOSE_X = 218;
		// SENDSIMPLE 选中态（IDA sub_9A3E9F）：黑 1px 底线 + #919191 虚线（3 on / 3 off），宽 = 标签宽+8。
		static constexpr int16_t SIMPLE_UL_EXT = 8;
		static constexpr uint8_t SIMPLE_DASH_R = 0x91;
		static constexpr uint8_t SIMPLE_DASH_G = 0x91;
		static constexpr uint8_t SIMPLE_DASH_B = 0x91;

		// AskAvatar（IDA sub_9A92C9 / sub_9A3CED / UtilDlgEx_Avatar）：
		// 固定窗 419×306；正文 left=110；预览脚点 (207,245)；底钮 y=281。
		static constexpr int16_t AVATAR_W = 419;
		static constexpr int16_t AVATAR_H = 306;
		static constexpr int16_t AVATAR_TEXT_X = 110;
		static constexpr int16_t AVATAR_TEXT_W = 289;
		static constexpr int16_t AVATAR_TEXT_AREA_H = 100;
		static constexpr int16_t AVATAR_LOOK_X = 207;
		static constexpr int16_t AVATAR_LOOK_Y = 245;
		static constexpr int16_t AVATAR_NAMETAG_X = 123;
		static constexpr int16_t AVATAR_NAMETAG_Y = 246;
		static constexpr int16_t AVATAR_BTN_PREV_X = 15;
		static constexpr int16_t AVATAR_BTN_PREV_Y = 195;
		static constexpr int16_t AVATAR_BTN_NEXT_X = 341;
		static constexpr int16_t AVATAR_BTN_NEXT_Y = 195;
		static constexpr int16_t AVATAR_BTN_YES_X = 314;
		static constexpr int16_t AVATAR_BTN_NO_X = 363;
		static constexpr int16_t AVATAR_BTN_EXIT_X = 9;
		static constexpr int16_t AVATAR_BTN_TOGGLE_X = 172;
		static constexpr int16_t AVATAR_BTN_BOTTOM_Y = 281;

		enum Buttons
		{
			ALLLEVEL,
			CLOSE,
			MYLEVEL,
			NEXT,
			NO,
			OK,
			PREV,
			QAFTER,
			QCNO,
			QCYES,
			QGIVEUP,
			QNO,
			QSTART,
			QYES,
			YES,
			// AskAvatar 专用（UtilDlgEx_Avatar + Basic BtOK2/BtCancel2；不覆盖普通对话钮）
			AVATAR_PREV,
			AVATAR_NEXT,
			AVATAR_YES,
			AVATAR_NO,
			AVATAR_EXIT,
			AVATAR_OFF,
			AVATAR_ON
		};

		Texture top;
		Texture fill;
		Texture bottom;
		Texture nametag;
		Texture speaker;
		// AskAvatar 整窗底图（UtilDlgEx_Avatar/backgrnd 419×306）与样式名牌
		Texture avatar_backgrnd;
		Texture avatar_nametag;
		Text avatar_style_name;

		Text text;
		Text name;

		int16_t height;
		int16_t offset;
		int16_t unitrows;
		int16_t rowmax;
		// 滑条滚动步长（px/格）= A12M 行距；正文滚动像素 = offset * scroll_step。
		int16_t scroll_step = 18;
		// 标题带拖拽状态（原生 NPC 对话窗可按住顶部标题区拖动整窗）
		bool dlg_dragging = false;
		Point<int16_t> dlg_drag_offset = Point<int16_t>();
		int16_t min_height;
		// 正文绘制点 y（窗内坐标）。change_text 按 IDA 居中公式写入；SENDSIMPLE 命中同值。
		int16_t text_draw_y;
		int16_t text_block_height;
		int8_t dlg_speaker;

		bool show_slider;
		bool draw_text;
		Slider slider;
		TalkType type;
		int8_t msgtype_wire;
		std::string formatted_text;
		size_t formatted_text_pos;
		uint16_t timestep;

		// SENDSIMPLE：#Lindex#label#l 解析后的可点选项。
		// 原生链接是**行内**排版（脚本用 \t 把三项排成一行、\r\n 分行），所以选项
		// 不是独立控件：正文照原样画，这里只记它在布局结果里的落点。
		struct SimpleChoice
		{
			int32_t selection = 0;
			// 标签在剥掉令牌后的正文里的字节区间
			size_t first = 0;
			size_t last = 0;
			// 由 layout_simple_choices() 从正文布局反取（相对正文绘制原点）
			Point<int16_t> pos;
			Point<int16_t> size;
			// 2026-12-09 083对照：标签在正文里折行时，每行一个命中片段。
			// 原生 sub_9A2D01 把跨行标签合成单逻辑项、每行按 elem[28]/[36] 单独命中；
			// 单一 pos/size 会让折行后第二行左半（回到 TEXT_X 起笔）点不到。
			// x/y 为窗内相对正文绘制原点，w 为该物理行上标签覆盖的像素宽。
			struct HitLine
			{
				int16_t x;
				int16_t y;   // 基线
				int16_t w;
			};
			std::vector<HitLine> hit_lines;
		};
		std::vector<SimpleChoice> simple_choices;
		// SENDSIMPLE 当前高亮项（键盘/悬停）。IDA CUtilDlgEx::OnButtonClicked
		// (BeiDou sub_9AB92A) dlgType==4：BtNext(id=8193) 读 list[cur].sel 后收口；
		// 点 #L 仍可直接发 selection，下项钮发当前高亮项。
		int32_t simple_selected = 0;

		// GetText/GetNumber/AskBoxText：内嵌输入；非本类型时 DISABLED。
		// AskBoxText Edit id=1003（IDA sub_9A8910）；本仓仍复用 Textfield。
		Textfield input_field;
		bool input_active = false;
		int16_t input_box_y = 0;
		// AskBoxText 黑框尺寸（IDA：黑 w=6*cols+7、h=12*rows+6）
		int16_t input_box_w = 0;
		int16_t input_box_h = 0;
		TalkInputParams input_params;
		bool input_avatar_layout = false;

		// AskAvatar 预览：基貌 + 当前选中样式；avatar_show_new=true 时画预览（IDA this+67）
		CharLook avatar_base;
		CharLook avatar_preview;
		std::vector<int32_t> avatar_styles;
		int32_t avatar_selected = 0;
		bool avatar_show_new = true;
		// 0=face / 1=hair / 2=skin（IDA sub_9AC92C style_id/10000）
		int8_t avatar_category = 1;
		bool avatar_active = false;

		std::function<void(bool)> onmoved;

		// 把 #L<n>#label#l 就地拆成正文里的 label + 可点区间，返回剥掉令牌后的文本
		std::string strip_simple_choices(const std::string& tx);
		// 正文 Text 建好布局后，把字节区间换算成命中框
		void layout_simple_choices(const Text& body);
		// SENDSIMPLE：发当前高亮项的 selection（下项钮 / SoftKey 共用）
		bool dispatch_simple_selection();
		// GetText/GetNumber/AskBoxText：布置/刷新内嵌输入框几何与焦点
		void setup_input_field();
		void clear_input_field();
		bool dispatch_input_field();
		bool is_input_talk() const;
		// AskBoxText：钳后的 cols/rows（包内 ≤0 时升为 1）
		int16_t box_cols_eff() const;
		int16_t box_rows_eff() const;
		int16_t box_input_stack() const;
		// 校验失败 tip（IDA sub_9AB50A → sub_9929DD，StringPool 817–821；含 tip 820 位数下限）
		void show_input_tip(const std::string& message);
		int16_t input_content_left() const;
		bool is_avatar_talk() const;
		void clear_avatar_preview();
		void setup_avatar_preview();
		void apply_avatar_selection();
		void refresh_avatar_toggle_buttons();
		void cycle_avatar_style(int delta);
		void dispatch_avatar_ok();
		void dispatch_avatar_cancel();
		// P3：扫正文 #E/#I/#S/#K → StatusBar KEY_ANI idx 0..3（Angel AnalyzeText→Draw）。
		void apply_guide_blinks_from_text(const std::string& tx);
	};
}
