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
#include <cmath>   // 2026-12-09: std::hypot/std::lround（远端移动回放）
#include <limits>  // 2026-12-09: std::numeric_limits（HANG foothold 重绑）

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	PetLook::PetLook(int32_t iid, std::string nm, int32_t uqid, Point<int16_t> pos, uint8_t st,
		int32_t fhid, bool nametag, bool balloon, uint16_t attr)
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
		// 2026-12-09 对齐 MinMS PetLook.cpp:111-120：fhid 落地 + 远端回放初值。
		if (fhid > 0)
		{
			phobj.fhid = static_cast<uint16_t>(fhid);
			phobj.onground = true;
		}
		lastmove = Movement(pos.x(), pos.y(), phobj.get_last_x(), phobj.get_last_y(), st, 1);
		last_good_pos = pos;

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

	// 2026-12-09: 删除 192 遗留的 loot_target 拾取引导——083 原生宠物不主动走向掉落物，
	// 只做橡皮筋跟随 + 超距瞬移，拾取是「半径内查找即发包」（Stage::try_pet_loot）。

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
			// 2026-12-09 回归 083 原生纯跟随（MinMS PetLook.cpp:378-431），逐条对齐：
			//  ① 无 loot_target 引导（原生宠物不主动走向掉落物）——删掉整套走过去逻辑。
			//  ② 超距(>280)才瞬移回主人身边；否则橡皮筋跟随。
			//  ③ LEASH 缰绳：X 或 Y 任一超 80 才追（修旧只看 X 轴、垂直落差不追）。
			//  ④ OWNER_SPEED 位（attribute&0x01）置位且主人移动时 1:1 跟速；
			//     否则按 cap=owner*0.45 限速（修旧 cap 死代码 + 无条件 1:1）。
			//  ⑤ flip 语义（2026-12-09 二次纠错）：083 宠物 WZ 素材默认朝左，
			//     DrawArgument(flip) 在 flip=true 时 xscale=-1 镜像成朝右（DrawArgument.h:34/43）。
			//     故「向右跑→flip=true」是原生口径（MinMS PetLook.cpp:404/413/449 同此）。
			//     上一轮误判 flip=true=朝左而改成反向 → 向右跑不镜像→倒着走，本轮改回。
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
				// 2026-12-09 对齐 MinMS:407/416：原生缰绳只看 X 轴 dx，
				// 垂直落差由上方 280 的 2D distance 瞬移兜底（不单独追 y）。
				const bool outside_leash = dx > PET_LEASH || dx < -PET_LEASH;

				if (char_hspeed != 0.0)
				{
					// 2026-12-09 恢复 12-04 真机修复（撤销本轮盲从 MinMS cap 造成的恒低速）：
					// 本端宠物默认 1:1 跟主人速度（attribute 多数为 0，不走 OWNER_SPEED 门）。
					phobj.hspeed = char_hspeed;
					flip = char_hspeed > 0;
					set_stance(Stance::MOVE);
				}
				else if (outside_leash)
				{
					phobj.hspeed = dx > 0 ? cap : -cap;
					phobj.hforce = dx > 0 ? hold : -hold;
					flip = dx > 0; // 原生口径(MinMS:413)：向右追(dx>0)→flip=true
					set_stance(Stance::MOVE);
				}
				else
				{
					// 缰绳内：清速度，避免 STAND 残留 hspeed 让 MovePet 广播 run。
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
			// 2026-12-09 爬绳掉落修复：HANG 每帧贴主人坐标但从不重绑 foothold，
			// 主人爬完绳切 STAND 时宠物 fh 还停留在下层平台 → 按旧地面判定掉落。
			// 按当前 xy 取脚下最近平台重绑 fh + onground，切回 STAND 时站对平台。
			{
				const uint16_t ground_fh = physics.get_fht().foothold_underneath(
					static_cast<int16_t>(charpos.x()), static_cast<int16_t>(charpos.y()),
					std::numeric_limits<int16_t>::max());
				if (ground_fh != 0)
				{
					phobj.fhid = ground_fh;
					phobj.onground = true;
				}
			}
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
					flip = true;   // 原生口径(MinMS:449)：向右追→flip=true
				}
				else if (charpos.x() - curpos.x() < -50)
				{
					phobj.hforce = -PETFLYFORCE;
					flip = false;  // 原生口径(MinMS:454)：向左追→flip=false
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

	// 2026-12-09 对齐 MinMS PetLook.cpp:83-96：这些移动命令是瞬移（跳过超距回退）。
	static bool is_pet_teleport_command(uint8_t command)
	{
		switch (command)
		{
		case 3: case 4: case 7: case 8: case 9:
			return true;
		default:
			return false;
		}
	}

	void PetLook::queue_movement(const Movement& move)
	{
		// 远端宠物收到完整 movements 队列后逐帧回放（MinMS update_remote 前置）。
		remote_moves.push(move);
		remote_path_active = true;
		if (remote_timer == 0)
			remote_timer = 1;
	}

	void PetLook::apply_movement_target(const Movement& move)
	{
		// MinMS PetLook.cpp:485-519：相对坐标转绝对 + 超距回退到 last_good_pos + fh 更新。
		Movement m = move;
		if (m.type == Movement::RELATIVE)
		{
			const double tx = phobj.crnt_x() + static_cast<double>(m.xpos);
			const double ty = phobj.crnt_y() + static_cast<double>(m.ypos);
			m.xpos = static_cast<int16_t>(std::lround(tx));
			m.ypos = static_cast<int16_t>(std::lround(ty));
			m.type = Movement::ABSOLUTE;
		}
		const double dx = static_cast<double>(m.xpos) - phobj.crnt_x();
		const double dy = static_cast<double>(m.ypos) - phobj.crnt_y();
		const double dist = std::hypot(dx, dy);
		const bool teleport = is_pet_teleport_command(m.command) || m.type == Movement::JUMPDOWN;
		if (!teleport && dist > MAX_NORMAL_STEP)
		{
			m.xpos = last_good_pos.x();
			m.ypos = last_good_pos.y();
			m.type = Movement::ABSOLUTE;
		}
		else
		{
			last_good_pos = Point<int16_t>(m.xpos, m.ypos);
		}
		if (m.fh != 0)
			phobj.fhid = static_cast<uint16_t>(m.fh);
		lastmove = m;
	}

	void PetLook::snap_to_lastmove()
	{
		// MinMS PetLook.cpp:521-528：逐帧吸附到 lastmove 并清速度。
		phobj.set_x(static_cast<double>(lastmove.xpos));
		phobj.set_y(static_cast<double>(lastmove.ypos));
		phobj.hspeed = 0.0;
		phobj.vspeed = 0.0;
		phobj.normalize();
	}

	void PetLook::update_remote(const Physics& physics, Point<int16_t> charpos, double char_hspeed)
	{
		// MinMS PetLook.cpp:530-560：无远端队列时走本地跟随；有队列则逐帧回放。
		if (!remote_path_active)
		{
			update(physics, charpos, char_hspeed);
			return;
		}
		if (remote_timer > 1)
		{
			--remote_timer;
		}
		else if (remote_timer == 1)
		{
			if (!remote_moves.empty())
			{
				Movement next = remote_moves.front();
				remote_moves.pop();
				apply_movement_target(next);
			}
			else
			{
				remote_timer = 0;
				remote_path_active = false;
			}
		}
		set_stance(lastmove.newstate);
		snap_to_lastmove();
		physics.get_fht().update_fh(phobj);
		update_animation(char_hspeed);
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