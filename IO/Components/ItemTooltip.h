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

#include "TextTooltip.h"

#include "../../Graphics/Geometry.h"
#include "../../Graphics/Text.h"
#include "../../Graphics/Texture.h"

namespace ms
{
	class ItemTooltip : public Tooltip
	{
	public:
		ItemTooltip();

		void draw(Point<int16_t> position) const override;

		bool set_item(int32_t itemid);

	private:
		void draw_item_icon(Point<int16_t> pos) const;

		int32_t itemid;
		int16_t fillwidth;
		int16_t fillheight;
		int16_t descdelta;
		Texture itemicon;
		// 2026-11-11：与 EquipTooltip 同源，程序自绘灰底，不再依赖 IconBase/0 白底黑框位图。
		ColorBox iconbase_box;

		Text name;
		Text desc;
		Text qual;
		// 2026-11-29: 名称上方显示 "ID: 真实id"（用户要求，便于查资源）
		Text itemid_label;
		TooltipBackdrop backdrop;
		bool untradable;
		bool unique;
	};
}
