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
#include "Physics.h"

namespace ms
{
	const double GRAVFORCE = 0.14;
	const double SWIMGRAVFORCE = 0.03;
	const double FRICTION = 0.5;
	const double SLOPEFACTOR = 0.1;
	const double GROUNDSLIP = 3.0;
	const double FLYFRICTION = 0.05;
	const double SWIMFRICTION = 0.08;

	Physics::Physics(nl::node src)
	{
		fht = src;
	}

	Physics::Physics() {}

	void Physics::install_floor(int16_t x1, int16_t x2, int16_t y)
	{
		fht.install_floor(x1, x2, y);
	}

	void Physics::move_object(PhysicsObject& phobj) const
	{
		// 飞行怪豁免 update_fh：其 restick 分支会把 phobj.y 直接钉到 ground，
		// 导致悬浮怪（帕普拉图斯本体/龙王飞龙）沿地面行走（MinMS Physics.cpp:48-58）。
		if (phobj.type != PhysicsObject::Type::FLYING)
			fht.update_fh(phobj);

		// 履带位移每 tick 重算：先清零，避免离地/换类型后残留上一 tick 的推送量。
		phobj.hbelt = 0.0;

		// Use the appropriate physics for the terrain the object is on
		switch (phobj.type)
		{
		case PhysicsObject::Type::NORMAL:
			move_normal(phobj);
			fht.limit_movement(phobj);
			break;
		case PhysicsObject::Type::FLYING:
			move_flying(phobj);
			// 只做水平墙体钳制，不用 limit_movement 的垂直吸附。
			fht.limit_horizontal(phobj);
			break;
		case PhysicsObject::Type::SWIMMING:
			move_swimming(phobj);
			fht.limit_movement(phobj);
			break;
		case PhysicsObject::Type::FIXATED:
		default:
			break;
		}

		// Move the object forward
		phobj.move();
	}

	void Physics::move_normal(PhysicsObject& phobj) const
	{
		phobj.vacc = 0.0;
		phobj.hacc = 0.0;

		if (phobj.onground)
		{
			phobj.vacc += phobj.vforce;
			phobj.hacc += phobj.hforce;

			// 履带：foothold 的 force 单位取 px/s，按本客户端 Constants::TIMESTEP(8ms) 折算成
			// 每 tick 位移。只走 hbelt，不进 hspeed，否则会被 GROUNDSLIP 摩擦项一路吃掉。
			if (phobj.fhforce != 0)
				phobj.hbelt = phobj.fhforce * Constants::TIMESTEP / 1000.0;

			if (phobj.hacc == 0.0 && phobj.hspeed < 0.1 && phobj.hspeed > -0.1)
			{
				phobj.hspeed = 0.0;
			}
			else
			{
				double inertia = phobj.hspeed / GROUNDSLIP;
				double slopef = phobj.fhslope;

				if (slopef > 0.5)
					slopef = 0.5;
				else if (slopef < -0.5)
					slopef = -0.5;

				// 2026-12-18 天气物理：雪地打滑——摩擦随积雪厚度降低（越滑越难停），
				// 但保留一个下限避免完全失控。仅对玩家（weather_slip>0）生效。
				const double slip = phobj.weather_slip;
				const double friction = FRICTION * (1.0 - 0.72 * slip);
				phobj.hacc -= (friction + SLOPEFACTOR * (1.0 + slopef * -inertia)) * inertia;

				// 迎风减速：与运动方向相反的恒定阻力；逆风行进更费力，顺风略助推。
				// headwind>0 表示风从右往左吹（阻碍向右运动），故取 -wind 加到 hacc。
				if (phobj.weather_headwind != 0.0)
					phobj.hacc -= phobj.weather_headwind * 0.035;
			}
		}
		else if (phobj.is_flag_not_set(PhysicsObject::Flag::NOGRAVITY))
		{
			phobj.vacc += GRAVFORCE;
		}

		phobj.hforce = 0.0;
		phobj.vforce = 0.0;

		phobj.hspeed += phobj.hacc;
		phobj.vspeed += phobj.vacc;
	}

	void Physics::move_flying(PhysicsObject& phobj) const
	{
		phobj.hacc = phobj.hforce;
		phobj.vacc = phobj.vforce;
		phobj.hforce = 0.0;
		phobj.vforce = 0.0;

		phobj.hacc -= FLYFRICTION * phobj.hspeed;
		phobj.vacc -= FLYFRICTION * phobj.vspeed;

		phobj.hspeed += phobj.hacc;
		phobj.vspeed += phobj.vacc;

		if (phobj.hacc == 0.0 && phobj.hspeed < 0.1 && phobj.hspeed > -0.1)
			phobj.hspeed = 0.0;

		if (phobj.vacc == 0.0 && phobj.vspeed < 0.1 && phobj.vspeed > -0.1)
			phobj.vspeed = 0.0;
	}

	void Physics::move_swimming(PhysicsObject& phobj) const
	{
		phobj.hacc = phobj.hforce;
		phobj.vacc = phobj.vforce;
		phobj.hforce = 0.0;
		phobj.vforce = 0.0;

		phobj.hacc -= SWIMFRICTION * phobj.hspeed;
		phobj.vacc -= SWIMFRICTION * phobj.vspeed;

		if (phobj.is_flag_not_set(PhysicsObject::Flag::NOGRAVITY))
			phobj.vacc += SWIMGRAVFORCE;

		phobj.hspeed += phobj.hacc;
		phobj.vspeed += phobj.vacc;

		if (phobj.hacc == 0.0 && phobj.hspeed < 0.1 && phobj.hspeed > -0.1)
			phobj.hspeed = 0.0;

		if (phobj.vacc == 0.0 && phobj.vspeed < 0.1 && phobj.vspeed > -0.1)
			phobj.vspeed = 0.0f;
	}

	Point<int16_t> Physics::get_y_below(Point<int16_t> position) const
	{
		int16_t ground = fht.get_y_below(position);

		return Point<int16_t>(position.x(), ground - 1);
	}

	SpawnPoint Physics::resolve_spawn_point(Point<int16_t> position, uint16_t fhid) const
	{
		return fht.resolve_spawn_point(position, fhid);
	}

	const FootholdTree& Physics::get_fht() const
	{
		return fht;
	}
}