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
#include "SkillTooltip.h"

#include "../../Data/SkillData.h"
#include "../../Util/Locale.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	SkillTooltip::SkillTooltip()
	{
		skill_id = 0;

#ifdef USE_NX
		// 原生技能图标画在 UIWindow.img/IconBase 32x32 灰底板上
		// （正确端《技能悬浮提示信息.png》：图标位于 tip 左上、标题在其右侧）。
		nl::node ib = nl::nx::UI["UIWindow.img"]["IconBase"]["0"];
		if (ib)
			iconbase = Texture(ib);
#endif
	}

	void SkillTooltip::set_skill(int32_t id, int32_t level, int32_t mlevel, int64_t expiration)
	{
		if (skill_id == id)
			return;

		skill_id = id;

		if (skill_id == 0)
			return;

		const SkillData& data = SkillData::get(id);

		int32_t masterlevel;

		if (mlevel > 0)
			masterlevel = mlevel;
		else
			masterlevel = data.get_masterlevel();

		std::string descstr = data.get_desc();

		// 本地化 desc 已自带「[最高等级：N]」时不再注入英文 "[Master Level: N]"，
		// 旧逻辑 find("Master Level") 落空 → else 分支插一行英文，与中文标签叠成两行，
		// 正是实机「[Master Level: 20] + [最高等级: 20]」重复、行距松散的根因。
		const bool has_local_level_tag = descstr.find("\xe6\x9c\x80\xe9\xab\x98\xe7\xad\x89\xe7\xba\xa7") != std::string::npos;

		if (masterlevel > 0 && !has_local_level_tag)
		{
			// 2026-11-29：标签走 locale（en-US=[Master Level: {}] / zh-CN=[最高等级: {}]），
			// 下面 desc 内已有的英文 "[Master Level: N]" 替换逻辑保持按原数据匹配。
			const std::string mltag = "Master Level";
			const std::string mlstr = std::to_string(masterlevel);
			size_t mlstart = descstr.find(mltag);
			size_t mlpos = descstr.find(':', mlstart) + 2;
			size_t mlend = descstr.find("]", mlstart);

			if (mlpos < mlend && mlend != std::string::npos)
			{
				size_t mlsize = mlend - mlpos;
				descstr.erase(mlpos, mlsize);
				descstr.insert(mlpos, mlstr);

				// Fixing errors in the files...
				if (mlstart == 0)
				{
					descstr.insert(0, "[");
					mlend++;
				}

				size_t linebreak = descstr.find("]\\n", mlstart);

				if (linebreak != mlend)
					descstr.insert(mlend + 1, "\\n");
			}
			else
			{
				// 无内嵌标签时整行用 locale 生成（中文走 [最高等级: N]）。
				descstr.insert(0, Locale::format("skilltooltip.master", mlstr) + "\\n");
			}
		}

		const std::string exptag = "#cAvailable until";

		if (expiration > 0)
		{
			// TODO: Blank
		}
		else
		{
			size_t expstart = descstr.find(exptag);
			size_t expend = descstr.find('#', expstart + 1);

			if (expstart < expend && expend != std::string::npos)
			{
				size_t expsize = expend - expstart + 1;
				descstr.erase(expstart, expsize);
			}
		}

		std::string levelstr;
		bool current = level > 0;
		bool next = level < masterlevel;

		// 2026-11-29：等级标签走 locale，随 en-US/zh-CN 切换（原硬编码英文）。
		if (current)
			levelstr += Locale::format("skilltooltip.current", std::to_string(level)) + "\\n" + data.get_level_desc(level);

		if (current && next)
			levelstr += "\\n";

		if (next)
			levelstr += Locale::format("skilltooltip.next", std::to_string(level + 1)) + "\\n" + data.get_level_desc(level + 1);

		width = 292;
		icon = data.get_icon(SkillData::Icon::NORMAL);
		name = Text(Text::Font::A14B, Text::Alignment::CENTER, Color::Name::WHITE, data.get_name(), width);
		desc = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::WHITE, descstr, 196);
		leveldesc = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::WHITE, levelstr, 265);

		int16_t desc_height = desc.height() + 16; // 2026-12-01 对齐 MinMS level_offset=max(desc,92)+16

		icon_offset = name.height();
		level_offset = std::max<int16_t>(desc_height, 92); // 2026-12-01 对齐 MinMS
		height = icon_offset + level_offset + leveldesc.height() + 16; // 2026-12-01 底部留白（原生+16/+20）

		int16_t icon_width = (icon.get_dimensions().x() * 2) + 4;

		// 分隔线：框体 backdrop 横向是 [-6, width+24]；旧 line 是 width+16 却从 x=22
		// 起画，右端 22+308=330 越出 316 的框右沿 14px，且整条偏右 —— 实机「有点偏移」。
		// 改成几乎满框：x=-2 起、宽 width+20，左右各留 4/6px。
		line = ColorLine(width + 20, Color::Name::WHITE, 1.0f, false);
		box = ColorBox(icon_width, icon_width, Color::Name::WHITE, 0.65f);
	}

	void SkillTooltip::draw(Point<int16_t> pos) const
	{
		if (skill_id == 0)
			return;

		int16_t max_width = Constants::Constants::get().get_viewwidth();
		int16_t max_height = Constants::Constants::get().get_viewheight();
		int16_t cur_width = pos.x() + width + 45;
		int16_t cur_height = pos.y() + height + 35;

		int16_t adj_x = cur_width - max_width;
		int16_t adj_y = cur_height - max_height;

		if (adj_x > 0)
			pos.shift_x(adj_x * -1);

		if (adj_y > 0)
			pos.shift_y(adj_y * -1);

		// 2026-11-29：上下留白对称。旧值顶 -6/底 +14（-6+20）不对称，且
		// leveldesc 还额外 +11 泄漏到 height 之外 → 文字贴底。统一顶底各 12px
		// （口径同 EquipTooltip.cpp:284 TOOLTIP_VPAD=12）。
		constexpr int16_t TIP_VPAD = 12;
		backdrop.draw(pos + Point<int16_t>(-6, -TIP_VPAD), width + 30, height + 2 * TIP_VPAD);
		// 2026-11-29：标题水平居中。name 是 CENTER 对齐（:132），锚点即中心线；
		// 旧 x=102 是左对齐时代的正文列起点（commit 47fd9045 改 CENTER 未同步）。
		// 框体水平范围 [-6, width+30-6]=[-6,316]，中心 = (width+30)/2-6 = 155。
		constexpr int16_t TITLE_CENTER_X = 155;
		name.draw(pos + Point<int16_t>(TITLE_CENTER_X, 3));

		pos.shift_y(icon_offset);

		if (iconbase.is_valid())
			iconbase.draw(DrawArgument(pos + Point<int16_t>(26, 23), 2.0f, 2.0f));
		else
			box.draw(DrawArgument(pos + Point<int16_t>(26, 21)));

		icon.draw(DrawArgument(pos + Point<int16_t>(28, 25), 2.0f, 2.0f));
		desc.draw(pos + Point<int16_t>(102, 15));

		pos.shift_y(level_offset);

		line.draw(pos + Point<int16_t>(-2, 4)); // 2026-12-01：白线上移（原y10）
		// 去掉原 +11：那会让最后一行文字溢出 height、贴住背板底边。
		leveldesc.draw(pos + Point<int16_t>(25, 12)); // 2026-12-01：等级文字移到白线下（原y0在白线上方，倒置）
	}
}