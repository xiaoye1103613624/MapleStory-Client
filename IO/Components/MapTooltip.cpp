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
#include "MapTooltip.h"

#include <algorithm>

#include "../../Util/Misc.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/Locale.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	// TODO: Get number of available quests
	MapTooltip::MapTooltip() : parent(Tooltip::Parent::NONE), title(""), description(""), fillwidth(0), fillheight(0)
	{
		// 2026-11-21 方案A：世界地图 tip 每行生命按自身 id 取真实图标
		// （Mob/<id>.img/stand 首帧 / Npc 站姿），不再依赖本端不存在的
		// String/MonsterBook.img/icon（.nx 实测该节点缺失 → 空纹理无图标）。
		// Mob/Npc 分区头图退化为「首行图标」，在 set_worldmap_mapid 里按各行真实 id 填。
		// TODO: Get list of where party members are
		//Party = WorldMap["Party"];
	}

	namespace
	{
		// 取某生命 id 的站姿首帧图标：mob 走 Mob/<id7>.img/stand/0，npc 走 Npc 站姿。
		// 返回空纹理则不画（安全，不崩）。
		static Texture life_stand_icon(int64_t life_id, const std::string& type)
		{
#ifdef USE_NX
			if (type == "m")
			{
				std::string strid = ms::string_format::extend_id(static_cast<int32_t>(life_id), 7);
				nl::node src = ms::entity::node("Mob", strid + ".img")["stand"];
				if (!src)
					return {};
				if (nl::node z = src["0"])
					return Texture(z);
				auto it = src.begin();
				if (it != src.end())
					return Texture(*it);
			}
			else if (type == "n")
			{
				std::string strid = ms::string_format::extend_id(static_cast<int32_t>(life_id), 7);
				// NPC 站姿通常在 Npc/<id>.img/stand（部分版本在默认帧）。
				nl::node src = ms::entity::node("Npc", strid + ".img")["stand"];
				if (src)
				{
					if (nl::node z = src["0"])
						return Texture(z);
					auto it = src.begin();
					if (it != src.end())
						return Texture(*it);
				}
			}
#endif
			return {};
		}

		// 世界地图 tip 每行"行带"高度：图标按此高缩放，文字墨迹也在行带内垂直居中，
		// 二者共享同一条水平中心线（用户 2026-11-22 21:36 反馈"图标没和名称对齐"）。
		static constexpr int16_t LIFE_ROW_H = 24;
		static constexpr int16_t LIFE_ICON_W = 24;   // 图标绘制槽宽（居中用）
		static constexpr int16_t LIFE_ICON_X = 2;    // 图标槽相对行起点 x
		static constexpr int16_t LIFE_TEXT_X = 28;   // 文字左边缘（图标槽右侧留 2px）

		// 把图标缩放到不超过 (w,h)，并让"可见框左上角"精确落在 slot_tl。
		// DrawArgument(pos,scale,scale) 以 pos 为 center，可见框左上 = pos - origin*scale，
		// 故 pos = slot_tl + origin*scale（补偿 origin，避免站姿帧 origin 非0导致偏移）。
		static void draw_life_icon(const Texture& icon, Point<int16_t> slot_tl)
		{
			if (!icon.is_valid())
				return;

			int16_t iw = icon.width();
			int16_t ih = icon.height();
			float scale = 1.0f;
			int16_t max_dim = iw > ih ? iw : ih;
			if (max_dim > LIFE_ROW_H && max_dim > 0)
				scale = static_cast<float>(LIFE_ROW_H) / static_cast<float>(max_dim);

			Point<int16_t> o = icon.get_origin();
			Point<int16_t> pos(
				static_cast<int16_t>(slot_tl.x() + o.x() * scale),
				static_cast<int16_t>(slot_tl.y() + o.y() * scale));
			icon.draw(DrawArgument(pos, scale, scale));
		}
	}

	void MapTooltip::draw(Point<int16_t> position) const
	{
		if (title_label.empty())
			return;

		int16_t max_width = Constants::Constants::get().get_viewwidth();
		int16_t max_height = Constants::Constants::get().get_viewheight();

		// 底板宽按 Parent 区分：minimap = 对称 padding（fillwidth + 2*MINIMAP_PAD_X），
		// worldmap = 既有 fillwidth + 24（draw_worldmap 的底板余量）。回拉余量 20 = tip_offset.x。
		int16_t box_w = (parent == Tooltip::Parent::MINIMAP)
			? fillwidth + MINIMAP_PAD_X * 2
			: fillwidth + 24;
		int16_t cur_width = position.x() + box_w + 20;
		int16_t cur_height = position.y() + fillheight + 24;
		int16_t adj_x = cur_width - max_width;
		int16_t adj_y = cur_height - max_height;

		if (adj_x > 0)
			position.shift_x(adj_x * -1);

		if (adj_y > 0)
			position.shift_y(adj_y * -1);

		// Shift everything so the cursor is in the top left corner
		position.shift(Point<int16_t>(20, -3));

		switch (parent)
		{
			case Tooltip::Parent::WORLDMAP:
				draw_worldmap(position);
				break;
			case Tooltip::Parent::MINIMAP:
				draw_minimap(position);
				break;
			default:
				break;
		}
	}

	void MapTooltip::set_title(Tooltip::Parent p, std::string t, bool bolded)
	{
		if (parent == p && title == t)
			return;

		parent = p;
		title = t;

		if (title.empty())
			return;

		switch (parent)
		{
			case Tooltip::Parent::WORLDMAP:
				set_worldmap_title(bolded);
				break;
			case Tooltip::Parent::MINIMAP:
				set_minimap_title(bolded);
				break;
			default:
				break;
		}
	}

	void MapTooltip::set_desc(std::string d)
	{
		if (description == d)
			return;

		description = d;

		if (description.empty())
			return;

		switch (parent)
		{
			case Tooltip::Parent::WORLDMAP:
				set_worldmap_desc();
				break;
			case Tooltip::Parent::MINIMAP:
				set_minimap_desc();
				break;
			default:
				break;
		}
	}

	void MapTooltip::set_mapid(int32_t mapid, bool portal)
	{
		// 世界地图悬停无关联点位传 mapid=0：不加载地图、不填生命行，直接返回。
		if (mapid <= 0)
			return;
		std::unordered_map<int64_t, std::pair<std::string, std::string>> life = NxHelper::Map::get_life_on_map(mapid);

		switch (parent)
		{
			case Tooltip::Parent::WORLDMAP:
				set_worldmap_mapid(life, portal, mapid);
				break;
			case Tooltip::Parent::MINIMAP:
				set_minimap_mapid(life, portal);
				break;
			default:
				break;
		}
	}

	void MapTooltip::reset()
	{
		parent = Tooltip::Parent::NONE;

		title = "";
		title_label.change_text("");

		description = "";
		desc_label.change_text("");

		for (uint8_t i = 0; i < MAX_LIFE; i++)
		{
			mob_labels[i].change_text("");
			npc_labels[i].change_text("");
			player_labels[i].change_text("");
			mob_icon_stand[i] = Texture{};
			npc_icon_stand[i] = Texture{};
		}
		Mob = Texture{};
		Npc = Texture{};
		mob_count_header.change_text("");
		npc_count_header.change_text("");
		player_header.change_text("");

		fillwidth = 0;
		fillheight = 0;
	}

	void MapTooltip::draw_worldmap(Point<int16_t> position) const
	{
		int16_t width = fillwidth - 8;
		int16_t halfwidth = width / 2;

		// 框体中心对齐标题中心 (fillwidth/2 + 10)；Q1：程序描边，见 TextTooltip.h TooltipBackdrop
		// 2026-11-16 m01309：用户反馈覆盖不全——四边各再加 2px 余量，含分隔线与生活标签。
	backdrop.draw(position + Point<int16_t>(0, -2), fillwidth + 24, fillheight + 28);

		position.shift(Point<int16_t>(9, 4));

		title_label.draw(position + Point<int16_t>(halfwidth + 5, 0));

		if (!desc_label.empty())
		{
			position.shift_y(title_label.height() + 5);

			desc_label.draw(position + Point<int16_t>(-1, 0));
			position.shift_y(desc_label.height());
		}
		else
		{
			position.shift_y(title_label.height() - 2);
		}

		for (uint8_t i = 0; i < MAX_LIFE; i++)
		{
			Text mob = mob_labels[i];

			if (!mob.empty())
			{
				if (i == 0) {
					separator.draw(position + SEPARATOR_ADJ);
					position.shift_y(10);

					if (!mob_count_header.empty())
					{
						mob_count_header.draw(position + LIFE_LABEL_ADJ);
						position.shift_y(mob_count_header.height() + 1);
					}
				}

				// 统一行带：图标槽(LIFE_ROW_H 高)与文字墨迹都在行带内垂直居中，
				// 二者中心落在同一条水平线（用户 21:36 反馈对齐问题）。
				{
					const Point<int16_t> row_tl = position;
					const Texture& ic = mob_icon_stand[i];
					const int16_t max_dim = ic.is_valid() ? (ic.width() > ic.height() ? ic.width() : ic.height()) : 0;
					const float s = (max_dim > LIFE_ROW_H && max_dim > 0)
						? static_cast<float>(LIFE_ROW_H) / static_cast<float>(max_dim) : 1.0f;
					const int16_t vis_h = ic.is_valid() ? static_cast<int16_t>(ic.height() * s) : 0;
					draw_life_icon(ic, row_tl + Point<int16_t>(LIFE_ICON_X, (LIFE_ROW_H - vis_h) / 2));
					// 文字墨迹居中：把墨迹顶放到行带中 (LIFE_ROW_H - 字高)/2 处。
					const int16_t ink_y = row_tl.y() + (LIFE_ROW_H - mob.height()) / 2;
					mob.draw(Point<int16_t>(row_tl.x() + LIFE_TEXT_X, mob.y_for_ink_top(ink_y)));
				}
				position.shift_y(LIFE_ROW_H + 1);
			}
		}

		if (!mob_labels->empty() && !npc_labels->empty())
			position.shift_y(-2);

		for (uint8_t i = 0; i < MAX_LIFE; i++)
		{
			Text npc = npc_labels[i];

			if (!npc.empty())
			{
				if (i == 0) {
					separator.draw(position + SEPARATOR_ADJ);
					position.shift_y(10);

					if (!npc_count_header.empty())
					{
						npc_count_header.draw(position + LIFE_LABEL_ADJ);
						position.shift_y(npc_count_header.height() + 1);
					}
				}

				// 统一行带：图标槽与文字墨迹共享水平中心线（同 mob 分支）。
				{
					const Point<int16_t> row_tl = position;
					const Texture& ic = npc_icon_stand[i];
					const int16_t max_dim = ic.is_valid() ? (ic.width() > ic.height() ? ic.width() : ic.height()) : 0;
					const float s = (max_dim > LIFE_ROW_H && max_dim > 0)
						? static_cast<float>(LIFE_ROW_H) / static_cast<float>(max_dim) : 1.0f;
					const int16_t vis_h = ic.is_valid() ? static_cast<int16_t>(ic.height() * s) : 0;
					draw_life_icon(ic, row_tl + Point<int16_t>(LIFE_ICON_X, (LIFE_ROW_H - vis_h) / 2));
					const int16_t ink_y = row_tl.y() + (LIFE_ROW_H - npc.height()) / 2;
					npc.draw(Point<int16_t>(row_tl.x() + LIFE_TEXT_X, npc.y_for_ink_top(ink_y)));
				}
				position.shift_y(LIFE_ROW_H + 1);
			}
		}

		// 在线玩家分区（s9 WORLD_MAP_PLAYERS）：与怪物/NPC 三分区呈现。
		if (!player_header.empty())
		{
			separator.draw(position + SEPARATOR_ADJ);
			position.shift_y(10);

			player_header.draw(position + LIFE_LABEL_ADJ);
			position.shift_y(player_header.height() + 2);

			for (uint8_t i = 0; i < MAX_LIFE; i++)
			{
				Text row = player_labels[i];
				if (!row.empty())
				{
					row.draw(position + LIFE_LABEL_ADJ);
					position.shift_y(row.height() + 1);
				}
			}
		}
	}

	void MapTooltip::draw_minimap(Point<int16_t> position) const
	{
		// MinMS 重写版布局（E:\project\MinMS\src\client\IO\Components\MapTooltip.cpp:60-135）：
		// 对称 padding——所有行文字都已限宽，box_w = fillwidth + 2*PAD_X 恰好包住内容，
		// 标题/描述/生命行统一以 PAD_X + fillwidth/2 为中心，消除旧版
		// 「宽度裁剪 -12/-8 + halfwidth+5/+7 偏移」导致的左右不等宽与文字溢出。
		// 包内无 UIToolTip.img/Item/Frame2 九宫格（orange-wz 实测），底板沿用程序描边 backdrop；
		// 包内亦无 WorldMap/Mob/Npc 图标，生命行不再为其预留 16px 缩进（原版另一处不对称源）。
		constexpr int16_t PAD_X = MINIMAP_PAD_X;
		constexpr int16_t PAD_Y = MINIMAP_PAD_Y;

		const int16_t box_w = fillwidth + PAD_X * 2;
		const int16_t box_h = fillheight + PAD_Y * 2;

		// MinMS：小地图标记就在光标旁，tooltip 向左下拉贴近标记、不盖光标。
		position.shift(Point<int16_t>(-55, 12));

		backdrop.draw(position + Point<int16_t>(0, -4), box_w, box_h);

		Point<int16_t> cursor = position + Point<int16_t>(PAD_X + fillwidth / 2, PAD_Y - 4);

		title_label.draw(cursor);
		cursor.shift_y(title_label.height() + 2);

		if (!desc_label.empty())
		{
			separator.draw(position + Point<int16_t>(PAD_X, cursor.y() - position.y()));
			cursor.shift_y(6);

			desc_label.draw(cursor);
			cursor.shift_y(desc_label.height() + 2);
		}

		bool mob_drawn = false;
		for (uint8_t i = 0; i < MAX_LIFE; i++)
		{
			Text mob = mob_labels[i];

			if (mob.empty())
				continue;

			if (!mob_drawn)
			{
				separator.draw(position + Point<int16_t>(PAD_X, cursor.y() - position.y()));
				cursor.shift_y(6);
				mob_drawn = true;
			}

			mob.draw(cursor);
			cursor.shift_y(mob.height() + 1);
		}

		bool npc_drawn = false;
		for (uint8_t i = 0; i < MAX_LIFE; i++)
		{
			Text npc = npc_labels[i];

			if (npc.empty())
				continue;

			if (!npc_drawn)
			{
				separator.draw(position + Point<int16_t>(PAD_X, cursor.y() - position.y()));
				cursor.shift_y(6);
				npc_drawn = true;
			}

			npc.draw(cursor);
			cursor.shift_y(npc.height() + 1);
		}
	}

	void MapTooltip::rebuild_minimap_layout()
	{
		// draw_minimap 行累计的镜像：fillwidth = 最宽行、fillheight = 全部行高与行距之和，
		// 供对称底板 box_w/box_h 精确包住内容（替代旧 set_minimap_* 里各自为政的散装累计）。
		fillwidth = title_label.width();
		fillheight = title_label.height() + 2;

		if (!desc_label.empty())
		{
			fillwidth = std::max(fillwidth, desc_label.width());
			fillheight += 8 + desc_label.height();
		}

		bool mob_any = false;
		bool npc_any = false;
		int16_t life_width = 0;

		for (uint8_t i = 0; i < MAX_LIFE; i++)
		{
			if (!mob_labels[i].empty())
			{
				mob_any = true;
				life_width = std::max(life_width, mob_labels[i].width());
				fillheight += mob_labels[i].height() + 1;
			}
		}

		if (mob_any)
			fillheight += 6;

		for (uint8_t i = 0; i < MAX_LIFE; i++)
		{
			if (!npc_labels[i].empty())
			{
				npc_any = true;
				life_width = std::max(life_width, npc_labels[i].width());
				fillheight += npc_labels[i].height() + 1;
			}
		}

		if (npc_any)
			fillheight += 6;

		fillwidth = std::max(fillwidth, life_width);

		separator = ColorLine(fillwidth, Color::Name::WHITE, 0.40f, false);
	}

	void MapTooltip::set_worldmap_title(bool bolded)
	{
		fillwidth = 206;
		title_label = Text(bolded ? Text::Font::A12B : Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, title);

		int16_t width = title_label.width();
		int16_t height = title_label.height();

		if (width > fillwidth)
			fillwidth = width;

		separator = ColorLine(fillwidth, Color::Name::WHITE, 0.40f, false);

		if (height > fillheight)
			fillheight = height;
	}

	void MapTooltip::set_minimap_title(bool bolded)
	{
		// 原生通用 tip 规范：名称用 A12B（加粗），与 set_worldmap_title /
		// EquipTooltip 的名称口径一致；desc 仍 A12M。旧实现忽略 bolded 恒用 A12M。
		title_label = Text(bolded ? Text::Font::A12B : Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, title);

		rebuild_minimap_layout();
	}

	void MapTooltip::set_worldmap_desc()
	{
		desc_label = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::WHITE, description, fillwidth);

		int16_t width = desc_label.width();
		int16_t height = desc_label.height();

		if (width > fillwidth)
			fillwidth = width;

		separator = ColorLine(fillwidth, Color::Name::WHITE, 0.40f, false);

		if (height > fillheight)
			fillheight = height;
	}

	void MapTooltip::set_minimap_desc()
	{
		// MinMS：minimap desc 限宽 100 由 Text 自动换行，防长描述横向溢出（MinMS :168-169）。
		desc_label = Text(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::WHITE, description, 100);

		rebuild_minimap_layout();
	}

	void MapTooltip::set_worldmap_mapid(std::unordered_map<int64_t, std::pair<std::string, std::string>> life, bool, int32_t mapid)
	{
		int32_t m = 0;
		int32_t n = 0;
		bool desc_empty = desc_label.empty();
		// 2026-11-30 参考端：同 id 怪物聚合数量 ×N。
		const auto life_counts = mapid > 0 ? NxHelper::Map::get_life_counts_on_map(mapid)
		                                   : std::unordered_map<int64_t, int32_t>{};

		if (!desc_empty)
			fillheight += title_label.height() + 7;

		for (auto& l : life)
		{
			auto& life_object = l.second;

			if (life_object.first == "m" && m < MAX_LIFE)
			{
				// 2026-11-30 参考端：[Lv. N] 名字 (×count)。life_object.second 现为「名字(Lv. N)」，
				// 这里重排为参考格式并追加同屏数量。
				std::string mob_text = life_object.second;
				const auto cit = life_counts.find(l.first);
				const int32_t cnt = (cit != life_counts.end()) ? cit->second : 1;
				if (cnt > 1)
					mob_text += " (\xD7" + std::to_string(cnt) + ")"; // × UTF-8
				mob_labels[m] = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::CHARTREUSE, mob_text);
				mob_icon_stand[m] = life_stand_icon(l.first, "m");
				if (m == 0)
					Mob = mob_icon_stand[m]; // 分区头图 = 首行真实图标
				fillheight += LIFE_ROW_H + 1; // 与 draw_worldmap 统一行带一致

				m++;
			}
			else if (life_object.first == "n" && n < MAX_LIFE)
			{
				npc_labels[n] = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::MALIBU, life_object.second);
				npc_icon_stand[n] = life_stand_icon(l.first, "n");
				if (n == 0)
					Npc = npc_icon_stand[n];

				if (m > 0 && n == 0)
					fillheight += 8;

				fillheight += LIFE_ROW_H + 1; // 与 draw_worldmap 统一行带一致

				n++;
			}
		}

		// 数量统计头（世界地图 tip）：与参考包 BuildCountHeader 同语义，怪物/NPC 各一行 "Monsters (N):"。
		if (m > 0)
		{
			mob_count_header.change_text(Locale::format("worldmap.monsters.count", std::to_string(m)));
			fillheight += mob_count_header.height() + 1;
		}
		if (n > 0)
		{
			npc_count_header.change_text(Locale::format("worldmap.npcs.count", std::to_string(n)));
			fillheight += npc_count_header.height() + 1;
		}

		fillheight -= 3;

		if (desc_empty && m == 0 && n == 0)
			fillheight -= 8;
	}

	void MapTooltip::set_players(const std::vector<MapTooltipPlayer>& players)
	{
		// 玩家分区追加在 set_mapid 之后：仅 WORLDMAP  displaying 时有效。
		if (parent != Tooltip::Parent::WORLDMAP || players.empty())
			return;

		player_header = Text(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::EMPEROR,
			Locale::format("worldmap.players.online", std::to_string(players.size())));
		fillwidth = std::max(fillwidth, static_cast<int16_t>(player_header.width()));
		fillheight += 10 + player_header.height() + 2;

		uint8_t shown = 0;
		for (const auto& p : players)
		{
			if (shown >= MAX_LIFE)
				break;

			std::string line = "[Lv." + std::to_string(p.level) + "] " + p.name
				+ " (Ch." + std::to_string(p.channel) + ")";
			player_labels[shown] = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, line);
			fillwidth = std::max(fillwidth, static_cast<int16_t>(player_labels[shown].width()));
			fillheight += player_labels[shown].height() + 1;
			shown++;
		}
	}

	void MapTooltip::set_minimap_mapid(std::unordered_map<int64_t, std::pair<std::string, std::string>> life, bool portal)
	{
		// portal 仅区分调用方语义（世界地图 / 传送门悬停），布局统一由 rebuild 处理。
		(void)portal;

		int32_t m = 0;
		int32_t n = 0;

		for (auto& l : life)
		{
			auto& life_object = l.second;

			if (life_object.first == "m" && m < MAX_LIFE)
			{
				// MinMS：生命行 CENTER 对齐 + 限宽 220 换行（MinMS :199）；行宽不再
				// 预留包内不存在的 Mob/Npc 图标（旧 +width+8 是溢出帮凶之一）。
				mob_labels[m] = Text(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::CHARTREUSE, life_object.second, 220);

				m++;
			}
			else if (life_object.first == "n" && n < MAX_LIFE)
			{
				npc_labels[n] = Text(Text::Font::A12M, Text::Alignment::CENTER, Color::Name::MALIBU, life_object.second, 220);

				n++;
			}
		}

		rebuild_minimap_layout();
	}
}