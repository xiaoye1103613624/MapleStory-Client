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
#include "Camera.h"

#include "../Constants.h"

#include <cstdlib>

namespace ms
{
	Camera::Camera()
	{
		x.set(0.0);
		y.set(0.0);

		VWIDTH = Constants::Constants::get().get_viewwidth();
		VHEIGHT = Constants::Constants::get().get_viewheight();
	}

	void Camera::tremble(int8_t type, int32_t duration_ms)
	{
		tremble_type = type;
		// Packet delay is often seconds; clamp to a short visible shake window.
		int32_t ms = duration_ms;
		if (ms > 0 && ms < 50)
			ms *= 1000;
		if (ms <= 0)
			ms = 400;
		if (ms > 2000)
			ms = 2000;
		tremble_remain = ms;
		tremble_ox = 0.0;
		tremble_oy = 0.0;
	}

	void Camera::clear_tremble()
	{
		tremble_remain = 0;
		tremble_ox = 0.0;
		tremble_oy = 0.0;
	}

	void Camera::update(Point<int16_t> position)
	{
		int32_t new_width = Constants::Constants::get().get_viewwidth();
		int32_t new_height = Constants::Constants::get().get_viewheight();

		if (VWIDTH != new_width || VHEIGHT != new_height)
		{
			VWIDTH = new_width;
			VHEIGHT = new_height;
		}

		double next_x = x.get();
		double hdelta = VWIDTH / 2 - position.x() - next_x;

		if (std::abs(hdelta) >= 5.0)
			next_x += hdelta * (12.0 / VWIDTH);

		double next_y = y.get();
		double vdelta = VHEIGHT / 2 - position.y() - next_y;

		if (std::abs(vdelta) >= 5.0)
			next_y += vdelta * (12.0 / VHEIGHT);

		// 2026-11-26：地图比视口小时居中而不是贴左上。
		// 旧逻辑 `hbounds.length() < VWIDTH → next_x = hbounds.first()` 把小地图
		// （如室内 200000002 杂货店，约 800 宽）顶到屏幕左上角，1920 视口下右侧/
		// 下方大片露出天空底色（用户实拍）。居中后室内图落在视口中央，无复制、
		// 无拉伸、无重影，与 map-bg-viewport-fallback 已回滚的「复制淡出」方案无关。
		// viewx 是「加到世界坐标上的屏幕偏移」；地图中心 world_cx = -(hb.first+hb.second)/2，
		// 令 world_cx + viewx = VWIDTH/2 ⇒ viewx = VWIDTH/2 + (hb.first+hb.second)/2。
		if (hbounds.length() < VWIDTH)
			next_x = VWIDTH / 2 + (hbounds.first() + hbounds.second()) / 2;
		else if (next_x > hbounds.first())
			next_x = hbounds.first();
		else if (next_x < hbounds.second() + VWIDTH)
			next_x = hbounds.second() + VWIDTH;

		if (vbounds.length() < VHEIGHT)
			next_y = VHEIGHT / 2 + (vbounds.first() + vbounds.second()) / 2;
		else if (next_y > vbounds.first())
			next_y = vbounds.first();
		else if (next_y < vbounds.second() + VHEIGHT)
			next_y = vbounds.second() + VHEIGHT;

		// 震屏用独立偏移 + 每帧衰减，不写回 x/y（MinMS Camera.cpp:125-203）：
		// 旧实现把抖动累加进 x/y，下一帧 x.get() 已含上帧抖动 → 随机游走漂移。
		if (tremble_remain > 0)
		{
			int amp = (tremble_type != 0 ? 8 : 4);
			tremble_ox = static_cast<double>((std::rand() % (amp * 2 + 1)) - amp);
			tremble_oy = static_cast<double>((std::rand() % (amp * 2 + 1)) - amp);
			// ~16ms/frame，每帧衰减幅度（MinMS 0.85/0.92，这里取 0.9）。
			tremble_remain -= 16;
			if (tremble_remain < 0)
			{
				tremble_remain = 0;
				tremble_ox = tremble_oy = 0.0;
			}
			// 幅度按剩余时间线性收敛，避免恒定幅度到最后一帧突然消失。
			tremble_ox *= static_cast<double>(tremble_remain) / 400.0;
			tremble_oy *= static_cast<double>(tremble_remain) / 400.0;
			if (tremble_remain > 400)
			{
				tremble_ox = tremble_ox * 400.0 / static_cast<double>(tremble_remain);
				tremble_oy = tremble_oy * 400.0 / static_cast<double>(tremble_remain);
			}
		}

		x = next_x;
		y = next_y;
	}

	void Camera::set_position(Point<int16_t> position)
	{
		int32_t new_width = Constants::Constants::get().get_viewwidth();
		int32_t new_height = Constants::Constants::get().get_viewheight();

		if (VWIDTH != new_width || VHEIGHT != new_height)
		{
			VWIDTH = new_width;
			VHEIGHT = new_height;
		}

		x.set(VWIDTH / 2 - position.x());
		y.set(VHEIGHT / 2 - position.y());
	}

	void Camera::set_view(Range<int16_t> mapwalls, Range<int16_t> mapborders)
	{
		hbounds = -mapwalls;
		vbounds = -mapborders;
	}

	Point<int16_t> Camera::position() const
	{
		auto shortx = static_cast<int16_t>(std::round(x.get() + tremble_ox));
		auto shorty = static_cast<int16_t>(std::round(y.get() + tremble_oy));

		return { shortx, shorty };
	}

	Point<int16_t> Camera::position(float alpha) const
	{
		auto interx = static_cast<int16_t>(std::round(x.get(alpha) + tremble_ox));
		auto intery = static_cast<int16_t>(std::round(y.get(alpha) + tremble_oy));

		return { interx, intery };
	}

	Point<double> Camera::realposition(float alpha) const
	{
		return { x.get(alpha) + tremble_ox, y.get(alpha) + tremble_oy };
	}
}