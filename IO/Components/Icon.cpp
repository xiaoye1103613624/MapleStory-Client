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
#include "Icon.h"

#include "Charset.h"

#include "../../Audio/Audio.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// 2026-11-29：现金道具角标（原生 MinMS Icon.cpp cash_mark_texture 同款）。
	// UI/CashShop.img/CashItem/0 = 13x13, origin (12,12)，画在 32x32 格右下角。
	static const Texture& cash_mark_texture()
	{
		static const Texture mark = nl::nx::UI["CashShop.img"]["CashItem"]["0"];
		return mark;
	}

	Icon::Icon() : Icon(std::make_unique<NullType>(), {}, -1) {}

	Icon::Icon(std::unique_ptr<Type> type, Texture t, int16_t c) : type(std::move(type)), texture(t), count(c)
	{
		// 【2026-11-28 图标落位：按 origin.y 条件补偿，不再无条件 shift】
		// 两类资源共存，必须区分（用户 2026-11-28 两次真机反馈后定案）：
		//  A) 装备/消耗/普通道具：WZ icon canvas 实测 origin.y≈29~35
		//     （Character/Coat/01040000=(-2,30)、Item/Consume/0200/02000000=(-3,30)、
		//      服务端 Item.wz/Cash/0506.img.xml origin.y 普遍 29~35）。
		//     DrawArgument 左上角 = 绘制点 - origin ⇒ origin.y≈30 把图标整体上移约一格，
		//     需 shift(0,32) 令 origin.y 30→-2 才落回格内。
		//  B) 部分高版本特殊道具（删除 .nxcache 重建后走兜底/无 icon 节点）：
		//     Texture 无 origin 节点 ⇒ sanitize_origin 返回 (0,0)（Texture.cpp:80）。
		//     若也无条件 shift(0,32)，origin.y 0→-32 ⇒ 图标下移一格画到格子下方
		//     （用户「特殊道具图标偏移到下面」截图现象）。此类不能 shift。
		// 判据：只有 origin.y 明显偏大（≥20，即 A 类）才补偿；小值（含 0，B 类）不动。
		// 技能走 StatefulIcon(SKILL) 独立路径，不受影响。
		if (texture.is_valid() && this->type
			&& (this->type->get_type() == IconType::ITEM || this->type->get_type() == IconType::EQUIP)
			&& texture.get_origin().y() >= 20)
		{
			texture.shift(Point<int16_t>(0, 32));
		}

		// 怪物卡(238) iconRaw 原始尺寸大于 32x32 格子，按实际贴图尺寸等比缩小，
		// 保证绘制落在格内。只缩小不放大：取 sx/sy 较小者保持比例，上限 1.0。
		if (texture.is_valid())
		{
			float sx = static_cast<float>(cell_width) / static_cast<float>(texture.width());
			float sy = static_cast<float>(cell_height) / static_cast<float>(texture.height());
			float s = sx < sy ? sx : sy;
			draw_scale = s < 1.0f ? s : 1.0f;
		}

		showcount = count > -1;
		dragged = false;
	}

	void Icon::draw(Point<int16_t> position) const
	{
		float opacity = dragged ? 0.5f : 1.0f;

		// 卡片/大图（draw_scale<1）等比缩小后，把缩放后的贴图视觉矩形对齐到 32x32 格正中。
		// get_rectangle 中 pos==center==position，故视觉左上角 = position - draw_scale*origin，
		// 视觉尺寸 = draw_scale*(width,height)。反推平移量 delta=(格-视觉尺寸)/2 + draw_scale*origin，
		// 使视觉矩形正好落入以 position 为左上角的格内；origin 取 shift(0,32) 后的当前值，避免重复偏移。
		Point<int16_t> offset(0, 0);
		if (texture.is_valid() && draw_scale < 1.0f)
		{
			Point<int16_t> origin = texture.get_origin();
			offset = Point<int16_t>(
				static_cast<int16_t>((cell_width  - texture.width()  * draw_scale) / 2.0f + draw_scale * origin.x()),
				static_cast<int16_t>((cell_height - texture.height() * draw_scale) / 2.0f + draw_scale * origin.y())
			);
		}
		texture.draw(DrawArgument(position + offset, draw_scale, draw_scale, opacity));

		// 2026-11-29：现金道具右下角叠 CashItem 角标（原生行为）。
		if (cash)
		{
			const Texture& mark = cash_mark_texture();
			if (mark.is_valid())
			{
				const int16_t corner = static_cast<int16_t>(cell_width * draw_scale + 0.5f);
				mark.draw(DrawArgument(position + Point<int16_t>(corner, corner), draw_scale, draw_scale, opacity));
			}
		}

		if (showcount)
		{
			static const Charset countset = Charset(nl::nx::UI["Basic.img"]["ItemNo"], Charset::Alignment::LEFT);
			countset.draw(std::to_string(count), position + Point<int16_t>(0, 20));
		}
	}

	void Icon::dragdraw(Point<int16_t> cursorpos) const
	{
		if (dragged)
			texture.draw(DrawArgument(cursorpos - cursoroffset, draw_scale, draw_scale, 0.5f));
	}

	void Icon::drop_on_stage() const
	{
		type->drop_on_stage();
	}

	void Icon::drop_on_equips(EquipSlot::Id eqslot) const
	{
		type->drop_on_equips(eqslot);
	}

	bool Icon::drop_on_items(InventoryType::Id tab, EquipSlot::Id eqslot, int16_t slot, bool equip) const
	{
		bool remove_icon = type->drop_on_items(tab, eqslot, slot, equip);

		if (remove_icon)
			Sound(Sound::Name::DRAGEND).play();

		return remove_icon;
	}

	void Icon::drop_on_bindings(Point<int16_t> cursorposition, bool remove) const
	{
		type->drop_on_bindings(cursorposition, remove);
	}

	void Icon::start_drag(Point<int16_t> offset)
	{
		cursoroffset = offset;
		dragged = true;

		Sound(Sound::Name::DRAGSTART).play();
	}

	void Icon::set_cell(Point<int16_t> cell_position)
	{
		cell = cell_position;
	}

	Rectangle<int16_t> Icon::rect(Point<int16_t> parent) const
	{
		Point<int16_t> left_top = parent + cell;

		return Rectangle<int16_t>(left_top, left_top + Point<int16_t>(cell_width, cell_height));
	}

	bool Icon::contains(Point<int16_t> parent, Point<int16_t> cursor) const
	{
		return rect(parent).contains(cursor);
	}

	void Icon::draw_at(Point<int16_t> parent) const
	{
		draw(parent + cell);
	}

	void Icon::start_drag_at(Point<int16_t> parent, Point<int16_t> cursor)
	{
		start_drag_at(parent, cell, cursor);
	}

	void Icon::start_drag_at(Point<int16_t> parent, Point<int16_t> cell_position, Point<int16_t> cursor)
	{
		// 抓取偏移 = 光标与「本格左上角」的差 ⇒ 拖起来之后图标跟手，不会在按下瞬间跳一格。
		start_drag(cursor - parent - cell_position);
	}

	void Icon::reset()
	{
		dragged = false;
	}

	void Icon::set_count(int16_t c)
	{
		count = c;

		type->set_count(count);
	}

	Icon::IconType Icon::get_type() const
	{
		return type ? type->get_type() : IconType::NONE;
	}

	int16_t Icon::get_inventory_slot() const
	{
		return type ? type->get_inventory_slot() : 0;
	}

	int32_t Icon::get_item_id() const
	{
		return type ? type->get_item_id() : 0;
	}

	InventoryType::Id Icon::get_inventory_tab() const
	{
		return type ? type->get_inventory_tab() : InventoryType::Id::NONE;
	}

	int32_t Icon::get_skill_id() const
	{
		return type ? type->get_skill_id() : 0;
	}

	bool Icon::get_binding(uint8_t& out_type, int32_t& out_action) const
	{
		return type ? type->get_binding(out_type, out_action) : false;
	}

	int16_t Icon::get_count() const
	{
		return count;
	}

	bool Icon::get_drag() const
	{
		return dragged;
	}
}