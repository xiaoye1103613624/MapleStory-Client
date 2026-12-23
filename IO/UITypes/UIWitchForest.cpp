//////////////////////////////////////////////////////////////////////////////////
// UIWitchForest.cpp — 192 魔女森林抽奖窗 · 全链路接入实现
//////////////////////////////////////////////////////////////////////////////////
#include "UIWitchForest.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../Components/AreaButton.h"
#include "../../Audio/Audio.h"
#include "../../Net/Packets/WitchForestPackets.h"
#include "../../Data/ItemData.h"
#include "../../Util/UiAssetResolve.h"

#include <algorithm>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// 引擎语义（DrawArgument.h:134 / Texture.cpp:111）：Texture::draw(P) 的位图左上 = P - WZ origin。
	// WZ canvas 的 origin 就是从「窗口左上角」到锚点的偏移，因此绘制一律传窗口 position(org)：
	//   org - origin = (-origin) + org = 由 origin 自动落到设计位置。
	// 绝不可再叠加窗口中心/2 —— 那会把 origin 抵消掉，导致所有节点塌到窗口中心（历史 bug）。

	// 弹窗 394x148（WZ popUp/backgrnd），窗口 803x713。居中锚点 = (204,282)。
	static Point<int16_t> popup_center_anchor()
	{
		return Point<int16_t>(static_cast<int16_t>((803 - 394) / 2),
		                      static_cast<int16_t>((713 - 148) / 2));
	}

	// 2026-12-16 真机排版还原：道具图标居中于槽位。
	// DrawArgument::get_rectangle:134 `rlt = pos - center - origin`，绘制左上 = pos - origin。
	// 道具 icon 的 WZ origin.y≈32（底边锚点），旧代码只按 (glow - w/2) 传 pos、未补偿 origin，
	// 导致图标整体上移一个 origin（真机截图：图标贴在槽位上沿、光晕在下方）。
	// 与 UICashShop::draw_icon_in_slot:396-421 同口径：pos = 目标左上 + origin。
	// 2026-12-22 RCA：上一版用 min(box)/maxdim 算 scale，box=151x116 撑满使 scale 冲到 2.0
	// 上限、图标被放大 2 倍（真机截图药水图标比参考端大近一倍）。参考端奖励格图标是原生
	// item icon 尺寸，不放大。改为 scale=1.0 原生尺寸，仅居中 + 补 origin。
	static void draw_icon_centered(const Texture& icon, Point<int16_t> center,
	                               int16_t box_w, int16_t box_h, float fade)
	{
		if (!icon) return;
		const Point<int16_t> dim = icon.get_dimensions();
		const float scale = 1.0f;
		const Point<int16_t> inset(
			static_cast<int16_t>((box_w - dim.x() * scale) / 2),
			static_cast<int16_t>((box_h - dim.y() * scale) / 2));
		const Point<int16_t> orgp = icon.get_origin();
		const Point<int16_t> anchor = center + inset + Point<int16_t>(
			static_cast<int16_t>(orgp.x() * scale),
			static_cast<int16_t>(orgp.y() * scale));
		icon.draw(DrawArgument(anchor, scale, scale) + fade);
	}

	UIWitchForest::UIWitchForest()
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 24);
		layout_policy = LayoutPolicy::SavedPosClamped;
		info = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "");
		result_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW, "");
		anim_hint = Text(Text::Font::A12B, Text::Alignment::CENTER, Color::Name::WHITE, "按空格键立刻确认结果");

#ifdef USE_NX
		nl::node root = nl::nx::UI["UIWindowCN.img"]["CN_50100"];
		if (UiAssetResolve::usable(root))
		{
			if (UiAssetResolve::usable(root["backgrnd"]))
			{
				backgrnd = Texture(root["backgrnd"]);
				has_assets = true;
				dimension = Point<int16_t>(backgrnd.width(), backgrnd.height());
				dragarea = Point<int16_t>(dimension.x(), 24);
			}
			// 奖励底槽
			const char* bg50[] = { "layer:reward50Bg0", "layer:reward50Bg1", "layer:reward50Bg2", "layer:reward50Bg3", "layer:reward50Bg4" };
			const char* bg100[] = { "layer:reward100Bg0", "layer:reward100Bg1", "layer:reward100Bg2", "layer:reward100Bg3", "layer:reward100Bg4" };
			for (int i = 0; i < 5; ++i)
			{
				if (UiAssetResolve::usable(root[bg50[i]])) reward_bg_normal[i] = Texture(root[bg50[i]]);
				if (UiAssetResolve::usable(root[bg100[i]])) reward_bg_rare[i] = Texture(root[bg100[i]]);
			}
			// Grade / Type / Number
			for (int i = 0; i < 5; ++i)
			{
				if (UiAssetResolve::usable(root["Grade"][i])) grade_icon[i] = Texture(root["Grade"][i]);
				if (UiAssetResolve::usable(root["Type"][i])) type_icon[i] = Texture(root["Type"][i]);
			}
			for (int i = 0; i < 10; ++i)
				if (UiAssetResolve::usable(root["Number"][i])) number_glyph[i] = Texture(root["Number"][i]);
			// Timer 0..9 + ':'
			for (int i = 0; i < 10; ++i)
				if (UiAssetResolve::usable(root["Timer"][i])) timer_glyph[i] = Texture(root["Timer"][i]);
			if (UiAssetResolve::usable(root["Timer"][":"])) timer_glyph[10] = Texture(root["Timer"][":"]);
			// miracleTime / specialRewardCover
			if (UiAssetResolve::usable(root["layer:miracleTime"])) miracle_time = Texture(root["layer:miracleTime"]);
			if (UiAssetResolve::usable(root["specialRewardCover0"])) special_cover[0] = Texture(root["specialRewardCover0"]);
			if (UiAssetResolve::usable(root["specialRewardCover1"])) special_cover[1] = Texture(root["specialRewardCover1"]);

			// popUp（必须逐级访问，nlnx operator[] 不支持 'popUp/button:confirm' 斜杠路径）
			nl::node popup = root["popUp"];
			if (UiAssetResolve::usable(popup["backgrnd"])) popup_bg = Texture(popup["backgrnd"]);
			// Notice
			nl::node notice = root["Notice"];
			if (UiAssetResolve::usable(notice["backgrnd"])) notice_bg = Texture(notice["backgrnd"]);

			// Result 演出窗（逐级）
			nl::node result = root["Result"];
			if (UiAssetResolve::usable(result["backgrnd"])) result_bg = Texture(result["backgrnd"]);
			if (UiAssetResolve::usable(result["layer:frame"])) result_frame = Texture(result["layer:frame"]);
			if (UiAssetResolve::usable(result["layer:title50"])) result_title[0] = Texture(result["layer:title50"]);
			if (UiAssetResolve::usable(result["layer:title100"])) result_title[1] = Texture(result["layer:title100"]);
			for (int i = 0; i < 5; ++i)
				if (UiAssetResolve::usable(result["rewardSlot"][i])) result_slot[i] = Texture(result["rewardSlot"][i]);
			const char* rbg[] = { "layer:rewardBg0", "layer:rewardBg1", "layer:rewardBg2" };
			for (int i = 0; i < 3; ++i)
				if (UiAssetResolve::usable(result[rbg[i]])) result_rewardbg[i] = Texture(result[rbg[i]]);
			nl::node fx = result["Effect"];
			nl::node fxss = result["EffectSS"];
			for (int i = 0; i < FX_FRAMES; ++i)
			{
				if (UiAssetResolve::usable(fx[i])) result_fx[i] = Texture(fx[i]);
				if (UiAssetResolve::usable(fxss[i])) result_fxss[i] = Texture(fxss[i]);
			}

			// MapleButton::draw 内部: textures.draw(position + parentpos)，parentpos=窗口 position，
			// 且最终左上 = 锚点 - node.origin。WZ origin 编码「窗口左上→锚点」，锚点应在窗口相对
			// (ox,oy)=(origin.x,origin.y) 处；由于 draw 会再减 origin，构造传 (0,0) 即可让位图左上
			// 落在 (0-origin)=(0,0) 附近的 WZ 设计位。AreaButton 无 origin 相减，传 (-ox,-oy) 作左上。
			// 2026-12-22 RCA：上一版 MapleButton 分支硬编码 (0,0)，弹窗按钮传的居中锚点 pa
			// 被忽略 → 确认/取消按钮留在窗口左上、浮出弹窗。新增 anchor 参数，普通按钮传 (0,0)，
			// 弹窗按钮传居中锚点 pa，使按钮与居中后的弹窗底板对齐。
			auto mkbtn = [&](uint16_t id, nl::node n, int16_t ox, int16_t oy, int16_t w, int16_t h,
			                 Point<int16_t> anchor = Point<int16_t>(0, 0)) {
				if (UiAssetResolve::usable(n))
					buttons[id] = std::make_unique<MapleButton>(n, anchor);
				else
					buttons[id] = std::make_unique<AreaButton>(Point<int16_t>(-ox, -oy), Point<int16_t>(w, h));
			};
			mkbtn(Bt50,     root["button:50"],    -108, -636, 126, 31);
			mkbtn(Bt50x10,  root["button:50X10"], -239, -635, 128, 33);
			mkbtn(Bt100,    root["button:100"],   -431, -636, 126, 31);
			mkbtn(Bt100x10, root["button:100X10"],-566, -635, 128, 33);
			mkbtn(BtHelp,   root["button:Help"],  -698,  -49,  12, 15);
			mkbtn(BtNotice, root["button:Notice"],-683,  -51,  14, 15);
			mkbtn(BtClose,  root["button:Close"], -712,  -50,  15, 15);
			// 弹窗按钮：MapleButton 构造锚点传 pa（居中弹窗左上），draw 再减 node.origin
			// 得左上 = pa - origin = pa + (92,90)/(211,90)，落在居中弹窗内的设计位。
			// 同时 ox/oy 也传 pa，供资源缺失时的 AreaButton fallback 用。
			const Point<int16_t> pa = popup_center_anchor();
			mkbtn(BtPopConfirm,  popup["button:confirm"],  pa.x(), pa.y(), 87, 30, pa);
			mkbtn(BtPopCancel,   popup["button:cancel"],  pa.x(), pa.y(), 87, 30, pa);
			mkbtn(BtPopConfirm2, popup["button:confirm2"],pa.x(), pa.y(), 87, 30, pa);
			mkbtn(BtResultOK,    result["button:OK"],    -333,-547, 135, 57);
		}
#endif
		auto fallback = [&](uint16_t id, int16_t ox, int16_t oy, int16_t w, int16_t h) {
			if (!buttons[id]) buttons[id] = std::make_unique<AreaButton>(
				Point<int16_t>(-ox, -oy), Point<int16_t>(w, h));
		};
		fallback(Bt50, -108, -636, 126, 31);
		fallback(Bt50x10, -239, -635, 128, 33);
		fallback(Bt100, -431, -636, 126, 31);
		fallback(Bt100x10, -566, -635, 128, 33);
		fallback(BtClose, -712, -50, 15, 15);
		fallback(BtPopConfirm, -92, -90, 87, 30);
		fallback(BtPopCancel, -211, -90, 87, 30);
		fallback(BtResultOK, -333, -547, 135, 57);

		center_if_position_unset(dimension);
		WitchForestOpenPacket().dispatch();
	}

	// 用 Number/Timer 图集绘制数字（等宽推进）
	void UIWitchForest::draw_number(const Point<int16_t>& org, int32_t value, float fade) const
	{
		if (value < 0) value = 0;
		std::string s = std::to_string(value);
		int16_t x = 0;
		for (char ch : s)
		{
			int idx = ch - '0';
			if (idx >= 0 && idx < 10 && number_glyph[idx])
			{
				number_glyph[idx].draw(DrawArgument(org + Point<int16_t>(x, 0)) + fade);
				x += static_cast<int16_t>(number_glyph[idx].width());
			}
		}
	}

	// Timer 倒计时 "HH:MM:SS" 用 Timer 图集绘制（对齐参考端 01:41:59）
	void UIWitchForest::draw_timer(const Point<int16_t>& org, float fade) const
	{
		if (secondsleft <= 0) return;
		int32_t h = secondsleft / 3600;
		int32_t m = (secondsleft % 3600) / 60;
		int32_t s = secondsleft % 60;
		int16_t x = 0;
		auto put = [&](int idx) {
			if (idx >= 0 && idx < 11 && timer_glyph[idx])
			{
				timer_glyph[idx].draw(DrawArgument(org + Point<int16_t>(x, 0)) + fade);
				x += static_cast<int16_t>(timer_glyph[idx].width());
			}
		};
		put(h / 10); put(h % 10); put(10);
		put(m / 10); put(m % 10); put(10);
		put(s / 10); put(s % 10);
	}

	// 按当前面板状态启用/禁用按钮：避免隐藏的 popUp/Result 按钮（绿色确认）常驻可见且可点。
	void UIWitchForest::update_button_visibility()
	{
		const bool main = !show_popup && !show_notice && !show_result && draw_state == DrawState::IDLE;
		auto set = [&](uint16_t id, bool on) { if (buttons[id]) buttons[id]->set_active(on); };
		set(Bt50, main); set(Bt50x10, main); set(Bt100, main); set(Bt100x10, main);
		set(BtHelp, main); set(BtNotice, main); set(BtClose, draw_state != DrawState::ANIM);
		set(BtPopConfirm, show_popup); set(BtPopCancel, show_popup); set(BtPopConfirm2, false);
		set(BtResultOK, show_result);
	}

	void UIWitchForest::draw(float inter) const
	{
		const float fade = fade_alpha();
		const Point<int16_t> org = position;

		// ---- 主窗 ----
		const bool modal = show_notice || show_result || draw_state == DrawState::ANIM;
		// 2026-12-22 RCA：上一版 !modal 把动画期(ANIM)窗框也跳过了，导致抽奖动画无外边框。
		// 窗框(backgrnd)在动画期必须保留，只在 notice/result 全屏层覆盖时才隐藏。
		const bool hide_frame = show_notice || show_result;
		if (has_assets && backgrnd && !hide_frame) backgrnd.draw(DrawArgument(org) + fade);

		if (!modal)
		{
			// 奖励底槽由各自 WZ origin 定位（直接传 org）。
			for (int i = 0; i < 5; ++i)
			{
				if (reward_bg_normal[i]) reward_bg_normal[i].draw(DrawArgument(org) + fade);
				if (reward_bg_rare[i]) reward_bg_rare[i].draw(DrawArgument(org) + fade);
			}
			// 待抽奖预览：服务端下发的各档代表道具，普通池在左栏、高级池在右栏。
			// 几何来自 WZ 槽位节点 + 实测光晕中心（见 tools/_slot_align_calc.py）：
			//   槽位纹理左上(相对窗口) = -origin；光晕中心 = 纹理左上 + sprite glow。
			//   icon 必须画在光晕中心（居中），评级/名称贴槽位顶/底，金边贴合槽位矩形。
			// 主窗 10 个槽位：普通池 Bg0/Bg1(151x116,glow 74,62) + Bg2/3/4(101x111,glow 49,70)
			//               高级池 100Bg0/1 + 100Bg2/3/4（同尺寸/glow）。
			struct SlotGeom { int16_t lt_x, lt_y, glow_x, glow_y, w, h; };
			static const SlotGeom NORMAL_SLOTS[5] = {
				{81,401,155,463,151,116}, {237,401,311,463,151,116}, {81,520,130,590,101,111},
				{184,520,233,590,101,111}, {287,520,336,590,101,111}
			};
			static const SlotGeom RARE_SLOTS[5] = {
				{406,401,480,463,151,116}, {562,401,636,463,151,116}, {406,520,455,590,101,111},
				{509,520,558,590,101,111}, {612,520,661,590,101,111}
			};
			auto draw_preview_cell = [&](const SlotGeom& g, int32_t itemid, int8_t grade) {
				// 2026-12-16 真机还原：图标居中于槽位纹理矩形（不再用旧 glow 推算值）。
				// 槽位纹理左上=(g.lt_x,g.lt_y)、尺寸(g.w,g.h)；图标按此框居中并补 origin。
				Texture icon = ItemData::get(itemid).get_icon(false);
				draw_icon_centered(icon, org + Point<int16_t>(g.lt_x, g.lt_y),
				                   g.w, g.h, fade);
				// 名称贴槽位正下方（光晕下沿之外），居中于槽位宽。
				if (itemid > 0) {
					Text nm(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE,
					        ItemData::get(itemid).get_name());
					nm.draw(DrawArgument(org + Point<int16_t>(
						static_cast<int16_t>(g.lt_x + (g.w - nm.width()) / 2),
						static_cast<int16_t>(g.lt_y + g.h - 16))) + fade);
				}
				// 评级文字贴槽位顶部标题条内、左对齐（对齐参考端 A级/A+/SS级位置）。
				if (grade >= 0 && grade < 5 && grade_icon[grade])
					grade_icon[grade].draw(DrawArgument(org + Point<int16_t>(g.lt_x + 4, g.lt_y + 2)) + fade);
				// 金边贴合槽位矩形：specialRewardCover0 159x123 按槽位框居中覆盖，
				// 大槽(151x116)与小槽(101x111)都缩放到槽位框，避免溢出/错位。
				if (grade >= 3 && special_cover[0]) {
					const Point<int16_t> cdim = special_cover[0].get_dimensions();
					const float cs = std::min(static_cast<float>(g.w) / cdim.x(),
					                          static_cast<float>(g.h) / cdim.y());
					const Point<int16_t> cinset(
						static_cast<int16_t>((g.w - cdim.x() * cs) / 2),
						static_cast<int16_t>((g.h - cdim.y() * cs) / 2));
					const Point<int16_t> corg = special_cover[0].get_origin();
					special_cover[0].draw(DrawArgument(org + Point<int16_t>(g.lt_x, g.lt_y) + cinset
						+ Point<int16_t>(static_cast<int16_t>(corg.x()*cs), static_cast<int16_t>(corg.y()*cs)),
						cs, cs) + fade);
				}
			};
			// 普通池：preview 前 normal 条；高级池：其后 advanced 条。
			for (int i = 0; i < 5 && i < preview_normal_count && i < (int)preview_itemids.size(); ++i)
				draw_preview_cell(NORMAL_SLOTS[i], preview_itemids[i], i < (int)preview_grades.size() ? preview_grades[i] : 0);
			for (int i = 0; i < 5 && i < preview_advanced_count && (preview_normal_count + i) < (int)preview_itemids.size(); ++i) {
				int k = preview_normal_count + i;
				draw_preview_cell(RARE_SLOTS[i], preview_itemids[k], k < (int)preview_grades.size() ? preview_grades[k] : 0);
			}
			// 奇迹时间特效
			if (miracle > 0 && miracle_time) miracle_time.draw(DrawArgument(org) + fade);
			// 2026-12-16 真机还原：
			// 倒计时 HH:MM:SS 画在烧字「剩余时间」(中心 x≈669.5,y≈116) 正下方；
			// Timer 帧高 20，为结束于 y≈150 一行，起点 x≈560 让整串(约 8 字×16px=128) 右端对齐标签右缘。
			draw_timer(org + Point<int16_t>(560, 132), fade);
			// 2026-12-22 RCA：上一版数字从 x=700 起画，6 位券数画到 x≈760 超出框右缘(~720)。
			// 星星/券图标烧在底图（中心 x≈665,y≈175/y≈205），数字应在图标右侧框内，
			// 起点 x≈678 紧贴图标右缘；券数封顶 6 位保证不越框。
			if (number_glyph[0]) {
				draw_number(org + Point<int16_t>(678, 168), totaldraws, fade);
				draw_number(org + Point<int16_t>(678, 198), static_cast<int32_t>(nxcredit > 999999 ? 999999 : nxcredit), fade);
			}
			// 移除旧版自造的「点券：xxx 累计探险」信息栏与结果文字栏（参考端无此UI，真机左下角多余）。
		}

		// ---- 右侧滚动历史面板（全服获奖广播）----
		if (!history_lines.empty() && draw_state != DrawState::ANIM)
		{
			const int16_t BX = WIN_W + 12, BY = 120, LW = 360, LH = 14; // 窗口右侧，屏幕坐标
			for (size_t i = 0; i < history_lines.size() && i < 30; ++i) {
				Text line(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, history_lines[i]);
				line.draw(DrawArgument(org + Point<int16_t>(BX, BY + static_cast<int16_t>(i * LH))) + fade);
			}
		}

		// ---- Notice 公告层 ----
		if (show_notice && notice_bg)
		{
			notice_bg.draw(DrawArgument(org) + fade);
			Text notice_text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK,
				"魔女森林：消耗点券探险，普通池 50 / 高级池 100，X10 为十连。"
				"抽取可获得珍贵道具，集齐向导妖精可进入封印的魔女森林。");
			notice_text.draw(DrawArgument(org + Point<int16_t>(40, 80)) + fade);
		}

		// ---- popUp 二次确认 ----
		if (show_popup && popup_bg)
		{
			// 2026-12-16 真机还原：弹窗由旧版 org(窗口左上、黑字) 改为窗口居中；
			// WZ popUp/backgrnd 394x148 origin(0,0)，居中落点 = org + (窗口-弹窗)/2。
			const Point<int16_t> popdim = popup_bg.get_dimensions();
			const Point<int16_t> pp = org + Point<int16_t>(
				static_cast<int16_t>((dimension.x() - popdim.x()) / 2),
				static_cast<int16_t>((dimension.y() - popdim.y()) / 2));
			popup_bg.draw(DrawArgument(pp) + fade);
			Text q(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, "确认消耗点券进行探险？");
			q.draw(DrawArgument(pp + Point<int16_t>(popdim.x() / 2 - q.width() / 2, 24)) + fade);
		}

		// ---- 抽奖动画演出（ANIM）：Effect/EffectSS 65 帧 + 空格提示 ----
		if (draw_state == DrawState::ANIM)
		{
			const Texture* fxset = result_special ? result_fxss : result_fx;
			if (fx_frame < FX_FRAMES && fxset[fx_frame]) fxset[fx_frame].draw(DrawArgument(org) + fade);
			anim_hint.draw(DrawArgument(org + Point<int16_t>(WIN_W / 2, WIN_H - 24)) + fade);
		}

		// ---- Result 演出窗 ----
		if (show_result)
		{
			if (result_bg) result_bg.draw(DrawArgument(org) + fade);
			if (result_frame) result_frame.draw(DrawArgument(org) + fade);
			int titleIdx = (result_drawtype >= 2) ? 1 : 0;
			if (result_title[titleIdx])
				result_title[titleIdx].draw(DrawArgument(org) + fade);
			// 结果窗 7 个奖励槽：WZ layer:rewardBg* origin 相对窗口中心；rewardSlot 97x98、光晕中心(47,59)。
			// 纹理左上 = -origin；icon 中心对齐光晕中心。
			const int16_t slotXY[7][2] = { {226,229},{349,229},{472,229},{164,330},{287,330},{410,330},{532,330} };
			for (int i = 0; i < 7; ++i)
			{
				const Texture& bg = (i <= 2) ? result_rewardbg[i < 2 ? 0 : 2] : result_rewardbg[2];
				if (bg) bg.draw(DrawArgument(org) + fade);
				Point<int16_t> slotp = org + Point<int16_t>(slotXY[i][0], slotXY[i][1]);
				if (i < 5 && result_slot[i])
					result_slot[i].draw(DrawArgument(slotp) + fade);
				if (i < static_cast<int>(result_itemids.size()))
				{
					// 2026-12-16 真机还原：图标按 97x98 槽位框居中并补 origin（旧版漏补 origin 偏上）。
					Texture icon = ItemData::get(result_itemids[i]).get_icon(false);
					draw_icon_centered(icon, slotp, 97, 98, fade);
					// 评级文字贴槽位顶部标题条内、左对齐。
					if (i < (int)result_grades.size() && result_grades[i] >= 0 && result_grades[i] < 5 && grade_icon[result_grades[i]])
						grade_icon[result_grades[i]].draw(DrawArgument(slotp + Point<int16_t>(4, 0)) + fade);
					// 名称贴槽位正下方居中（参考端结果窗每个道具下方有名称）。
					if (result_itemids[i] > 0) {
						Text nm(Text::Font::A11M, Text::Alignment::CENTER, Color::Name::WHITE,
						        ItemData::get(result_itemids[i]).get_name());
						nm.draw(DrawArgument(slotp + Point<int16_t>(
							static_cast<int16_t>((97 - nm.width()) / 2), 82)) + fade);
					}
				}
			}
			// 特效动画：Effect/EffectSS 65 帧自带 WZ origin，直接传 org。
			const Texture* fxset = result_special ? result_fxss : result_fx;
			if (fx_frame < FX_FRAMES && fxset[fx_frame]) fxset[fx_frame].draw(DrawArgument(org) + fade);
			// 2026-12-16 真机还原：special_cover[1] 由画在窗口左上（左上有孤立金框）改为
			// 等比套在首个(最高级)奖励槽上。109x119 圆角金框按 97x98 槽位等比缩放不变形，
			// 并补 origin（WZ origin(0,0)）。
			if (result_special && special_cover[1]) {
				const Point<int16_t> cv = special_cover[1].get_dimensions();
				const float cs = std::min(97.0f / cv.x(), 98.0f / cv.y());
				const Point<int16_t> cinset(
					static_cast<int16_t>((97 - cv.x() * cs) / 2),
					static_cast<int16_t>((98 - cv.y() * cs) / 2));
				const Point<int16_t> corg = special_cover[1].get_origin();
				special_cover[1].draw(DrawArgument(
					org + Point<int16_t>(slotXY[0][0], slotXY[0][1]) + cinset
					+ Point<int16_t>(static_cast<int16_t>(corg.x() * cs),
					                 static_cast<int16_t>(corg.y() * cs)),
					cs, cs) + fade);
			}
		}

		UIElement::draw_buttons(inter);
	}

	void UIWitchForest::update()
	{
		UIElement::update();
		update_button_visibility();  // 每帧按面板状态刷新按钮启用态
		// 倒计时：本地递减显示，服务端 snapshot 校正
		if (secondsleft > 0 && (++draw_tick % 100) == 0) --secondsleft;
		// 抽奖动画状态机：ANIM 阶段推进 65 帧，播完自动进 RESULT。
		// 65 帧 × 8 帧延迟 ≈ 5 秒（100fps tick），对齐参考端「啊啊啊」演出节奏，避免一闪而过。
		if (draw_state == DrawState::ANIM)
		{
			if (++fx_delay >= 8) { fx_delay = 0; ++fx_frame; }
			if (fx_frame >= FX_FRAMES)
			{
				draw_state = DrawState::RESULT;
				show_result = true;
				if (result_special) Sound(Sound::Name::LEVELUP).play();  // 特殊奖励揭晓音效
			}
		}
	}

	void UIWitchForest::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (!pressed) return;
		// 空格：动画阶段立刻确认结果（对齐 192「按空格键立刻确认结果」）
		if (keycode == ' ' && draw_state == DrawState::ANIM)
		{
			draw_state = DrawState::RESULT;
			show_result = true;
			return;
		}
		if (escape)
		{
			if (draw_state == DrawState::ANIM) { draw_state = DrawState::RESULT; show_result = true; return; }
			if (show_result) { show_result = false; draw_state = DrawState::IDLE; return; }
			if (show_notice) { show_notice = false; return; }
			if (show_popup) { show_popup = false; pending_drawtype = -1; return; }
			close();
		}
	}

	Button::State UIWitchForest::button_pressed(uint16_t buttonid)
	{
		if (buttonid == BtClose) { close(); return Button::State::PRESSED; }
		if (buttonid == BtResultOK) { show_result = false; return Button::State::PRESSED; }
		if (buttonid == BtHelp || buttonid == BtNotice)
		{
			if (buttonid == BtNotice) show_notice = true;
			else info.change_text("魔女森林：消耗点券探险，可获得特别道具。50/100 为单抽，X10 为十连抽。");
			return Button::State::PRESSED;
		}
		if (buttonid >= Bt50 && buttonid <= Bt100x10)
		{
			pending_drawtype = static_cast<int8_t>(buttonid - Bt50);
			show_popup = true;
			return Button::State::PRESSED;
		}
		if (buttonid == BtPopConfirm || buttonid == BtPopConfirm2)
		{
			if (pending_drawtype >= 0)
			{
				WitchForestDrawPacket(pending_drawtype).dispatch();
				pending_drawtype = -1;
			}
			show_popup = false;
			return Button::State::PRESSED;
		}
		if (buttonid == BtPopCancel)
		{
			pending_drawtype = -1;
			show_popup = false;
			return Button::State::PRESSED;
		}
		return Button::State::NORMAL;
	}

	Cursor::State UIWitchForest::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		for (auto& kv : buttons)
			if (kv.second && kv.second->is_active() && kv.second->bounds(position).contains(cursorpos))
				return UIElement::send_cursor(clicked, cursorpos);
		return UIDragElement::send_cursor(clicked, cursorpos);
	}

	void UIWitchForest::remove_cursor()
	{
		UIDragElement::remove_cursor();
	}

	void UIWitchForest::refresh_result_text()
	{
		if (result_itemids.empty()) { result_text.change_text(""); return; }
		std::string s = "获得：";
		for (size_t i = 0; i < result_itemids.size(); ++i)
		{
			if (i) s += "、";
			s += std::to_string(result_itemids[i]);
			if (i < result_qtys.size() && result_qtys[i] > 1) s += "x" + std::to_string(result_qtys[i]);
		}
		result_text.change_text(s);
	}

	void UIWitchForest::apply_state(int64_t nx, int32_t draws, int32_t secs, int8_t mrc)
	{
		nxcredit = nx;
		totaldraws = draws;
		secondsleft = secs;
		miracle = mrc;
		has_snapshot = true;
		info.change_text("点券：" + std::to_string(nx) + "  累计探险：" + std::to_string(draws));
	}

	void UIWitchForest::apply_result(int8_t drawtype, int32_t count,
		const std::vector<int32_t>& itemids, const std::vector<int32_t>& qtys,
		const std::vector<int8_t>& grades, int64_t nxafter, bool special)
	{
		nxcredit = nxafter;
		result_itemids = itemids;
		result_qtys = qtys;
		result_grades = grades;
		result_drawtype = drawtype;
		result_special = special;
		totaldraws += count;
		// 收到结果先播 65 帧演出（ANIM），空格/播完进结果格（RESULT）。
		draw_state = DrawState::ANIM;
		show_result = false;
		fx_frame = 0;
		fx_delay = 0;
		Sound(Sound::Name::MENUUP).play();   // 抽奖演出开始音效（WZ 无专用 sound 节点，复用 UI 上扬音）
		refresh_result_text();
		info.change_text("探险完成！剩余点券：" + std::to_string(nxafter));
	}

	void UIWitchForest::apply_preview(const std::vector<int32_t>& itemids, const std::vector<int8_t>& grades,
	                                  int32_t normal_count, int32_t advanced_count)
	{
		preview_itemids = itemids;
		preview_grades = grades;
		preview_normal_count = normal_count;
		preview_advanced_count = advanced_count;
	}

	void UIWitchForest::add_history(const std::string& line)
	{
		history_lines.push_back(line);
		while (history_lines.size() > HISTORY_MAX)
			history_lines.erase(history_lines.begin());
	}

	void UIWitchForest::close()
	{
		remove_cursor();
		deactivate();
	}

	UIElement::Type UIWitchForest::get_type() const
	{
		return TYPE;
	}
}
