//////////////////////////////////////////////////////////////////////////////////
//	This file is part of the continued Journey MMORPG client					//
//	Copyright (C) 2015-2019  Daniel Allendorf, Ryan Payton						//
//																				//
//	This program is free software: you can redistribute it and/or modify		//
//	it under the terms of the GNU Affero General Public License as published by	//
//	the Free Software Foundation, either version 3 of the License, or			//
//	(at your option) any later version.										//
//																				//
//	This program is distributed in the hope that it will be useful,				//
//	but WITHOUT ANY WARRANTY; without even the implied warranty of				//
//	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the			//
//	GNU Affero General Public License for more details.							//
//																				//
//	You should have received a copy of the GNU Affero General Public License	//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
//////////////////////////////////////////////////////////////////////////////////
#include "LoginBackground.h"

#include "../Constants.h"
#include "../Graphics/Texture.h"
#include "../Util/LoginSkinAssets.h"

#include <cmath>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	LoginBackground::LoginBackground() : enabled(false), has_map(false), has_backs(false), has_forest(false), has_frame(false), step(0), frame_topleft(0, 0), tween_from{0.0, 0.0}, tween_to{0.0, 0.0}, tween_start(0), tween_duration(0), tween_active(false)
	{
	}

	int LoginBackground::step_height(int step)
	{
		// Align with CLogin::GetStepHeight: -8 - 600 * step
		return -8 - 600 * step;
	}

	LoginBackground::Offset LoginBackground::target_offset(int step)
	{
		// Step 5 (other/exit) uses step 1's height in CLogin::ChangeStep.
		if (step == 5)
			step = 1;

		// r04（CLogin::Init / ChangeStep@0x5F53C0）：相机中心 X 恒为 28，
		// Y = GetStepHeight(step) = -8 - 600*step；step0 并无特例。
		// 旧实现给 step0 硬编码 {137, -20}，把「告示牌 obj 的 map x=137」
		// 误当成相机 offset：代入 1280x720 得 viewpos=(503,380)、木牌左上
		// (456,283)；而正确客户端截图木牌左上 ≈(564,272)、r04 由 logo 反推
		// viewpos=(611,369)。改用原生 (28,-8) 后 viewpos=(612,368)、
		// 木牌左上 (565,271)，逐像素吻合。
		// 同时 step0→1 从「斜向 109px 横移 + 588px 纵移」恢复为原生纯纵向
		// 600px 滚动 —— 这是用户实测「登录页到频道页动画不流畅」的主因。
		return { 28.0, static_cast<double>(step_height(step)) };
	}

	uint32_t LoginBackground::now_ms()
	{
		using namespace std::chrono;
		return static_cast<uint32_t>(
			duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count()
		);
	}

	LoginBackground::Offset LoginBackground::current_offset() const
	{
		if (!tween_active || tween_duration == 0)
			return target_offset(step);

		uint32_t elapsed = now_ms() - tween_start;

		if (elapsed >= tween_duration)
			return tween_to;

		double t = static_cast<double>(elapsed) / static_cast<double>(tween_duration);
		// Angel 083 CLogin 补间为「常量速度线性」（v62 = 7000*(v63-a2)/v62/2），
		// 非当前端自造的 smoothstep S 曲线（两端速度为 0）。改为线性插值，
		// 与原生滚动补间观感一致，且为纯客户端改动、无联机风险。
		// （login-flow-angel-calibration-2026-11 README §6 D5 推荐 (a)）

		return {
			tween_from.x + (tween_to.x - tween_from.x) * t,
			tween_from.y + (tween_to.y - tween_from.y) * t
		};
	}

	void LoginBackground::set_creation_job(int job)
	{
		if (creation_job == job)
			return;
		creation_job = job;
		// 若当前正处于 step4，职业切换需重新计算补间终点（原生 OnNewCharJobSel）。
		if (step == 4)
		{
			tween_from = current_offset();
			tween_to = target_offset(step);
			if (creation_job >= 0 && creation_job <= 4)
			{
				static const int ui_race[5] = { 4, 1, 0, 3, 2 };
				tween_to.y -= 600.0 * ui_race[creation_job];
			}
			tween_start = now_ms();
			tween_duration = 300;
			tween_active = true;
		}
	}

	void LoginBackground::clear_creation_job()
	{
		creation_job = -1;
	}

	void LoginBackground::set_step(int value)
	{
		if (value == step)
			return;

		Offset from = current_offset();
		int previous = step;

		step = value;
		tween_from = from;
		tween_to = target_offset(value);
		tween_start = now_ms();
		tween_duration = static_cast<uint32_t>(300 * (value > previous ? value - previous : previous - value) + 500);
		tween_active = true;
	}

#ifdef USE_NX
	// Official book frame: UI/Login.img/Common/frame (1280x720).
	// Opening ~1091x581 (~85%x81% of window) so the login map fills the aperture 1:1.
	//
	// MapleEzorsiaV2wzfiles.img/Common/frameNNNN is resolution-named but its opening
	// is only ~611x461 (~60%x60%); use it only when the official node is missing,
	// and only one frame (never stack).
	static nl::node pick_login_frame(int16_t vieww, int16_t viewh)
	{
		nl::node official = LoginSkinAssets::ui_node("Login.img")["Common"]["frame"];

		if (official)
			return official;

		nl::node common = nl::nx::UI["MapleEzorsiaV2wzfiles.img"]["Common"];

		if (common)
		{
			const char* exact = nullptr;

			if (vieww == 1280 && viewh == 720)
				exact = "frame1280";
			else if (vieww == 1024 && viewh == 768)
				exact = "frame1024";
			else if (vieww == 1366 && viewh == 768)
				exact = "frame1366";
			else if (vieww == 1600 && viewh == 900)
				exact = "frame1600";
			else if (vieww == 1920 && viewh == 1080)
				exact = "frame1920";

			if (exact)
			{
				nl::node node = common[exact];

				if (node)
					return node;
			}
		}

		return {};
	}
#endif

	void LoginBackground::init()
	{
#ifdef USE_NX
		nl::node loginFrame = LoginSkinAssets::ui_node("Login.img")["Common"]["frame"];
		nl::node mapNode = LoginSkinAssets::ui_node("MapLogin.img");

		nl::node titleNew = LoginSkinAssets::ui_node("Login.img")["Title_new"];

		if (!titleNew)
			titleNew = LoginSkinAssets::ui_node("Login.img")["Title"];

		// 192 模式：Title_new 自带 backgrd(332x282)，旧 083 的 bei 门闩
		// (!titleNew["backgrd"]) 会把它判成 false 而直接 return → 全黑背景
		// （当前端 192 截图证据）。192 模式跳过该门闩，继续建 MapTilesObjs 背景。
		const bool skin192 = LoginSkinAssets::use_192();
		bool bei = !titleNew["backgrd"] && loginFrame && mapNode;

		if (!skin192 && !bei)
			return;

		int16_t vieww = Constants::Constants::get().get_viewwidth();
		int16_t viewh = Constants::Constants::get().get_viewheight();

		// Forest far layers (Map001/Back/login.img/back/11..13) as fallback.
		nl::node backSet = LoginSkinAssets::map_back_node("login.img")["back"];
		if (backSet)
		{
			for (int16_t no = 11; no <= 13; no++)
			{
				nl::node layer = backSet[std::to_string(no)];

				if (layer)
					bg_layers.emplace_back(layer);
			}

			has_forest = !bg_layers.empty();
		}

		if (mapNode)
		{
			map = MapTilesObjs(mapNode);
			has_map = true;

			// Prefer MapLogin.img/back (same camera as map objects).
			if (mapNode["back"]["0"])
			{
				backgrounds = MapBackgrounds(mapNode["back"]);
				has_backs = true;
			}
		}

		// Draw exactly one frame. Sprite rect is always (0,0)-(vieww,viewh)
		// (Texture::draw get_rectangle); at 1280x720 the bitmap is 1:1.
		nl::node frameNode = pick_login_frame(vieww, viewh);

		if (frameNode)
		{
			Texture frame_tex(frameNode);
			Point<int16_t> origin = frame_tex.get_origin();

			frame = Sprite(frameNode, DrawArgument(
				origin,
				Point<int16_t>(vieww, viewh)
			));
			frame_topleft = Point<int16_t>(vieww / 2, viewh / 2) - origin;
			has_frame = true;
		}

		// 192 登录皮肤：直接读 UI 根下的异名背景（Login192.img 已证明 UI 根能加载
		// 自定义 img），满屏铺 1024x768，绕过 MapBackgrounds 的 Map001/Map 根索引差异。
		if (skin192)
		{
			nl::node bg = nl::nx::UI["UI_login192.img"]["back"]["0"];
			if (bg)
			{
				// 位图本身即 1024x768 == 视口，直接原始尺寸画，不用 stretch
				// （stretch 会让 Sprite 的 center/stretch 语义错位，只画左上角一块）。
				bg192 = Sprite(bg);
				has_bg192 = true;
			}
		}

		enabled = true;
#endif
}


	Point<int16_t> LoginBackground::get_viewpos() const
	{
		Point<int16_t> center(
			Constants::Constants::get().get_viewwidth() / 2,
			Constants::Constants::get().get_viewheight() / 2
		);

		Offset offset = current_offset();

		return Point<int16_t>(
			static_cast<int16_t>(std::lround(center.x() - offset.x)),
			static_cast<int16_t>(std::lround(center.y() - offset.y))
		);
	}

	void LoginBackground::set_scene(nl::node src, Point<int16_t> pos)
	{
		if (!src)
		{
			clear_scene();
			return;
		}
		scene_sprite = Sprite(src);
		// Sprite::draw 以 (pos - origin) 作为位图左上角；调用方给的是
		// 「场景图左上在窗口内的落点」，需把位图 origin 补回去，
		// 否则 Map001 场景位图（origin 如 483,476）会被整体推出屏幕。
		scene_pos = pos + scene_sprite.get_origin();
		has_scene_flag = true;
	}

	void LoginBackground::clear_scene()
	{
		has_scene_flag = false;
		scene_sprite = Sprite();
	}

	void LoginBackground::draw(float alpha) const
	{
		if (!enabled)
			return;

		Point<int16_t> viewpos = get_viewpos();

		if (has_backs)
			backgrounds.drawbackgrounds(viewpos.x(), viewpos.y(), alpha);
		else if (has_forest)
		{
			int16_t vieww = Constants::Constants::get().get_viewwidth();
			int16_t viewh = Constants::Constants::get().get_viewheight();

			int32_t scroll = 8 + 600 * step;

			for (const auto& sprite : bg_layers)
			{
				Point<int16_t> dim = sprite.get_dimensions();
				Point<int16_t> origin = sprite.get_origin();

				int16_t posx = (vieww - dim.x()) / 2;
				int16_t posy = (viewh - dim.y()) - static_cast<int16_t>(scroll);

				sprite.draw(Point<int16_t>(posx + origin.x(), posy + origin.y()), alpha);
			}
		}

		if (has_map)
		{
			static const Layer::Id BG_LAYERS[] =
			{
				Layer::ZERO, Layer::ONE, Layer::TWO, Layer::THREE,
				Layer::FOUR, Layer::FIVE, Layer::SIX, Layer::SEVEN
			};

			for (Layer::Id layer : BG_LAYERS)
				map.draw(layer, viewpos, alpha);
		}

		if (has_backs)
			backgrounds.drawforegrounds(viewpos.x(), viewpos.y(), alpha);

		// 192 登录皮肤满屏背景：在 083 背景层之后绘制，覆盖纯蓝底。
		// UI["UI_login192.img"]["back"][0] 是 1024x768 蘑菇村 CANVAS。
		if (has_bg192)
		{
			// CANVAS origin=(512,384)，draw 位置需等于 origin 才能左上角对齐铺满视口。
			Point<int16_t> o = bg192.get_origin();
			bg192.draw(o, alpha);
		}

		// 建角页整屏场景 overlay（绘制在其余背景之后、相框之前）。
		if (has_scene_flag)
			scene_sprite.draw(scene_pos, alpha);

		// Draw the single selected border exactly once.
		if (has_frame)
			frame.draw(Point<int16_t>(0, 0), alpha);
	}

	void LoginBackground::update()
	{
		if (tween_active && now_ms() - tween_start >= tween_duration)
			tween_active = false;

		if (has_backs)
			backgrounds.update();

		for (auto& sprite : bg_layers)
			sprite.update();

		if (has_map)
			map.update();

		if (has_frame)
			frame.update();

		if (has_scene_flag)
			scene_sprite.update();
	}
}
