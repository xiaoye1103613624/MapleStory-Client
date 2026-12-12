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

#include "../../Graphics/Animation.h"
#include "../../Graphics/Text.h"
#include "../../IO/Components/ChatBalloon.h"
#include "../../Template/EnumMap.h"

#include "../../Gameplay/Physics/Physics.h"
#include "../../Gameplay/Movement.h"   // 2026-12-09: 远端宠物移动回放

#include <queue>

namespace ms
{
	class PetLook
	{
	public:
		enum Stance : uint8_t
		{
			MOVE,
			STAND,
			JUMP,
			ALERT,
			PRONE,
			FLY,
			HANG,
			WARP,
			LENGTH
		};

		// 原生 stancebyte 编码（MinMS PetLook.h:57-72 / Angel）：低位是朝向位，
		// 高位是 stance 本体，必须是 value & ~1 后查表，不能 value/2 当枚举。
		// 旧 value/2 让 value=2(MOVE) 读成 STAND、value=4(STAND) 读成 JUMP，
		// 远端宠物该站时跑、该走时跳（腿频异常根因之一）。
		static Stance stancebyvalue(uint8_t value)
		{
			const uint8_t base = static_cast<uint8_t>(value & ~1u);
			switch (base)
			{
			case 2:  return MOVE;
			case 4:  return STAND;
			case 6:  return JUMP;
			case 8:  return ALERT;
			case 10: return PRONE;
			case 12: return FLY;
			case 14:
			case 16: return HANG;
			default: return STAND;
			}
		}

		// has_name_tag/has_chat_balloon 来自 addPetInfo 包（MapObjectHandlers 已读到，
		// 此前被丢弃）；attribute 是库存包携带的 PetAttribute 位掩码，OWNER_SPEED
		// 位让宠物跟随主人速度（petspeed 任务）。服务端包未提供时取默认值。
		PetLook(int32_t iid, std::string name, int32_t uniqueid, Point<int16_t> pos, uint8_t stance,
			int32_t fhid, bool has_name_tag = false, bool has_chat_balloon = false, uint16_t attribute = 0);
		PetLook();

		void draw(double viewx, double viewy, float alpha) const;
		// char_hspeed = 主人真实 PhysicsObject::hspeed（不是 stance 速率），
		// 供 OWNER_SPEED 位与追速 cap 使用。默认 0 兼容旧调用点。
		void update(const Physics& physics, Point<int16_t> charpos, double char_hspeed = 0.0);

	private:
		// 按真实 hspeed 缩放动画步进（原生 MOVE/FLY 节律），供 update 调用。
		void update_animation(double char_hspeed);

	public:
		void set_position(int16_t xpos, int16_t ypos);
		void set_stance(Stance stance);
		void set_stance(uint8_t stancebyte);
		// 2026-12-09 对齐 MinMS PetLook.cpp:485-560：远端宠物移动平滑回放。
		void queue_movement(const Movement& move);            // 收一个移动帧入队
		void apply_movement_target(const Movement& move);     // 相对转绝对 + 超距回退 + fh 更新
		void snap_to_lastmove();                              // 逐帧吸附到 lastmove
		void update_remote(const Physics& physics, Point<int16_t> charpos, double char_hspeed);
		void set_name(const std::string& nm);
		// 宠物说话：s9 PetChatHandler 广播 (cid, index, 0, act, text, balloon)；
		// 气泡画在宠物自身上方而非主人（原生行为）。
		void speak(const std::string& line);
		// 2026-12-01：act(0..9) 宠物表情/动作——照 MinMS PetLook::play_act，
		// 查 item/Pet/<id>.img/<act> 动画，播完回 stance。
		void play_act(const std::string& act);
		// 2026-12-01：改名包 tag(bool) = 名字牌开关（angel OnNameChanged / s9 hasPetNameTag）。
		void set_name_tag(bool on) { has_name_tag = on; }
		// 饱食度变化（荒废度）：原生 hungry 时待机走 stand0 之外的饿动画。
		void set_hungry(bool hungry);
		// attribute 位掩码：OWNER_SPEED 位让宠物跟主人速度。
		void set_attribute(uint16_t attr) { attribute = attr; }
		bool follows_owner_speed() const { return (attribute & PET_OWNER_SPEED) != 0; }

		// 2026-11-30：修正为 0x01（MinMS Pet.h:12 与 s9 Pet.java:58 均为 0x01；
		// 旧值 0x04 注释冒充 MinMS 实为错误值 → follows_owner_speed 恒 false）。
		static constexpr uint16_t PET_OWNER_SPEED = 0x01;

		// 当前 stance + 朝向编码成 wire stancebyte（与 stancebyvalue 互逆）：
		// base=(ordinal+1)*2（MOVE→2/STAND→4/…），低位朝向 0=左 1=右。
		// 供 MovePet 上报，确保其他客户端用原生 stancebyvalue 解析出正确状态/朝向。
		uint8_t stance_to_wire() const;

		int32_t get_itemid() const;
		int32_t get_uniqueid() const;
		const std::string& get_name() const;
		Stance get_stance() const;
		Point<int16_t> get_position() const;
		const PhysicsObject& get_phobj() const;
		// 2026-12-09: 删除 192 遗留 loot_target 接口——083 原生宠物纯跟随，不主动走向掉落物。

	private:
		int32_t itemid;
		std::string name;
		int32_t uniqueid;
		Stance stance;
		bool flip;
		bool has_name_tag = false;
		bool has_chat_balloon = false;
		bool hungry = false;
		bool has_hungry_anim = false;        // src["hungry"] 是否存在
		uint16_t attribute = 0;              // PetAttribute 位掩码（OWNER_SPEED 等）
		Animation hungry_anim;               // 饿了时的待机替代动画（src["hungry"])
		// 2026-12-01：act 表情动画三件套（MinMS PetLook.h:163-166）。
		Animation act_anim;
		uint16_t act_duration = 0;
		uint16_t act_elapsed = 0;
		bool act_active = false;

		// 2026-12-09: 远端宠物移动回放状态（MinMS PetLook.cpp:485-560）。
		static constexpr double MAX_NORMAL_STEP = 600.0; // 单次移动合法步长上限
		Movement lastmove;
		Point<int16_t> last_good_pos{ 0, 0 };
		std::queue<Movement> remote_moves;
		uint16_t remote_timer = 0;
		bool remote_path_active = false;

		EnumMap<Stance, Animation> animations;
		PhysicsObject phobj;
		Text namelabel;
		ChatBalloon chatballoon;
	};
}