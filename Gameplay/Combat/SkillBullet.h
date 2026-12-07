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

#include "../../Character/Char.h"

namespace ms
{
	class SkillBullet
	{
	public:
		virtual ~SkillBullet() {}

		virtual Animation get(const Char& user, int32_t bulletid) const = 0;
		// Skill.wz ball/rotatePeriod（每转一圈毫秒数；0=不旋转）。
		// 三端原生对齐 MinMS SkillBullet.h:31，live 1411.img ball/rotatePeriod=400 实证。
		virtual uint16_t get_rotate_period(const Char& user) const
		{
			(void)user;
			return 0;
		}

	protected:
		struct Ball
		{
			Animation animation;
			uint16_t rotate_period = 0;

			Ball(nl::node src)
			{
				animation = src;
				rotate_period = static_cast<uint16_t>(src["rotatePeriod"].get_integer(0));
			}

			Ball() {}
		};
	};

	class RegularBullet : public SkillBullet
	{
	public:
		Animation get(const Char& user, int32_t bulletid) const override;
	};

	class SingleBullet : public SkillBullet
	{
	public:
		SingleBullet(nl::node src);

		Animation get(const Char& user, int32_t bulletid) const override;
		uint16_t get_rotate_period(const Char& user) const override;

	private:
		Ball ball;
	};

	class BySkillLevelBullet : public SkillBullet
	{
	public:
		BySkillLevelBullet(nl::node src, int32_t skillid);

		Animation get(const Char& user, int32_t bulletid) const override;
		uint16_t get_rotate_period(const Char& user) const override;

	private:
		std::unordered_map<int32_t, Ball> bullets;
		int32_t skillid;
	};

	// [2026-12-07] 高版本V技能弹道：282/192 把飞行体放在 shootobj/layerList/b1/<帧>
	// （而非本端传统的 ball 节点）。get() 返回该弹道贴图 Animation，交给 Bullet 飞行系统渲染。
	// moveList(速度驱动 pos/v) 由本端 Bullet 直线飞行近似——路径语义简化，外观/命中闭环。
	class VSkillBullet : public SkillBullet
	{
	public:
		VSkillBullet(nl::node src, int32_t skillid);

		Animation get(const Char& user, int32_t bulletid) const override;

	private:
		Animation animation;
	};
}