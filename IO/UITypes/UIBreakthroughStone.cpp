//////////////////////////////////////////////////////////////////////////////////
// UIBreakthroughStone.cpp — 192 突破石窗实现
//////////////////////////////////////////////////////////////////////////////////
#include "UIBreakthroughStone.h"

#include "../UI.h"
#include "../Components/MapleButton.h"
#include "../Components/AreaButton.h"
#include "../UITypes/UINotice.h"
#include "../../Net/Packets/WitchForestPackets.h"
#include "../../Gameplay/Combat/Damage.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Locale.h"
#include "../../Graphics/Geometry.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// 引擎语义：Texture::draw(P) 位图左上 = P - WZ origin；WZ origin 是「窗口左上→锚点」偏移。
	// 绘制直接传窗口 position，绝不再叠加 center/2（否则 origin 被抵消、节点塌到窗口中心）。

	UIBreakthroughStone::UIBreakthroughStone()
	{
		dimension = Point<int16_t>(WIN_W, WIN_H);
		dragarea = Point<int16_t>(WIN_W, 24);
		layout_policy = LayoutPolicy::SavedPosClamped;
		info = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, "");

#ifdef USE_NX
		nl::node root = nl::nx::UI["UIWindowCN.img"]["CN_Limitbreakthrough"];
		if (UiAssetResolve::usable(root))
		{
			const char* bgs[] = { "backgrnd", "backgrnd2", "backgrnd3", "backgrnd4" };
			for (int i = 0; i < 4; ++i)
				if (UiAssetResolve::usable(root[bgs[i]])) backgrnd[i] = Texture(root[bgs[i]]);
			has_assets = backgrnd[0] ? true : false;

			nl::node fx = root["Effect"]["Normal"];
			for (int i = 0; i < FX_FRAMES; ++i)
				if (UiAssetResolve::usable(fx[std::to_string(i)])) fx_normal[i] = Texture(fx[std::to_string(i)]);

			nl::node gu = root["Effect"]["GradeUp"];
			nl::node us = root["Effect"]["Use"];
			for (int i = 0; i < FX_FRAMES; ++i)
			{
				if (UiAssetResolve::usable(gu[std::to_string(i)])) fx_gradeup.push_back(Texture(gu[std::to_string(i)]));
				if (UiAssetResolve::usable(us[std::to_string(i)])) fx_use.push_back(Texture(us[std::to_string(i)]));
			}

			// MapleButton 构造传窗口相对锚点 (0,0)（draw 会再减 node.origin）；AreaButton 无 origin 相减，传 (-ox,-oy)。
			auto mkbtn = [&](uint16_t id, nl::node n, int16_t ox, int16_t oy) {
				if (UiAssetResolve::usable(n))
					buttons[id] = std::make_unique<MapleButton>(n, Point<int16_t>(0, 0));
				else
					buttons[id] = std::make_unique<AreaButton>(Point<int16_t>(-ox, -oy), Point<int16_t>(40, 16));
			};
			mkbtn(BtOk, root["BtOk"], -146, -256);
			mkbtn(BtOnemore, root["BtOnemore"], -10, -256);
		}
#endif
		if (!buttons[BtOk]) buttons[BtOk] = std::make_unique<AreaButton>(Point<int16_t>(146, 256), Point<int16_t>(40, 16));
		if (!buttons[BtOnemore]) buttons[BtOnemore] = std::make_unique<AreaButton>(Point<int16_t>(10, 256), Point<int16_t>(40, 16));
		if (nl::node close = UiAssetResolve::close_btn())
			buttons[BtClose] = std::make_unique<MapleButton>(close, Point<int16_t>(WIN_W - 20, 2));

		center_if_position_unset(dimension);
		// 当前破功值优先用已同步的服务端值填充，避免开窗瞬间显示 0。
		limitbreak = static_cast<int64_t>(damage::server_limit_break());
		BreakthroughStoneOpenPacket().dispatch();
	}

	void UIBreakthroughStone::draw(float inter) const
	{
		const float fade = fade_alpha();
		const Point<int16_t> org = position;
		for (int i = 0; i < 4; ++i)
			if (backgrnd[i]) backgrnd[i].draw(DrawArgument(org) + fade);

		// 特效帧自带 WZ origin（-10,-62 等），直接传 org 由 Texture 内部减 origin 定位。
		if (fx_mode == 1 && fx_frame < FX_FRAMES && fx_normal[fx_frame])
			fx_normal[fx_frame].draw(DrawArgument(org) + fade);
		else if (fx_mode == 2 && fx_frame < fx_gradeup.size())
			fx_gradeup[fx_frame].draw(DrawArgument(org) + fade);
		else if (fx_mode == 3 && fx_frame < fx_use.size())
			fx_use[fx_frame].draw(DrawArgument(org) + fade);

		info.draw(DrawArgument(org + Point<int16_t>(10, WIN_H - 40)) + fade);
		UIElement::draw_buttons(inter);

		// 无石头（服务端快照 stonecount<=0）时给两个使用按钮叠灰蒙，视觉上置灰。
		if (has_snapshot && stonecount <= 0)
		{
			for (uint16_t id : { BtOk, BtOnemore })
			{
				auto it = buttons.find(id);
				if (it == buttons.end() || !it->second)
					continue;
				const Rectangle<int16_t> b = it->second->bounds(org);
				ColorBox gray(b.width(), b.height(), Color::Name::DARKGREY, 0.55f);
				gray.draw(DrawArgument(b.get_left_top(), fade));
			}
		}
	}

	void UIBreakthroughStone::update()
	{
		UIElement::update();
		if (fx_mode != 0)
		{
			if (++fx_delay >= 5)
			{
				fx_delay = 0;
				++fx_frame;
				const size_t total = (fx_mode == 1) ? FX_FRAMES : (fx_mode == 2 ? fx_gradeup.size() : fx_use.size());
				if (fx_frame >= total)
				{
					fx_frame = 0;
					fx_mode = 0;   // 播放完毕回到空闲
				}
			}
		}
	}

	void UIBreakthroughStone::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape) close();
	}

	Button::State UIBreakthroughStone::button_pressed(uint16_t buttonid)
	{
		if (buttonid == BtClose) { close(); return Button::State::PRESSED; }
		if (buttonid == BtOk || buttonid == BtOnemore)
		{
			// 前置校验：服务端快照 stonecount<=0 时按钮不可用，避免「不放石头也能按」。
			// 服务端 BreakthroughStoneHandler 仍为严格 DB 校验（无石头回失败不消耗），
			// 这里在客户端即时拦截并提示，避免无意义的发包与动画。
			if (has_snapshot && stonecount <= 0)
			{
				UI::get().emplace<UIOk>(Locale::text("breakthrough.no_stone"), [](bool) {});
				LOG(LOG_INFO, "[BreakthroughStone] use blocked: no stone (stonecount<=0)");
				return Button::State::NORMAL;
			}
			// 使用突破石：优先用背包中数量>0 的已配置突破石（服务端按 itemId 校验）。
			// client 不硬编码 itemId：发 0 让服务端从配置表挑第一个可用突破石。
			BreakthroughStoneUsePacket(0).dispatch();
			fx_mode = 1;
			fx_frame = 0;
			return Button::State::PRESSED;
		}
		return Button::State::NORMAL;
	}

	void UIBreakthroughStone::apply_state(int64_t lb, int32_t count)
	{
		limitbreak = lb;
		stonecount = count;
		has_snapshot = true;
		info.change_text("当前破功值：" + std::to_string(lb) + "  突破石：" + std::to_string(count));
	}

	void UIBreakthroughStone::apply_result(bool success, int64_t before, int64_t after, int32_t remaining)
	{
		limitbreak = after;
		stonecount = remaining;
		fx_mode = success ? 2 : 3;
		fx_frame = 0;
		fx_delay = 0;
		if (success)
			info.change_text("突破成功！" + std::to_string(before) + " → " + std::to_string(after));
		else
			info.change_text("突破失败，破功值保持不变。");
	}

	void UIBreakthroughStone::close()
	{
		deactivate();
	}

	UIElement::Type UIBreakthroughStone::get_type() const
	{
		return TYPE;
	}
}
