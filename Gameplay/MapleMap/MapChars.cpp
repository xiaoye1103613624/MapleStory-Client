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
#include "MapChars.h"

#include "../../Constants.h"
#include "../../Net/Packets/PlayerInteractionPackets.h"

namespace ms
{
	namespace
	{
		Rectangle<int16_t> char_hit_bounds(Point<int16_t> absp)
		{
			// 命中框：脚底为锚，宽约 72、高约 110（站立体型）。
			return Rectangle<int16_t>(absp.x() - 36, absp.x() + 36, absp.y() - 110, absp.y());
		}
	}

	bool MapChars::find_char_at(Point<int16_t> position, Point<int16_t> viewpos, int32_t& cid, std::string& name) const
	{
		for (const auto& kv : chars)
		{
			const MapObject* mo = kv.second.get();

			if (!mo || !mo->is_active())
				continue;

			if (!char_hit_bounds(mo->get_position() + viewpos).contains(position))
				continue;

			cid = kv.first;

			if (const OtherChar* oc = dynamic_cast<const OtherChar*>(mo))
				name = oc->get_name();
			else
				name.clear();

			return true;
		}

		return false;
	}

	Cursor::State MapChars::send_cursor(bool pressed, Point<int16_t> position, Point<int16_t> viewpos)
	{
		// 与服务端 CHAR_INFO_REQUEST 一致：左键单击即请求角色信息窗。
		int32_t cid = 0;
		std::string name;

		if (!find_char_at(position, viewpos, cid, name))
			return Cursor::State::IDLE;

		if (pressed)
		{
			CharInfoRequestPacket(cid).dispatch();
			return Cursor::State::IDLE;
		}

		return Cursor::State::CANCLICK;
	}

	void MapChars::draw(Layer::Id layer, double viewx, double viewy, float alpha) const
	{
		chars.draw(layer, viewx, viewy, alpha);
	}

	void MapChars::draw_balloons(double viewx, double viewy, float alpha) const
	{
		// 2026-12-14：遍历所有旁观者，按当前插值位置单独提交聊天气泡。
		// 与 MapObjects::draw 同款视口剔除，避免屏幕外对象白做取帧/提交。
		const int32_t vw = Constants::Constants::get().get_viewwidth();
		const int32_t vh = Constants::Constants::get().get_viewheight();
		constexpr int32_t CULL_MARGIN = 512;
		constexpr int32_t BALLOON_LIFT = 85;

		for (const auto& kv : chars)
		{
			const MapObject* mo = kv.second.get();

			if (!mo || !mo->is_active())
				continue;

			const Point<int16_t> pos = mo->get_position();
			const int32_t sx = pos.x() + static_cast<int32_t>(viewx);
			const int32_t sy = pos.y() + static_cast<int32_t>(viewy);

			if (sx < -CULL_MARGIN || sx > vw + CULL_MARGIN
				|| sy < -CULL_MARGIN - BALLOON_LIFT || sy > vh + CULL_MARGIN)
				continue;

			if (const Char* ch = dynamic_cast<const Char*>(mo))
				ch->draw_balloon(viewx, viewy, alpha);
		}
	}

	void MapChars::update(const Physics& physics)
	{
		for (; !spawns.empty(); spawns.pop())
		{
			const CharSpawn& spawn = spawns.front();

			int32_t cid = spawn.get_cid();
			Optional<OtherChar> ochar = get_char(cid);

			if (ochar)
			{
				// TODO: Blank
			}
			else
			{
				chars.add(spawn.instantiate());
			}
		}

		chars.update(physics);
	}

	void MapChars::spawn(CharSpawn&& spawn)
	{
		spawns.emplace(std::move(spawn));
	}

	void MapChars::remove(int32_t cid)
	{
		chars.remove(cid);
	}

	void MapChars::clear()
	{
		chars.clear();
	}

	MapObjects * MapChars::get_chars()
	{
		return &chars;
	}

	const MapObjects * MapChars::get_chars() const
	{
		return &chars;
	}

	int32_t MapChars::find_id_by_name(const std::string& name) const
	{
		const MapObjects& objs = *get_chars();

		for (const auto& kv : objs)
		{
			if (const OtherChar* oc = dynamic_cast<const OtherChar*>(kv.second.get()))
				if (oc->get_name() == name)
					return kv.first;
		}

		return -1;
	}

	void MapChars::send_movement(int32_t cid, const std::vector<Movement>& movements)
	{
		if (Optional<OtherChar> otherchar = get_char(cid))
			otherchar->send_movement(movements);
	}

	void MapChars::update_look(int32_t cid, const LookEntry& look)
	{
		if (Optional<OtherChar> otherchar = get_char(cid))
			otherchar->update_look(look);
	}

	Optional<OtherChar> MapChars::get_char(int32_t cid)
	{
		return chars.get(cid);
	}
}