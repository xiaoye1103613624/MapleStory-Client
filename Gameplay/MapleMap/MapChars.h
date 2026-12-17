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

#include "MapObjects.h"

#include "../Spawn.h"

#include "../../Character/OtherChar.h"
#include "../../IO/Cursor.h"

namespace ms
{
	// A collection of remote controlled characters on a map
	class MapChars
	{
	public:
		// Draw all characters on a layer
		void draw(Layer::Id layer, double viewx, double viewy, float alpha) const;
		// 2026-12-14：所有角色聊天气泡统一提交（脱离 layer，避免被梯子/绳子遮挡）。
		void draw_balloons(double viewx, double viewy, float alpha) const;
		// Update all characters
		void update(const Physics& physics);

		// Send mouse input to clickable characters (hover → CANCLICK, click →
		// 请求角色信息窗 CharInfoRequestPacket，与点击「查看角色信息」同一包)。
		Cursor::State send_cursor(bool pressed, Point<int16_t> position, Point<int16_t> viewpos);

		// 屏幕坐标命中其他玩家：成功写 cid/name 并返回 true（右键 ContextMenu / 双击情报用）。
		bool find_char_at(Point<int16_t> position, Point<int16_t> viewpos, int32_t& cid, std::string& name) const;

		// Spawn a new character, if it has not been spawned yet.
		void spawn(CharSpawn&& spawn);
		// Remove a character
		void remove(int32_t cid);
		// Remove all characters
		void clear();

		// Returns a reference to the MapObjects` object
		MapObjects* get_chars();
		const MapObjects* get_chars() const;
		// 按角色名查找地图上已加载角色的 oid（聊天点名「查看角色信息」用）。找不到返回 -1。
		int32_t find_id_by_name(const std::string& name) const;

		// Update a character's movement
		void send_movement(int32_t cid, const std::vector<Movement>& movements);
		// Update a character's look
		void update_look(int32_t cid, const LookEntry& look);

		Optional<OtherChar> get_char(int32_t cid);

	private:
		MapObjects chars;

		std::queue<CharSpawn> spawns;
	};
}