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
#include "SkillBullet.h"

#include "../../Data/BulletData.h"
#include "../../Util/Misc.h"

namespace ms
{
	Animation RegularBullet::get(const Char&, int32_t bulletid) const
	{
		return BulletData::get(bulletid).get_animation();
	}

	SingleBullet::SingleBullet(nl::node src)
	{
		ball = src["ball"];
	}

	Animation SingleBullet::get(const Char&, int32_t) const
	{
		return ball.animation;
	}

	uint16_t SingleBullet::get_rotate_period(const Char&) const
	{
		return ball.rotate_period;
	}

	BySkillLevelBullet::BySkillLevelBullet(nl::node src, int32_t id)
	{
		skillid = id;

		for (auto sub : src["level"])
		{
			auto level = string_conversion::or_zero<int32_t>(sub.name());
			bullets[level] = sub["ball"];
		}
	}

	Animation BySkillLevelBullet::get(const Char& user, int32_t) const
	{
		int32_t level = user.get_skilllevel(skillid);
		auto iter = bullets.find(level);

		if (iter != bullets.end())
			return iter->second.animation;
		else
			return {};
	}

	uint16_t BySkillLevelBullet::get_rotate_period(const Char& user) const
	{
		int32_t level = user.get_skilllevel(skillid);
		auto iter = bullets.find(level);
		if (iter != bullets.end())
			return iter->second.rotate_period;
		return 0;
	}

	// [2026-12-07] 高版本V技能弹道：shootobj/layerList/b1/<帧> 是真的弹道贴图 LIST。
	// 取整个 b1 LIST 构造 Animation（帧 origin/delay 由 Animation 逐帧读），交 Bullet 飞行渲染。
	VSkillBullet::VSkillBullet(nl::node src, int32_t)
	{
		nl::node b1 = src["shootobj"]["layerList"]["b1"];
		if (b1 && b1.size() > 0)
			animation = Animation(b1);
	}

	Animation VSkillBullet::get(const Char&, int32_t) const
	{
		return animation;
	}
}