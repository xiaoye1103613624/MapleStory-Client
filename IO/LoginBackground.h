////////////////////////////////////////////////////////////////////////////////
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
//	You should have received a copy of the GNU Affero General Public License		//
//	along with this program.  If not, see <https://www.gnu.org/licenses/>.		//
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../Template/Singleton.h"

#include "../Constants.h"
#include "../Gameplay/MapleMap/MapBackgrounds.h"
#include "../Gameplay/MapleMap/MapTilesObjs.h"
#include "../Graphics/Sprite.h"

#include <chrono>
#include <vector>

namespace ms
{
	// BeiDou login background: MapLogin map + one book border.
	// Prefer official UI/Login.img/Common/frame (full-window opening at 1280x720).
	// Fallback to one MapleEzorsiaV2wzfiles.img/Common/frameNNNN only if missing;
	// never stack multiple frames (causes double book pages).
	class LoginBackground : public Singleton<LoginBackground>
	{
	public:
		LoginBackground();

		// Load map + single border; only when BeiDou-style data is present.
		void init();

		bool available() const
		{
			return enabled;
		}

		// step: 0=login, 1=world select, 2=char select (camera -8-600*step)
		void set_step(int value);

		// 四源对照 A4：v83 GetStepHeight 在 step4 叠加建角职业子步。
		// 当前端建角走 step3+整屏场景 overlay，默认不启用；此接口供需要
		// step4 相机对位的路径显式调用。job 为 s9 job id（0..4），
		// 内部按 095 ConvertSelectedRaceToUIRace 映射 {0:4,1:1,2:0,3:3,4:2}。
		void set_creation_job(int job);
		void clear_creation_job();

		int get_step() const
		{
			return step;
		}

		// 建角页（classic 命名态）整屏场景 overlay：绘制在 frame 之前、其余背景之后。
		// src 必须是位图节点（Map001/Back/login.img/back/<no>），
		// pos 为该位图左上角在窗口内的落点（内部自动补偿 origin）。
		void set_scene(nl::node src, Point<int16_t> pos);
		void clear_scene();
		bool has_scene() const
		{
			return has_scene_flag;
		}

		Point<int16_t> get_frame_topleft() const
		{
			return frame_topleft;
		}

		Point<int16_t> get_viewpos() const;

		// 目标步进的视角位置。构造登录窗口时补间可能刚开始，
		// 必须用端点而不是当前插值位置，否则窗口会落在半途。
		Point<int16_t> get_target_viewpos() const
		{
			Point<int16_t> center(
				Constants::Constants::get().get_viewwidth() / 2,
				Constants::Constants::get().get_viewheight() / 2
			);
			Offset offset = target_offset(step);
			// 四源对照 A4：step4 + 已选建角职业时叠加子步偏移（默认不启用）。
			if (step == 4 && creation_job >= 0 && creation_job <= 4)
			{
				static const int ui_race[5] = { 4, 1, 0, 3, 2 };
				offset.y -= 600.0 * ui_race[creation_job];
			}

			return Point<int16_t>(
				static_cast<int16_t>(center.x() - offset.x),
				static_cast<int16_t>(center.y() - offset.y)
			);
		}

		// 参考端 CLogin::OnStepChanged 只在补间结束后切换窗口；
		// 登录态据此延迟激活新窗口，避免新窗口提前悬在终点。
		bool is_transitioning() const
		{
			return tween_active;
		}

		void draw(float alpha) const;
		void update();

	private:
		static int step_height(int step);

		// 屏幕空间偏移：viewpos = 屏幕中心 - offset。
		// 参考端 CLogin::ChangeStep 用 IWzGr2D 中心补间在旧/新 step 高度之间滚动，
		// 时长 300*|new-old|+500 ms；这里沿用同一时长与端点。
		// 四源深核 2026-11-24 校正：Angel v83 ChangeStep@0x5f58a8 是常量速度线性补间，
		// 不是平滑 S 曲线（旧注释漂移）；实现 LoginBackground.cpp:77-86 一直是线性。
		struct Offset
		{
			double x;
			double y;
		};

		static Offset target_offset(int step);
		static uint32_t now_ms();
		Offset current_offset() const;

		MapTilesObjs map;
		MapBackgrounds backgrounds;
		std::vector<Sprite> bg_layers;
		Sprite frame;
		Point<int16_t> frame_topleft;
		// 192 登录皮肤满屏背景（UI["UI_login192.img"]["back"][0]，1024x768 CANVAS）。
		// 直接绘制，绕过 MapBackgrounds 对运行时异名 img 的索引问题。
		Sprite bg192;
		bool has_bg192 = false;

		// 建角页整屏场景 overlay（冒险家蘑菇村/骑士团凉亭/战神雪亭）。
		bool has_scene_flag = false;
		Sprite scene_sprite;
		Point<int16_t> scene_pos;
		bool enabled;
		bool has_map;
		bool has_backs;
		bool has_forest;
		bool has_frame;
		int step;
		int creation_job = -1; // -1=未选建角职业（step4 子步偏移不启用）

		Offset tween_from;
		Offset tween_to;
		uint32_t tween_start;
		uint32_t tween_duration;
		bool tween_active;
	};
}
