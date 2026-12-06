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
#include "PetLook.h"
#include "../../Constants.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	PetLook::PetLook(int32_t iid, std::string nm, int32_t uqid, Point<int16_t> pos, uint8_t st,
		int32_t, bool nametag, bool balloon, uint16_t attr)
	{
		itemid = iid;
		name = nm;
		uniqueid = uqid;
		has_name_tag = nametag;
		has_chat_balloon = balloon;
		attribute = attr;

		set_position(pos.x(), pos.y());
		// 注意：用 uint8_t 重载（含 flip 奇偶）设置初始朝向，不能用 Stance 重载。
		set_stance(st);

		namelabel = Text(Text::Font::A13M, Text::Alignment::CENTER, Color::Name::WHITE, Text::Background::NAMETAG, name);

		std::string strid = std::to_string(iid);
		nl::node src = nl::nx::Item["Pet"][strid + ".img"];

		animations[Stance::MOVE] = src["move"];
		animations[Stance::STAND] = src["stand0"];
		animations[Stance::JUMP] = src["jump"];
		animations[Stance::ALERT] = src["alert"];
		animations[Stance::PRONE] = src["prone"];
		animations[Stance::FLY] = src["fly"];
		animations[Stance::HANG] = src["hang"];
		// 原生荒废待机动画：节点存在才加载（Animation 无 is_valid 接口，用标志位）。
		if (nl::node hungry_node = src["hungry"])
		{
			hungry_anim = hungry_node;
			has_hungry_anim = true;
		}

		nl::node effsrc = nl::nx::Effect["PetEff.img"][strid];

		animations[Stance::WARP] = effsrc["warp"];
	}

	PetLook::PetLook()
	{
		itemid = 0;
		name = "";
		uniqueid = 0;
		stance = Stance::STAND;
	}

	void PetLook::draw(double viewx, double viewy, float alpha) const
	{
		Point<int16_t> absp = phobj.get_absolute(viewx, viewy, alpha);

		// 2026-12-01：act 表情/动作优先（MinMS draw 同口径），播完回 stance。
		if (act_active)
			act_anim.draw(DrawArgument(absp, flip), alpha);
		// 原生：待机时荒废度低走 hungry 动画（MinMS draw 同口径）。
		else if (stance == Stance::STAND && hungry && has_hungry_anim)
			hungry_anim.draw(DrawArgument(absp, flip), alpha);
		else
			animations[stance].draw(DrawArgument(absp, flip), alpha);

		// 名牌/气泡开关由 addPetInfo 包下发，不为 0 才画（原生行为）。
		if (has_name_tag)
			namelabel.draw(absp);
		if (has_chat_balloon)
			chatballoon.draw(absp - Point<int16_t>(0, 52));
	}

	// 2026-12-06 192宠物靠近掉落物：设目标/清目标/查询。
	void PetLook::set_loot_target(Point<int16_t> target) { loot_target = target; has_loot_target_flag = true; }
	void PetLook::clear_loot_target() { has_loot_target_flag = false; }
	bool PetLook::has_loot_target() const { return has_loot_target_flag; }

	void PetLook::update(const Physics& physics, Point<int16_t> charpos, double char_hspeed)
	{
		chatballoon.update();

		// 原生跟随参数（MinMS PetLook.cpp:360-373）：地面阻尼 0.15、爬行 0.32、
		// 追速上限取主人 45%、飞行力 0.12、瞬移盒 280、缰绳 80（不是 50）。
		static const double PET_DRAG = 0.15;
		static const double PET_CRAWL = 0.32;
		static const double PET_CHASE_RATIO = 0.45;
		static const double PETFLYFORCE = 0.12;
		static const double PET_WARP_DIST = 280.0;
		static const int16_t PET_LEASH = 80;

		Point<int16_t> curpos = phobj.get_position();

		switch (stance)
		{
		case Stance::STAND:
		case Stance::MOVE:
			// 2026-12-06：有拾取目标时优先朝掉落物移动（192 WorkUpdateActive同构），与跟随互斥。
			if (has_loot_target_flag)
			{
				const int16_t dx = static_cast<int16_t>(loot_target.x() - curpos.x());
				const int16_t dy = static_cast<int16_t>(loot_target.y() - curpos.y());
				if (std::abs(dx) <= 20 && std::abs(dy) <= 40)
				{
					has_loot_target_flag = false;
					phobj.hspeed = 0.0; phobj.hforce = 0.0;
					set_stance(Stance::STAND);
				}
				else
				{
					if (curpos.distance(loot_target) > PET_WARP_DIST)
						set_position(loot_target.x(), loot_target.y());
					const double loot_speed = 0.5;
					phobj.hspeed = dx > 0 ? loot_speed : -loot_speed;
					phobj.hforce = dx > 0 ? loot_speed * PET_DRAG : -loot_speed * PET_DRAG;
					flip = dx > 0;
					set_stance(Stance::MOVE);
				}
				phobj.type = PhysicsObject::Type::NORMAL;
				phobj.clear_flag(PhysicsObject::Flag::NOGRAVITY);
				physics.move_object(phobj);
				update_animation(char_hspeed);
				break;
			}
			if (curpos.distance(charpos) > PET_WARP_DIST)
			{
				set_position(charpos.x(), charpos.y());
				phobj.hspeed = 0.0;
				phobj.hforce = 0.0;
				set_stance(Stance::STAND);
			}
			else
			{
				const double owner = std::abs(char_hspeed);
				double cap = PET_CRAWL;
				if (owner > 0.25)
					cap = owner * PET_CHASE_RATIO;
				const double hold = cap * PET_DRAG;
				const int16_t dx = static_cast<int16_t>(charpos.x() - curpos.x());

				// 2026-12-04：原生v83(CVecCtrlPet::WorkUpdateActive@0x9c4137)速度不靠attribute，
				// flag=0本就正常。本端照搬MinMS chase cap把宠限速45%(attribute=0时不跟主人速)
				// 才是"恒低速"真因——本地宠默认跟随主人速度，cap逻辑保留兜底。
				if (char_hspeed != 0.0)
				{
					phobj.hspeed = char_hspeed;
					flip = char_hspeed > 0;
					set_stance(Stance::MOVE);
				}
				else if (dx > PET_LEASH)
				{
					phobj.hspeed = cap;
					phobj.hforce = hold;
					flip = true;
					set_stance(Stance::MOVE);
				}
				else if (dx < -PET_LEASH)
				{
					phobj.hspeed = -cap;
					phobj.hforce = -hold;
					flip = false;
					set_stance(Stance::MOVE);
				}
				else
				{
					// 关键：STAND 时必须清 hspeed，否则残留速度让宠物站着还在滑行、
					// 且 MovePet 广播 run 速度（MinMS :425-429 注释）。
					phobj.hforce = 0.0;
					phobj.hspeed = 0.0;
					set_stance(Stance::STAND);
				}
			}
			phobj.type = PhysicsObject::Type::NORMAL;
			phobj.clear_flag(PhysicsObject::Flag::NOGRAVITY);
			break;
		case Stance::HANG:
			set_position(charpos.x(), charpos.y());
			phobj.set_flag(PhysicsObject::Flag::NOGRAVITY);
			break;
		case Stance::FLY:
			if ((charpos - curpos).length() > PET_WARP_DIST)
			{
				set_position(charpos.x(), charpos.y());
			}
			else
			{
				if (charpos.x() - curpos.x() > 50)
				{
					phobj.hforce = PETFLYFORCE;
					flip = true;   // 与 MOVE 分支同约定：向右追 flip=true
				}
				else if (charpos.x() - curpos.x() < -50)
				{
					phobj.hforce = -PETFLYFORCE;
					flip = false;
				}
				else
					phobj.hforce = 0.0f;

				if (charpos.y() - curpos.y() > 50.0f)
					phobj.vforce = PETFLYFORCE;
				else if (charpos.y() - curpos.y() < -50.0f)
					phobj.vforce = -PETFLYFORCE;
				else
					phobj.vforce = 0.0f;
			}
			phobj.type = PhysicsObject::Type::FLYING;
			phobj.clear_flag(PhysicsObject::Flag::NOGRAVITY);
			break;
		}

		physics.move_object(phobj);
		update_animation(char_hspeed);
	}

	void PetLook::update_animation(double char_hspeed)
	{
		// 原生（MinMS PetLook.cpp:301-334）：move 是 3 帧约 430ms，
		// 固定 TIMESTEP 步进会让帧 0（跨步）卡住。MOVE/FLY 按真实 hspeed 缩放
		// 步进并保底 3ms，STAND/hungry 保持 WZ delay。
		uint16_t anim_step = Constants::TIMESTEP;
		if (stance == Stance::MOVE || stance == Stance::FLY)
		{
			const double rate = std::min(1.0, std::abs(phobj.hspeed) / 0.9);
			const double stepped = Constants::TIMESTEP * rate;
			anim_step = static_cast<uint16_t>(std::max(3.0, stepped));
		}
		// 2026-12-01：act 表情动画推进，播完自动回 stance（MinMS update_animation）。
		if (act_active)
		{
			act_anim.update(anim_step);
			act_elapsed = static_cast<uint16_t>(act_elapsed + anim_step);
			if (act_elapsed >= act_duration)
				act_active = false;
			return;
		}
		if (stance == Stance::STAND && hungry && has_hungry_anim)
			hungry_anim.update(anim_step);
		else
			animations[stance].update(anim_step);
	}

	// 2026-12-01：act(0..9) 表情/动作——照 MinMS PetLook.cpp:337-356。
	// act 字符串来自 PetData::get_command_act，查 item/Pet/<id>.img/<act>。
	void PetLook::play_act(const std::string& act)
	{
		if (act.empty())
			return;
		nl::node src = nl::nx::Item["Pet"][std::to_string(itemid) + ".img"][act];
		if (!src)
			return;
		act_anim = Animation(src, 0, false, true);
		act_duration = act_anim.total_delay();
		act_elapsed = 0;
		act_active = act_duration > 0;
	}

	void PetLook::set_position(int16_t x, int16_t y)
	{
		phobj.set_x(x);
		phobj.set_y(y);
	}

	void PetLook::set_stance(Stance st)
	{
		if (stance != st)
		{
			stance = st;
			animations[stance].reset();
		}
	}

	void PetLook::set_stance(uint8_t stancebyte)
	{
		// 原生（MinMS PetLook.cpp:619-625）：奇偶是朝向位，偶=左、奇=右。
		// 旧代码 odd=flip（奇=左）把每只远端宠物左右镜像了。
		flip = (stancebyte % 2) == 0;
		stance = stancebyvalue(stancebyte);
	}

	void PetLook::set_hungry(bool h)
	{
		if (hungry != h)
		{
			hungry = h;
			hungry_anim.reset();
		}
	}

	void PetLook::set_name(const std::string& nm)
	{
		name = nm;
		namelabel.change_text(name);
	}

	void PetLook::speak(const std::string& line)
	{
		chatballoon.change_text(line);
	}

	uint8_t PetLook::stance_to_wire() const
	{
		// 与 stancebyvalue 互逆：base=(ordinal+1)*2，低位朝向（flip=true→1）。
		// 旧上报 ordinal*2 会让 MOVE(0)→wire 0（解析落 default=STAND），
		// 其他玩家看到的状态/朝向全错。
		const uint8_t base = static_cast<uint8_t>((static_cast<uint8_t>(stance) + 1) * 2);
		// 与 set_stance 互逆：flip=true(左)→偶数低位0，flip=false(右)→奇数低位1。
		return static_cast<uint8_t>(base | (flip ? 0 : 1));
	}

	int32_t PetLook::get_itemid() const
	{
		return itemid;
	}

	int32_t PetLook::get_uniqueid() const
	{
		return uniqueid;
	}

	const std::string& PetLook::get_name() const
	{
		return name;
	}

	PetLook::Stance PetLook::get_stance() const
	{
		return stance;
	}

	Point<int16_t> PetLook::get_position() const
	{
		return phobj.get_position();
	}

	const PhysicsObject& PetLook::get_phobj() const
	{
		return phobj;
	}
}