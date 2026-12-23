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
#include "UIMiniMap.h"

#include "UICharInfo.h"
#include "UIMiscShells.h"
#include "UISoftKey.h"
#include "UIWorldMap.h"

#include "../UI.h"
#include "../KeyAction.h"   // M 键循环：KeyAction::Id::MINIMAP 由 UIStateGame 转发进来
#include "../../Net/Packets/MessagingPackets.h"   // r766: MiniMap S/T 取 WorldMap 选中 mapid 传送

#include "../Components/AreaButton.h"
#include "../Components/MapleButton.h"

#include "../../Character/Char.h"
#include "../../Gameplay/MapleMap/MapObject.h"
#include "../../Gameplay/MapleMap/Npc.h"
#include "../../Gameplay/Stage.h"
#include "../../Net/Packets/GameplayPackets.h"
#include "../../Net/Packets/NpcInteractionPackets.h"
#include "../../Net/Packets/PlayerInteractionPackets.h"
#include "../../Util/HudLayout.h"
#include "../../Util/Misc.h"
#include "../../Util/UiAssetResolve.h"
#include "../../Util/UiTheme.h"
#include "../../Configuration.h"
#include "../../Constants.h"
#include "../../Graphics/Geometry.h"
#include "../../Graphics/Text.h"

#include <algorithm>
#include <cmath>
#include <utility>   // std::move（npc 签名缓存）

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	UIMiniMap::UIMiniMap(const CharStats& stats) : UIDragElement<PosMINIMAP>(Point<int16_t>(128, 20)), stats(stats)
	{
		set_layout_policy(LayoutPolicy::SavedPosClamped);

		big_map = true;
		has_map = false;
		listNpc_enabled = false;
		listNpc_dimensions = Point<int16_t>(150, 170);
		listNpc_offset = 0;
		selected = -1;
		bt_theme_width = 25;
		bt_theme_x = 0;

		type = Setting<MiniMapType>::get().load();
		user_type = type;
		simpleMode = Setting<MiniMapSimpleMode>::get().load();

		nl::node UIWindow2 = nl::nx::UI["UIWindow2.img"];

		if (!UIWindow2)
			UIWindow2 = nl::nx::UI["UIWindow.img"];

		std::string node = simpleMode ? "MiniMapSimpleMode" : "MiniMap";
		MiniMap = UiAssetResolve::window(node.c_str());

		if (!MiniMap && simpleMode)
			MiniMap = UiAssetResolve::window("MiniMap");

		listNpc = UiAssetResolve::window("MiniMap")["ListNpc"];
		MapHelper = nl::nx::Map["MapHelper.img"];

		if (!UiAssetResolve::usable(MiniMap))
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			return;
		}

		if (MiniMap)
		{
			// 「大地图」钮（36x12 橙底白字）来自本包 UIWindow.img/MiniMap/BtMap，
			// 语义是打开世界地图（见 evidence/w11-map/minimap-band.md §4）。
			nl::node btmap = MiniMap["BtMap"];

			if (UiAssetResolve::usable(btmap))
				buttons[Buttons::BT_MAP] = std::make_unique<MapleButton>(btmap, Point<int16_t>(0, 0));
			else
				UiAssetResolve::diag_once("minimap btmap", "UIWindow.img/MiniMap/BtMap missing");

			// 逐级缩放钮用全包现成真件：Basic.img/BtMin（蓝 −）与 BtMax（灰 +），
			// 12x12、normal/pressed/mouseOver/disabled 四态齐全，聊天栏已按同一
			// 口径绑定（UIChatBar.cpp:183-184）；逐像素比对见
			// evidence/w4-chatbar/coords.md:18。MiniMap 子树下没有这两颗钮，但
			// 它们本就不是 MiniMap 专属资源，而是全包共用的通用缩放按钮。
			nl::node basic = nl::nx::UI["Basic.img"];

			if (UiAssetResolve::usable(basic["BtMin"]))
				buttons[Buttons::BT_MIN] = std::make_unique<MapleButton>(basic["BtMin"], Point<int16_t>(0, 0));
			else
				UiAssetResolve::diag_once("minimap btmin", "Basic.img/BtMin missing");

			if (UiAssetResolve::usable(basic["BtMax"]))
				buttons[Buttons::BT_MAX] = std::make_unique<MapleButton>(basic["BtMax"], Point<int16_t>(0, 0));
			else
				UiAssetResolve::diag_once("minimap btmax", "Basic.img/BtMax missing");

			// 2026-12-08: 移除主题切换按钮（只保留083单主题，主题锁死见UiTheme::resolve）。

			// NPC 列表钮：Heaven/原生 MiniMap/BtNpc。live xy UIWindow.img/MiniMap
			// 仅有 title/MinMap/MaxMap/Min/BtMap（orange-wz 2026-11-20），无 BtNpc/
			// ListNpc → 列表不可开；有件时再接线，避免「有 NPC 却无钮」。
			nl::node btnpc = MiniMap["BtNpc"];
			if (UiAssetResolve::usable(btnpc))
				buttons[Buttons::BT_NPC] = std::make_unique<MapleButton>(btnpc, Point<int16_t>(0, 0));
			else if (UiAssetResolve::usable(listNpc))
			{
				// 有 ListNpc 九切片但缺 BtNpc：热区兜底，与 Theme AreaButton 同口径。
				buttons[Buttons::BT_NPC] = std::make_unique<AreaButton>(
					Point<int16_t>(0, 0), Point<int16_t>(24, 12));
				UiAssetResolve::diag_once("minimap btnpc", "MiniMap/BtNpc missing, AreaButton fallback");
			}
			else
				UiAssetResolve::diag_once("minimap listnpc",
					"MiniMap/ListNpc+BtNpc missing — NPC list blocked (need asset import)");
		}

		region_text = OutlinedText(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::WHITE, Color::Name::BLACK);
		town_text = OutlinedText(Text::Font::A12B, Text::Alignment::LEFT, Color::Name::WHITE, Color::Name::BLACK);
		combined_text = Text(Text::Font::A12M, Text::Alignment::LEFT, Color::Name::BLACK);

		if (Setting<MiniMapDefaultHelpers>::get().load() && UIWindow2["MiniMapSimpleMode"]["DefaultHelper"])
			marker = UIWindow2["MiniMapSimpleMode"]["DefaultHelper"];
		else
			marker = MapHelper["minimap"];

		player_marker = Animation(marker["user"]);
		selected_marker = Animation(MiniMap["iconNpc"]);
	}

	void UIMiniMap::draw(float inter) const
	{
		if (type == Type::MIN)
		{
			for (Sprite sprite : min_sprites)
				sprite.draw(position, inter);

			combined_text.draw(position + Point<int16_t>(7, -3));
		}
		else if (type == Type::NORMAL)
		{
			for (Sprite sprite : normal_sprites)
				sprite.draw(position, inter);

			// 内容区深蓝灰实底：MinMap/c 中心切片是 47% 半透明白（orange-wz 实测
			// RGBA=(254,254,254,0x77)），miniMap canvas 近半像素 alpha=0，不垫实底
			// 会把游戏场景透进来、与区域颜色混在一起。原生参考帧（refcrops/minimap.png
			// 逐行扫描 + 用户原生截图）内容区天幕是独立深蓝灰，实测 (38,68,91) 同族。
			// 画序：九切片 -> 底衬 -> canvas -> 文字/标记。
			// 守卫：has_map=false 退化分支 dims=(128,23) 推不出正文区，跳过。
			// 43 = n_top(29) + n_bot(14)，与 update_canvas 的展开框常量一致。
			if (normal_dimensions.x() > 12 && normal_dimensions.y() > 43)
			{
				ColorBox(normal_dimensions.x() - 12, normal_dimensions.y() - 43,
					Color(0x26445BFFu), 0.5f).draw(DrawArgument(position + Point<int16_t>(6, 29)));

				if (has_map)
				{
					const Point<int16_t> md = map_sprite.get_dimensions();
					const int16_t vw = map_view_w > 0 ? map_view_w : static_cast<int16_t>(normal_dimensions.x() - 12);
					const int16_t vh = map_view_h > 0 ? map_view_h : static_cast<int16_t>(normal_dimensions.y() - 43);
					const int16_t sx = std::clamp<int16_t>(map_scr_x, 0, std::max<int16_t>(0, static_cast<int16_t>(md.x() - vw)));
					const int16_t sy = std::clamp<int16_t>(map_scr_y, 0, std::max<int16_t>(0, static_cast<int16_t>(md.y() - vh)));
					const int16_t crop_r = static_cast<int16_t>(std::max(0, md.x() - sx - vw));
					const int16_t crop_b = static_cast<int16_t>(std::max(0, md.y() - sy - vh));
					// 先把画布原点挪到 -scr，再 crop 左右上下，使可见区左上角落在 map_draw_origin。
					map_sprite.draw(
						DrawArgument(position + Point<int16_t>(
							static_cast<int16_t>(map_draw_origin_x - sx),
							static_cast<int16_t>(map_draw_origin_y - sy))),
						Range<int16_t>(sy, crop_b),
						Range<int16_t>(sx, crop_r));
				}
			}

			// 29px 顶带里「小地图」是 MinMap/nw 烤死的艺术字（60x29 装饰帽），只占到 local y≈20；
			// 参考帧 native-refs-r14/d15f70a2 显示它下面还有一行街道名「彩虹岛」，
			// 墨迹在 local x14..47 / y25..32，画布从 y28 起 —— 两行不重叠。
			// 用的是描边字（白字黑廓），压到浅色底带上依然可读。
			town_text.draw(position + Point<int16_t>(8, 18));

			if (has_map)
			{
				Animation portal_marker = Animation(marker["portal"]);
				const Point<int16_t> scr(map_scr_x, map_scr_y);

				for (auto& sprite : static_marker_info)
				{
					// 192：视口外传送门标记不画，避免溢出小地图窗体。
					if (!canvas_pos_in_view(std::get<2>(sprite)))
						continue;
					portal_marker.draw(position + std::get<1>(sprite) - scr, inter);
				}

				draw_movable_markers(position, inter);

				if (listNpc_enabled)
					draw_npclist(normal_dimensions, inter);
			}
		}
		else
		{
			for (Sprite sprite : max_sprites)
				sprite.draw(position, inter);

			// 同 NORMAL：MaxMap/c 也是 47% 半透明白，内容区垫深蓝灰实底后再画 canvas
			//（canvas y 叠加 MAX_ADJ=43 落到 72px 顶带之下，与原 sprites 内位置逐像素等价）。
			// 87 = m_top(72) + m_bot(15)，与 update_canvas 的城镇框常量一致。
			if (max_dimensions.x() > 12 && max_dimensions.y() > 87)
			{
				ColorBox(max_dimensions.x() - 12, max_dimensions.y() - 87,
					Color(0x26445BFFu), 0.5f).draw(DrawArgument(position + Point<int16_t>(6, 72)));

				if (has_map)
				{
					const Point<int16_t> md = map_sprite.get_dimensions();
					const int16_t vw = map_view_w > 0 ? map_view_w : static_cast<int16_t>(max_dimensions.x() - 12);
					const int16_t vh = map_view_h > 0 ? map_view_h : static_cast<int16_t>(max_dimensions.y() - 87);
					const int16_t sx = std::clamp<int16_t>(map_scr_x, 0, std::max<int16_t>(0, static_cast<int16_t>(md.x() - vw)));
					const int16_t sy = std::clamp<int16_t>(map_scr_y, 0, std::max<int16_t>(0, static_cast<int16_t>(md.y() - vh)));
					const int16_t crop_r = static_cast<int16_t>(std::max(0, md.x() - sx - vw));
					const int16_t crop_b = static_cast<int16_t>(std::max(0, md.y() - sy - vh));
					map_sprite.draw(
						DrawArgument(position + Point<int16_t>(
							static_cast<int16_t>(map_draw_origin_x - sx),
							static_cast<int16_t>(map_draw_origin_y + MAX_ADJ - sy))),
						Range<int16_t>(sy, crop_b),
						Range<int16_t>(sx, crop_r));
				}
			}

			// 72px 顶带（MaxMap/nw 逐行实测）：y0..4 黑框、**y5..18 白色标题条**、
			// y19 分隔、**y20..65 浅蓝信息带 (153,187,204)**、y66..69 深蓝、y70..71 亮边。
			// 「小地图」三个烤死在 nw 里，占 x6..50 / y5..18。
			// 所以地图标记必须落在浅蓝带内：38x38 居中 -> y = 20 + (46-38)/2 = 24；
			// 旧值 (8,8) 会把标记压在白色标题条和「小地图」艺术字上。
			// 两行文字同理：A12B 汉字墨迹 = draw_y+6 起，参考帧墨迹在 y28..38 / 45..54
			// -> draw_y = 22 / 39（旧值 28 / 44 整体低 6px，第二行墨迹会顶到 y66 深蓝边）。
			region_text.draw(position + Point<int16_t>(46, 22));
			town_text.draw(position + Point<int16_t>(46, 39));

			if (has_map)
			{
				Animation portal_marker(marker["portal"]);
				const Point<int16_t> scr(map_scr_x, map_scr_y);

				for (auto& sprite : static_marker_info)
				{
					if (!canvas_pos_in_view(std::get<2>(sprite)))
						continue;
					portal_marker.draw(position + std::get<1>(sprite) - scr + Point<int16_t>(0, MAX_ADJ), inter);
				}

				draw_movable_markers(position + Point<int16_t>(0, MAX_ADJ), inter);

				if (listNpc_enabled)
					draw_npclist(max_dimensions, inter);
			}
		}

		UIElement::draw(inter);
	}

	void UIMiniMap::update()
	{
		int32_t mid = Stage::get().get_mapid();

		if (mid != mapid)
		{
			mapid = mid;
			Map = NxHelper::Map::get_map_node_name(mapid);

			nl::node miniMap = Map["miniMap"];

			// A tutorial map can ship a giant miniMap canvas bitmap (e.g. 5944x1311)
			// that freezes the 8192 atlas upload on the main thread right after
			// enter-game (black screen + Not Responding). Guard ONLY the canvas
			// bitmap pixels (bmp_w/bmp_h) with the 2048 edge limit.
			//
			// miniMap["width"]/["height"] are the map's WORLD extents (Henesys =
			// 7444x1391), NOT the canvas bitmap size (Henesys canvas = 465x86).
			// Comparing those world extents to 2048 used to reject virtually every
			// normal map: has_map=false collapsed the mini-map into the MIN strip —
			// no region icon, no two-line label, no scene preview. That is why the
			// same account/map shows a full mini-map in the native client but an
			// empty strip here — the data was always present, only this gate was wrong.
			constexpr int32_t kMaxCanvasEdge = 2048;
			int32_t canvas_w = miniMap ? static_cast<int32_t>(miniMap["width"]) : 0;
			int32_t canvas_h = miniMap ? static_cast<int32_t>(miniMap["height"]) : 0;
			int32_t bmp_w = 0;
			int32_t bmp_h = 0;

			if (miniMap)
			{
				nl::node canvas_node = miniMap["canvas"];

				if (canvas_node && canvas_node.data_type() == nl::node::type::bitmap)
				{
					nl::bitmap canvas_bmp = canvas_node;
					bmp_w = static_cast<int32_t>(canvas_bmp.width());
					bmp_h = static_cast<int32_t>(canvas_bmp.height());
				}
			}

			// canvas_w/canvas_h are world extents: only require them positive so the
			// scale/center_offset maths below stays valid. The atlas guard is bmp_bad,
			// which looks at the actual bitmap that gets uploaded into the atlas.
			const bool meta_bad = !miniMap
				|| canvas_w <= 0 || canvas_h <= 0;
			const bool bmp_bad = bmp_w <= 0 || bmp_h <= 0
				|| bmp_w > kMaxCanvasEdge || bmp_h > kMaxCanvasEdge;
			const bool canvas_too_large = meta_bad || bmp_bad;

			if (!miniMap || canvas_too_large)
			{
				has_map = false;
				type = Type::MIN;

				if (canvas_too_large && miniMap)
				{
					LOG(LOG_WARN, "UIMiniMap: skip oversized canvas meta="
						<< canvas_w << "x" << canvas_h
						<< " bmp=" << bmp_w << "x" << bmp_h
						<< " map=" << mapid);
				}
			}
			else
			{
				has_map = true;

				// 原生 minimap 模式是全局 UI 设置、跨图保持：不因 town 强制
				// 切到 MAX，换图也不重置。用户通过 −/＋ 钮选的态写进
				// minimap.type（见 button_pressed::persist），换图后沿用 user_type。
				type = user_type;
			}

			if (miniMap)
			{
				int mag = static_cast<int>(miniMap["mag"]);

				if (mag < 0)
					mag = 0;
				else if (mag > 8)
					mag = 8;

				scale = static_cast<int16_t>(std::pow(2, mag));
				center_offset = Point<int16_t>(miniMap["centerX"], miniMap["centerY"]);
			}
			else
			{
				scale = 16;
				center_offset = {};
			}

			update_text();
			update_buttons();
			update_canvas();
			update_static_markers();
			toggle_buttons();
			update_npclist();
			// mapid 差分路径：重建后同步签名基准，避免同一帧的签名检测再刷一次。
			refresh_npclist_signature();
		}
		else
		{
			// 兜底：mapid 未变但 npc 容器已换（fadeout clear / 新图 spawn）。
			// 时序漏洞：SetFieldHandlers::transition 在 fadeout 时就 Stage::clear()
			// 清了 npcs 但 mapid 仍是旧值 → mapid 差分不触发；load_map 设新 mapid
			// 后 npcs 可能为空 → 差分刷出空列表，之后 spawn 进来 mapid 不再变 →
			// 永不刷新。这里按 {size, oid} 签名补一道每帧检测（has_npcs 同源）。
			if (npclist_signature_changed())
				update_npclist();
		}

		if (type == Type::MIN)
		{
			for (Sprite sprite : min_sprites)
				sprite.update();
		}
		else if (type == Type::NORMAL)
		{
			for (Sprite sprite : normal_sprites)
				sprite.update();
		}
		else
		{
			for (Sprite sprite : max_sprites)
				sprite.update();
		}

		if (listNpc_enabled)
			for (Sprite sprite : listNpc_sprites)
				sprite.update();

		if (selected >= 0)
			selected_marker.update();

		// 每帧按玩家刷新局部视口（对齐 192 CalculateScr）。
		if (has_map && type != Type::MIN)
			refresh_map_viewport();

		UIElement::update();
	}

	void UIMiniMap::remove_cursor()
	{
		UIDragElement::remove_cursor();

		listNpc_slider.remove_cursor();

		UI::get().clear_tooltip(Tooltip::Parent::MINIMAP);
	}

	Cursor::State UIMiniMap::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		Point<int16_t> cursor_relative = cursorpos - position;

		// 修复"单击发包慢"：先算 NPC 命中区，再决定是否让 UIDragElement 起拖。
		// 原顺序是 UIDragElement::send_cursor 先跑，绿点/列表行落在 dragarea
		// （NORMAL/MAX 顶带 20px，见 toggle_buttons 的 dragarea 赋值）里时会被
		// 拖拽态吞掉点击；参考 UIDamageRank.cpp:285-299 把命中区从 dragarea 摘出。
		// 这里不改 dragarea 成员尺寸（那会永久破坏顶带拖拽），而是：命中 NPC
		// 交互区时本帧跳过基类拖拽起手，未命中才照常交给基类。

		// 列表行命中 oid（未命中返回 0）；列表滚动条优先，避免与列表点击混。
		int32_t list_hit_oid = 0;
		bool list_hover_valid = false;
		int16_t list_hover_index = -1;

		if (listNpc_enabled && listNpc_slider.isenabled())
			if (Cursor::State new_state = listNpc_slider.send_cursor(cursor_relative, clicked))
			{
				// 滚动条占用本次点击，清掉可能残留的待发包目标。
				pending_talk_oid = 0;
				return new_state;
			}

		if (listNpc_enabled)
		{
			Point<int16_t> relative_point = cursor_relative - Point<int16_t>(10 + (type == Type::MAX ? max_dimensions : normal_dimensions).x(), 23);
			Rectangle<int16_t> list_bounds = Rectangle<int16_t>(0, LISTNPC_ITEM_WIDTH, 0, LISTNPC_ITEM_HEIGHT * 8);

			if (list_bounds.contains(relative_point))
			{
				int16_t list_index = listNpc_offset + relative_point.y() / LISTNPC_ITEM_HEIGHT;
				bool in_list = list_index >= 0 && list_index < static_cast<int16_t>(listNpc_names.size());

				if (in_list)
				{
					list_hover_valid = true;
					list_hover_index = list_index;
					if (list_index < static_cast<int16_t>(listNpc_list.size()))
						list_hit_oid = listNpc_list[list_index].oid;
				}
			}
		}

		// 场景 NPC 绿点命中 oid（与 draw_movable_markers 同公式）。
		const int32_t marker_hit_oid = hit_npc_marker(cursor_relative);
		const int32_t hit_oid = list_hit_oid ? list_hit_oid : marker_hit_oid;

		Cursor::State dstate;

		if (hit_oid && clicked && !dragged)
		{
			// 命中 NPC 交互区且尚未起拖：本帧不调基类，避免 dragarea 把点击吞成拖拽。
			dstate = Cursor::State::CANCLICK;
		}
		else
		{
			dstate = UIDragElement::send_cursor(clicked, cursorpos);

			if (dragged)
			{
				// 真正进入拖拽：丢弃待发包目标，松手不误触发交谈。
				pending_talk_oid = 0;
				return dstate;
			}
		}

		// 松手判定（2026-11-23 修复）：up 事件由 Window.cpp:375 send_cursor(false)
		// 派发；此前额外要求 !is_primary_down()，但窗口失焦时 UI.cpp 会强制清
		// primary_down，且鼠标移动帧也可能满足该条件 → pending 被误判/漏结算，
		// 表现为"有时点不开、要点好几次"。改为：只要本帧是 up(!clicked) 且
		// 此前在同一目标按下过(pending!=0)即结算；pending 在发包/拖拽/滚动时清零，
		// hover 帧不会误发（pending 只在 down 时 arm）。
		const bool mouse_up = !clicked;

		if (mouse_up && pending_talk_oid != 0)
		{
			const int32_t confirm_oid = pending_talk_oid;
			pending_talk_oid = 0;

			// 松手仍落在同一目标才确认；拖到别处松开则取消（防止拖拽误发）。
			if (confirm_oid == hit_oid)
			{
				// 单包 TALK_TO_NPC(58)（2026-11-23 已去 197 伴随包，对齐 095 原生）。
				TalkToNPCPacket(confirm_oid).dispatch();
				LOG(LOG_DEBUG, "UIMiniMap: talk-to-npc on mouse-up oid=" << confirm_oid); // debug 节点：上线可关
			}
			else
			{
				LOG(LOG_DEBUG, "UIMiniMap: talk-to-npc cancelled (release off target) oid=" << confirm_oid);
			}
		}

		if (clicked && hit_oid)
		{
			// 按下记录意图；列表行同时选中（选中态属 UI 反馈，保留按下即生效）。
			pending_talk_oid = hit_oid;

			if (list_hover_valid)
				select_npclist(list_hover_index);

			LOG(LOG_DEBUG, "UIMiniMap: talk-to-npc armed on mouse-down oid=" << hit_oid);
		}

		if (list_hover_valid)
		{
			if (!clicked)
				UI::get().show_text(Tooltip::Parent::MINIMAP, listNpc_full_names[list_hover_index]);

			return Cursor::State::IDLE;
		}

		bool found = false;

		// NPC 图标悬停提示（发包已统一到上面的 mouse-up 确认路径）。
		if (marker_hit_oid)
		{
			found = true;

			// 与场景 MapNpcs 悬停一致：显示 NPC 名/功能地图提示（不发包）。
			if (Optional<MapObject> obj = Stage::get().get_npcs().get_npcs()->get(marker_hit_oid))
			{
				auto* n = static_cast<Npc*>(obj.get());
				UI::get().show_map(Tooltip::Parent::MINIMAP, n->get_name(), n->get_func(), {}, true, false);
			}
		}

		if (!found)
		{
			for (auto& sprite : static_marker_info)
			{
				if (!canvas_pos_in_view(std::get<2>(sprite)))
					continue;

				Rectangle<int16_t> marker_spot = Rectangle<int16_t>(std::get<1>(sprite), std::get<1>(sprite) + 8);

				if (type == Type::MAX)
					marker_spot.shift(Point<int16_t>(0, MAX_ADJ));

				if (marker_spot.contains(cursor_relative))
				{
					nl::node portal_tm = Map["portal"][std::get<0>(sprite)]["tm"];
					std::string portal_cat = NxHelper::Map::get_map_category(portal_tm);
					nl::node portal_name = nl::nx::String["Map.img"][portal_cat][portal_tm]["mapName"];

					if (portal_name)
					{
						found = true;

						UI::get().show_map(Tooltip::Parent::MINIMAP, portal_name, "", portal_tm, true, true);
						break;
					}
				}
			}
		}

		return Cursor::State::IDLE;
	}

	void UIMiniMap::send_scroll(double yoffset)
	{
		if (listNpc_enabled && listNpc_slider.isenabled())
			listNpc_slider.send_scroll(yoffset);
	}

	void UIMiniMap::send_key(int32_t keycode, bool pressed, bool escape)
	{
		// 原生 M 键循环：MIN → NORMAL → MAX → 关（隐藏）→ MIN …
		// UIStateGame 的 MINIMAP 分支只在窗体存在时转发到这里（keycode 即
		// KeyAction::Id::MINIMAP），所以「关」态由 deactivate 表达；
		// 下一次 M 键走 UIStateGame 的 emplace 重建，从 MIN 起。
		if (pressed && keycode == KeyAction::Id::MINIMAP)
		{
			// 窗体被 M 关过但对象仍在 elements 里（get 不筛 active）：
			// 再按 M 从 MIN 重新打开。
			if (!is_active())
			{
				type = Type::MIN;
				user_type = type;
				Setting<MiniMapType>::get().save(static_cast<uint8_t>(type));
				Configuration::get().save();
				update_dimensions();
				toggle_buttons();
				makeactive();
				return;
			}

			if (type < Type::MAX)
			{
				type += 1;
				user_type = type;
				Setting<MiniMapType>::get().save(static_cast<uint8_t>(type));
				Configuration::get().save();
				update_dimensions();
				toggle_buttons();
			}
			else
			{
				// MAX → 关：下一次 M 从 MIN 起。
				user_type = Type::MIN;
				Setting<MiniMapType>::get().save(static_cast<uint8_t>(Type::MIN));
				Configuration::get().save();
				deactivate();
			}
			return;
		}
		if (pressed && (keycode == 'S' || keycode == 's' || keycode == 'T' || keycode == 't'))
		{
			// r766 高版本语义：MiniMap 的 S/T 在空输入时取 WorldMap 选中的 mapid 传送。
			// 与 WorldMap 的 T/Enter 共用 selected_map_id，走同一条 !mapwarp（扣 10 万）路径。
			if (auto wm = UI::get().get_element<UIWorldMap>())
			{
				int32_t target = wm->get_selected_map_id();
				if (target > 0 && Stage::get().get_player().get_inventory().get_meso() >= 100000)
					GeneralChatPacket("!mapwarp " + std::to_string(target), true).dispatch();
			}
			return;
		}
		if (pressed && (keycode == 'W' || keycode == 'w'))
		{
			auto wm = UI::get().get_element<UIWorldMap>();
			if (!wm) wm = UI::get().emplace<UIWorldMap>();
			else if (!wm->is_active()) wm->makeactive();
			return;
		}
		// MIN/NORMAL/MAX 由 BT_MIN/BT_MAX 驱动（button_pressed），
		// 原生没有「任意键循环切态」的调试分支，已移除。
	}

	Button::State UIMiniMap::button_pressed(uint16_t buttonid)
	{
		// 全局单态：切态后写回 minimap.type 并落盘，跨图 / 重启保持。
		// Setting<>::save 只改内存项，落盘必须显式 Configuration::get().save()。
		auto persist = [this]()
		{
			user_type = type;
			Setting<MiniMapType>::get().save(static_cast<uint8_t>(type));
			Configuration::get().save();
		};

		switch (buttonid)
		{
			case BT_MIN:
			{
				if (type > Type::MIN)
					type -= 1;

				persist();
				toggle_buttons();

				return type == Type::MIN ? Button::State::DISABLED : Button::State::NORMAL;
			}
			case BT_MAX:
			{
				if (type < Type::MAX)
					type += 1;

				persist();
				toggle_buttons();

				return type == Type::MAX ? Button::State::DISABLED : Button::State::NORMAL;
			}
			case BT_SMALL:
			case BT_BIG:
			{
				big_map = !big_map;
				// D10：本包无 BtSmall/BtBig 贴图（预留枚举）；逻辑仍驱动 BigShow pane。
				// 与 192 ToggleMap/SetLayer：允许时全图，否则 210×112 局部视口。
				if (has_map)
				{
					const Point<int16_t> md = map_sprite.get_dimensions();
					apply_big_map_policy(md.x(), md.y());
				}
				update_canvas();
				update_dimensions();
				toggle_buttons();
				break;
			}
			case BT_MAP:
			{
				// 这颗钮的贴图就是「大地图」三个字（UIWindow.img/MiniMap/BtMap/normal/0，
				// 36x12 橙底白字，见 evidence/w11-map/minimap-band.md §4）：打开世界地图。
				// MIN/NORMAL/MAX 由 BT_MIN/BT_MAX（Basic.img/BtMin|BtMax 真件）逐级切换，
				// 选中的态持久化到 minimap.type，换图 / 重启保持。
				if (auto wm = UI::get().get_element<UIWorldMap>())
				{
					if (!wm->is_active())
						wm->makeactive();
				}
				else
					UI::get().emplace<UIWorldMap>();

				break;
			}
			case BT_NPC:
			{
				set_npclist_active(!listNpc_enabled);
				break;
			}
			case BT_THEME:
			{
				const UiTheme::ThemeId applied = UiTheme::toggle(true);
				Configuration::get().save();
				UI::get().apply_hud_theme();
				LOG(LOG_INFO, "UIMiniMap: HUD theme toggle -> "
					<< UiTheme::to_config(applied));
				return Button::State::NORMAL;
			}
		}

		return Button::State::NORMAL;
	}

	UIElement::Type UIMiniMap::get_type() const
	{
		return TYPE;
	}

	void UIMiniMap::update_screen(int16_t new_width, int16_t new_height)
	{
		UIElement::update_screen(new_width, new_height);
	}

	void UIMiniMap::update_buttons()
	{
		// Buttons may be missing when UIWindow2/UIWindow MiniMap nodes are incomplete.
		// 修复：只读访问必须用 find，禁止 map::operator[]（会插入空 unique_ptr 条目，
		// 导致 UIElement::remove_cursor 遍历时对空指针解引用崩溃 0xC0000005）。
		auto btn_width = [this](Buttons id) -> int16_t
		{
			auto it = buttons.find(id);
			return (it != buttons.end() && it->second) ? it->second->width() + 1 : 0;
		};

		bt_min_width = btn_width(Buttons::BT_MIN);
		bt_max_width = btn_width(Buttons::BT_MAX);
		bt_map_width = btn_width(Buttons::BT_MAP);
		bt_theme_width = 0; // 2026-12-08: 主题切换按钮已移除，不占位。

		combined_text_width = combined_text.width();
	}

	void UIMiniMap::toggle_buttons()
	{
		auto btn = [this](Buttons id) -> Button*
		{
			auto it = buttons.find(id);
			return (it != buttons.end()) ? it->second.get() : nullptr;
		};

		int16_t bt_min_x;

		if (type == Type::MIN)
		{
			if (Button* b = btn(Buttons::BT_MAP)) b->set_active(true);
			if (Button* b = btn(Buttons::BT_MAX)) b->set_active(true);
			if (Button* b = btn(Buttons::BT_MIN)) b->set_active(true);
			if (Button* b = btn(Buttons::BT_THEME)) b->set_active(true);
			if (Button* b = btn(Buttons::BT_NPC)) b->set_active(false);
			if (Button* b = btn(Buttons::BT_SMALL)) b->set_active(false);
			if (Button* b = btn(Buttons::BT_BIG)) b->set_active(false);

			if (Button* b = btn(Buttons::BT_MIN))
				b->set_state(Button::State::DISABLED);

			if (Button* b = btn(Buttons::BT_MAX))
				b->set_state(has_map ? Button::State::NORMAL : Button::State::DISABLED);

			bt_min_x = combined_text_width + 11;

			bt_theme_x = bt_min_x;
			if (Button* b = btn(Buttons::BT_THEME))
				b->set_position(Point<int16_t>(bt_theme_x, BTN_MIN_Y));
			bt_min_x += bt_theme_width;

			if (Button* b = btn(Buttons::BT_MIN))
				b->set_position(Point<int16_t>(bt_min_x, BTN_MIN_Y));

			bt_min_x += bt_min_width;

			if (Button* b = btn(Buttons::BT_MAX))
				b->set_position(Point<int16_t>(bt_min_x, BTN_MIN_Y));

			bt_min_x += bt_max_width;

			if (Button* b = btn(Buttons::BT_MAP))
				b->set_position(Point<int16_t>(bt_min_x, BTN_MIN_Y));

			min_dimensions = Point<int16_t>(bt_min_x + bt_map_width + 7, 20);

			update_dimensions();

			dragarea = dimension;

			set_npclist_active(false);
		}
		else
		{
			bool has_npcs = Stage::get().get_npcs().get_npcs()->size() > 0;

			if (Button* b = btn(Buttons::BT_MAP)) b->set_active(true);
			if (Button* b = btn(Buttons::BT_MAX)) b->set_active(true);
			if (Button* b = btn(Buttons::BT_MIN)) b->set_active(true);
			if (Button* b = btn(Buttons::BT_THEME)) b->set_active(true);
			if (Button* b = btn(Buttons::BT_NPC)) b->set_active(has_npcs);

			if (big_map)
			{
				if (Button* b = btn(Buttons::BT_BIG)) b->set_active(false);
				if (Button* b = btn(Buttons::BT_SMALL)) b->set_active(true);
			}
			else
			{
				if (Button* b = btn(Buttons::BT_BIG)) b->set_active(true);
				if (Button* b = btn(Buttons::BT_SMALL)) b->set_active(false);
			}

			if (Button* b = btn(Buttons::BT_MIN))
				b->set_state(Button::State::NORMAL);

			auto btn_at = [this](Buttons id) -> Button*
			{
				auto it = buttons.find(id);
				return (it != buttons.end()) ? it->second.get() : nullptr;
			};

			int16_t small_w = btn_at(Buttons::BT_SMALL) ? btn_at(Buttons::BT_SMALL)->width() + 1 : 0;
			int16_t npc_w = (has_npcs && btn_at(Buttons::BT_NPC)) ? btn_at(Buttons::BT_NPC)->width() : 0;

			// 右对齐留 6px 右内边距；Theme 钮排在 BT_MIN 左侧。
			bt_min_x = middle_right_x
				- (bt_theme_width + bt_min_width + small_w + bt_max_width + bt_map_width + npc_w) - 6;

			bt_theme_x = bt_min_x;
			if (Button* b = btn(Buttons::BT_THEME))
				b->set_position(Point<int16_t>(bt_theme_x, BTN_MIN_Y));
			bt_min_x += bt_theme_width;

			if (Button* b = btn(Buttons::BT_MIN))
				b->set_position(Point<int16_t>(bt_min_x, BTN_MIN_Y));

			bt_min_x += bt_min_width;

			if (Button* b = btn(Buttons::BT_MAX))
				b->set_position(Point<int16_t>(bt_min_x, BTN_MIN_Y));

			bt_min_x += bt_max_width;

			if (Button* b = btn(Buttons::BT_SMALL))
				b->set_position(Point<int16_t>(bt_min_x, BTN_MIN_Y));
			if (Button* b = btn(Buttons::BT_BIG))
				b->set_position(Point<int16_t>(bt_min_x, BTN_MIN_Y));

			// SMALL/BIG 未注册（本包无件，显式预留）时 small_w=0，不推进；
			// 与起点对称，保证 BT_MAP 精确右对齐、不溢出。
			bt_min_x += small_w;

			if (Button* b = btn(Buttons::BT_MAP))
				b->set_position(Point<int16_t>(bt_min_x, BTN_MIN_Y));

			bt_min_x += bt_map_width;

			if (Button* b = btn(Buttons::BT_NPC))
				b->set_position(Point<int16_t>(bt_min_x, BTN_MIN_Y));

			if (Button* b = btn(Buttons::BT_MAX))
				b->set_state(type == Type::MAX ? Button::State::DISABLED : Button::State::NORMAL);

			set_npclist_active(listNpc_enabled && has_npcs);

			dragarea = Point<int16_t>(dimension.x(), 20);
		}
	}

	void UIMiniMap::update_text()
	{
		NxHelper::Map::MapInfo map_info = NxHelper::Map::get_map_info_by_id(mapid);

		// 地图名后缀追加地图 id（用户 2026-11-16 要求）：MIN 条完整名与
		// MAX 地图名行（region_text = mapName）均展示；NORMAL 顶带那行是
		// 街道名（town_text = streetName），按字面语义不带 id。
		std::string map_id_suffix = "（" + std::to_string(mapid) + "）";

		combined_text.change_text(map_info.full_name + map_id_suffix);
		region_text.change_text(map_info.name + map_id_suffix);
		town_text.change_text(map_info.street_name);
	}

	void UIMiniMap::update_canvas()
	{
		min_sprites.clear();
		normal_sprites.clear();
		max_sprites.clear();

		if (!MiniMap)
		{
			min_dimensions = Point<int16_t>(128, 23);
			normal_dimensions = min_dimensions;
			max_dimensions = min_dimensions;
			dimension = min_dimensions;
			return;
		}

		// simpleMode 走的是本包不存在的 MiniMapSimpleMode/Window 结构；本包只有
		// MinMap/MaxMap 九切片，故无论 simpleMode 与否都用 MinMap/MaxMap。
		if (simpleMode)
			UiAssetResolve::diag_once("minimap simplemode", "MiniMap/Window absent, using MinMap/MaxMap");

		nl::node Min = MiniMap["Min"];
		nl::node Normal = MiniMap["MinMap"];
		nl::node Max = MiniMap["MaxMap"];

		// origin 补偿：让某件的可见框左上角落在 (x,y)，与 NameTag::draw_slice 同法
		// （本包 MinMap/MaxMap/Min 各件 origin 实测均为 (0,0)，补偿为恒等）。
		auto slice = [](nl::node piece, int16_t x, int16_t y, int16_t sx, int16_t sy) -> Sprite
		{
			const Point<int16_t> org = Texture(piece).get_origin();
			return Sprite(piece, DrawArgument(Point<int16_t>(x + org.x(), y + org.y()), Point<int16_t>(sx, sy)));
		};

		// 展开框九切片拼法（左上角件宽60仅装饰压在顶带；真实边框：左/右=6，顶=29，底=14）。
		auto build_frame = [&](std::vector<Sprite>& out, nl::node f,
			int16_t W, int16_t H, int16_t top, int16_t bot, int16_t tlcap)
		{
			const int16_t side = 6;
			out.emplace_back(slice(f["nw"], 0, 0, 0, 0));
			out.emplace_back(slice(f["n"], tlcap, 0, W - tlcap - side, 0));
			out.emplace_back(slice(f["ne"], W - side, 0, 0, 0));
			out.emplace_back(slice(f["w"], 0, top, 0, H - top - bot));
			out.emplace_back(slice(f["c"], side, top, W - side * 2, H - top - bot));
			out.emplace_back(slice(f["e"], W - side, top, 0, H - top - bot));
			out.emplace_back(slice(f["sw"], 0, H - bot, 0, 0));
			out.emplace_back(slice(f["s"], side, H - bot, W - side * 2, 0));
			out.emplace_back(slice(f["se"], W - side, H - bot, 0, 0));
		};

		Point<int16_t> map_dimensions(0, 0);

		// Only decode/upload the miniMap canvas when we actually draw it.
		// Giant tutorial canvases (e.g. 5944x1311) must never hit the atlas here.
		// has_map already incorporates bitmap-edge checks before Texture().
		if (has_map)
		{
			map_sprite = Texture(Map["miniMap"]["canvas"]);
			map_dimensions = map_sprite.get_dimensions();
		}
		else
		{
			map_sprite = Texture();
		}

		int16_t mark_text_width = 48 + std::max(region_text.width(), town_text.width()) + 10;

		// 内容区 = 本地视口 pane（MapleStoryT SetLayer / CalculateScr）。
		// BigShow：pane = 全 canvas；否则 canvas≥280 → 210、≥150 → 112。
		const int16_t n_top = 29, n_bot = 14, n_cap = 60;
		const int16_t m_top = 72, m_bot = 15;
		const int16_t side = 6;

		int16_t body_w = std::max<int16_t>(106, mark_text_width - 12);
		int16_t body_h = 40;
		if (has_map)
		{
			apply_big_map_policy(map_dimensions.x(), map_dimensions.y());

			int16_t pane_w = map_dimensions.x();
			int16_t pane_h = map_dimensions.y();
			if (!big_map)
			{
				if (pane_w >= BIG_TOGGLE_W)
					pane_w = MAX_PANE_W;
				if (pane_h >= BIG_TOGGLE_H)
					pane_h = MAX_PANE_H;
			}

			body_w = std::max(body_w, pane_w);
			body_h = std::max<int16_t>(40, pane_h);
		}

		// ToggleMap 同款屏边：超限再钳（与禁用 BigShow 阈值同源）。
		{
			const int16_t vw = Constants::Constants::get().get_viewwidth();
			const int16_t vh = Constants::Constants::get().get_viewheight();
			const int16_t max_body_w = std::max<int16_t>(106, static_cast<int16_t>(vw - 50 - side * 2));
			const int16_t max_body_h = std::max<int16_t>(40, static_cast<int16_t>(vh - 150 - n_top - n_bot));
			if (body_w > max_body_w)
				body_w = max_body_w;
			if (body_h > max_body_h)
				body_h = max_body_h;
		}

		// map_view_* = 内容视口（标题加宽不得撑大）。
		map_view_w = has_map ? std::min(body_w, map_dimensions.x()) : body_w;
		map_view_h = has_map ? std::min(body_h, map_dimensions.y()) : body_h;
		if (has_map && !big_map)
		{
			if (map_dimensions.x() >= BIG_TOGGLE_W)
				map_view_w = std::min(map_view_w, MAX_PANE_W);
			if (map_dimensions.y() >= BIG_TOGGLE_H)
				map_view_h = std::min(map_view_h, MAX_PANE_H);
		}
		map_scr_x = 0;
		map_scr_y = 0;

		int16_t W = body_w + side * 2;
		int16_t H_normal = body_h + n_top + n_bot;
		int16_t H_max = body_h + m_top + m_bot;

		// 标题栏必须装下 Theme + Min/Max + Map（及可选 NPC）—— 窄竖图时否则
		// BT_THEME 会被挤到负 x / 文字底下（截图「只见大地图」）。
		// 注意：加宽只服务标题钮，不放大 map_view_*（仍钳在 MAX_PANE_*，禁止 overview）。
		{
			const int16_t btn_strip = static_cast<int16_t>(
				bt_theme_width + bt_min_width + bt_max_width + bt_map_width + 24);
			const int16_t min_w_for_btns = static_cast<int16_t>(
				std::max(mark_text_width, combined_text_width) + btn_strip + 12);
			if (W < min_w_for_btns)
			{
				W = min_w_for_btns;
				body_w = static_cast<int16_t>(W - side * 2);
				H_normal = body_h + n_top + n_bot;
				H_max = body_h + m_top + m_bot;
			}
		}

		// 视口左上角落在内容区内；canvas 小于 pane 时居中，否则贴左上由 scroll 裁剪。
		// map_view_* 保持 MAX_PANE 钳制值（标题加宽不撑大视口）。
		map_draw_origin_x = static_cast<int16_t>(side + std::max<int16_t>(0, (body_w - std::min(map_dimensions.x(), map_view_w)) / 2));
		map_draw_origin_y = n_top;
		refresh_map_viewport();
		middle_right_x = W;

		// Min 三切片收缩条（左8 / 中平铺 / 右4，高20）。注册 BT_MIN/BT_MAX 后背景条
		// 必须容纳两颗 12x12 缩放钮：宽度与 toggle_buttons():548 的 min_dimensions
		// 对齐（combined_text_width + 11 + bt_min_width + bt_max_width + bt_map_width + 7）。
		// 收缩条宽度须含 BT_THEME（toggle_buttons MIN 态会占位）。
		int16_t W_min = combined_text_width + bt_theme_width + bt_min_width + bt_max_width + bt_map_width + 18;
		int16_t body_w_min = W_min - 8 - 4;

		min_sprites.emplace_back(slice(Min["w"], 0, 0, 0, 0));
		min_sprites.emplace_back(slice(Min["c"], 8, 0, body_w_min, 0));
		min_sprites.emplace_back(slice(Min["e"], 8 + body_w_min, 0, 0, 0));
		min_dimensions = Point<int16_t>(W_min, 20);

		// Normal 展开框（MinMap 九切片）。canvas 不再进 sprites：内容区需要
		// 「九切片 -> 深色底衬 -> canvas」的画序，底衬是 ColorBox 不是 Sprite，
		// canvas 统一由 map_sprite 成员在 draw() 里画（@ (map_draw_origin_x, map_draw_origin_y)）。
		build_frame(normal_sprites, Normal, W, H_normal, n_top, n_bot, n_cap);

		normal_dimensions = Point<int16_t>(W, H_normal);

		// Max 城镇框（MaxMap 九切片）+ 地图标记；canvas 同样由 draw() 独立画
		//（y 再叠加 MAX_ADJ 补偿 72px 顶带）。
		build_frame(max_sprites, Max, W, H_max, m_top, m_bot, n_cap);

		// 地图标记（MapHelper.img/mark/*，全量 38x38）落在 72 顶带的浅蓝信息带内：
		// 带 = y20..65（MaxMap/nw 逐行实测），38 高垂直居中 -> y=24；左内缩 8。
		max_sprites.emplace_back(Sprite(MapHelper["mark"][Map["info"]["mapMark"]], DrawArgument(Point<int16_t>(MARK_X, MARK_Y))));

		max_dimensions = Point<int16_t>(W, H_max);
	}

	Point<int16_t> UIMiniMap::map_marker_offset() const
	{
		return Point<int16_t>(
			static_cast<int16_t>(map_draw_origin_x - map_scr_x),
			static_cast<int16_t>(map_draw_origin_y - map_scr_y));
	}

	void UIMiniMap::apply_big_map_policy(int16_t canvas_w, int16_t canvas_h)
	{
		// MapleStoryT CUIMiniMap::ToggleMap：过小或超屏禁止 BigShow。
		const int16_t sw = Constants::Constants::get().get_viewwidth();
		const int16_t sh = Constants::Constants::get().get_viewheight();
		if ((canvas_w <= BIG_TOGGLE_W && canvas_h <= BIG_TOGGLE_H)
			|| canvas_w > sw - 50
			|| canvas_h > sh - 150)
		{
			big_map = false;
		}
	}

	bool UIMiniMap::canvas_pos_in_view(Point<int16_t> canvas_pos) const
	{
		// IsPtInViewRange：0 <= rel <= pane（含上界）；退化态不裁。
		if (!has_map || map_view_w <= 0 || map_view_h <= 0)
			return true;
		const int16_t rx = static_cast<int16_t>(canvas_pos.x() - map_scr_x);
		const int16_t ry = static_cast<int16_t>(canvas_pos.y() - map_scr_y);
		return rx >= 0 && rx <= map_view_w
			&& ry >= 0 && ry <= map_view_h;
	}

	void UIMiniMap::refresh_map_viewport()
	{
		if (!has_map || map_view_w <= 0 || map_view_h <= 0)
		{
			map_scr_x = 0;
			map_scr_y = 0;
			return;
		}

		const Point<int16_t> md = map_sprite.get_dimensions();
		if (md.x() <= 0 || md.y() <= 0)
		{
			map_scr_x = 0;
			map_scr_y = 0;
			return;
		}

		const int16_t vw = std::min(map_view_w, md.x());
		const int16_t vh = std::min(map_view_h, md.y());

		// CalculateScr 同构（canvas 空间）：scr = (CX+local)>>mag − pane/2，再夹边。
		// scale==2^mag 时等价于 (player+center_offset)/scale − pane/2。
		const Point<int16_t> player_pos = Stage::get().get_player().get_position();
		const Point<int16_t> mm = (player_pos + center_offset) / scale;
		int16_t sx = static_cast<int16_t>(mm.x() - vw / 2);
		int16_t sy = static_cast<int16_t>(mm.y() - vh / 2);
		const int16_t max_sx = static_cast<int16_t>(std::max(0, md.x() - vw));
		const int16_t max_sy = static_cast<int16_t>(std::max(0, md.y() - vh));
		if (sx < 0) sx = 0;
		if (sy < 0) sy = 0;
		if (sx > max_sx) sx = max_sx;
		if (sy > max_sy) sy = max_sy;
		map_scr_x = sx;
		map_scr_y = sy;
		// 不回写缩小 map_view_*：保留 update_canvas 设定的 pane，避免每帧漂移。
	}

	void UIMiniMap::draw_movable_markers(Point<int16_t> init_pos, float alpha) const
	{
		if (!has_map)
			return;

		Animation marker_sprite;
		Point<int16_t> sprite_offset;
		const Point<int16_t> base = map_marker_offset();

		/// NPCs
		MapObjects* npcs = Stage::get().get_npcs().get_npcs();
		marker_sprite = Animation(marker["npc"]);
		sprite_offset = marker_sprite.get_dimensions() / Point<int16_t>(2, 0);

		for (auto npc = npcs->begin(); npc != npcs->end(); ++npc)
		{
			Point<int16_t> npc_pos = npc->second.get()->get_position();
			Point<int16_t> canvas_pos = (npc_pos + center_offset) / scale;
			// 192：视口外 NPC 标记不画，否则溢出小地图窗体。
			if (!canvas_pos_in_view(canvas_pos))
				continue;
			marker_sprite.draw(canvas_pos - sprite_offset + base + init_pos, alpha);
		}

		/// Other characters
		MapObjects* chars = Stage::get().get_chars().get_chars();
		marker_sprite = Animation(marker["another"]);
		sprite_offset = marker_sprite.get_dimensions() / Point<int16_t>(2, 0);

		for (auto chr = chars->begin(); chr != chars->end(); ++chr)
		{
			Point<int16_t> chr_pos = chr->second.get()->get_position();
			Point<int16_t> canvas_pos = (chr_pos + center_offset) / scale;
			if (!canvas_pos_in_view(canvas_pos))
				continue;
			marker_sprite.draw(canvas_pos - sprite_offset + base + init_pos, alpha);
		}

		/// Player
		Point<int16_t> player_pos = Stage::get().get_player().get_position();
		sprite_offset = player_marker.get_dimensions() / Point<int16_t>(2, 0);
		player_marker.draw((player_pos + center_offset) / scale - sprite_offset + base + init_pos, alpha);
	}

	void UIMiniMap::update_static_markers()
	{
		static_marker_info.clear();

		if (!has_map)
			return;

		Animation marker_sprite;

		/// Portals
		nl::node portals = Map["portal"];
		marker_sprite = Animation(marker["portal"]);
		Point<int16_t> marker_offset = marker_sprite.get_dimensions() / Point<int16_t>(2, 0);

		// 存「pane 原点 + 画布坐标」、不含 scroll；draw 时再减 map_scr_*。
		for (nl::node portal = portals.begin(); portal != portals.end(); ++portal)
		{
			int portal_type = portal["pt"];

			// 2026-12-10 与光柱/交互口径统一：无传送目标(tm>=999999999)的门不画小地图图标。
			// 依据 Portal.h:73 WarpInfo::valid = mapid < 999999999、MapPortals.cpp:52 光柱过滤同口径；
			// 原生 pt==2 过滤不变，仅补 tm 有效性，避免 pt=2 但无目标的装饰门误画图标。
			int32_t portal_target = portal["tm"];

			if (portal_type == 2 && portal_target < 999999999)
			{
				Point<int16_t> canvas_pos = (Point<int16_t>(portal["x"], portal["y"]) + center_offset) / scale;
				Point<int16_t> marker_pos = canvas_pos - marker_offset
					+ Point<int16_t>(map_draw_origin_x, map_draw_origin_y);
				static_marker_info.emplace_back(portal.name(), marker_pos, canvas_pos);
			}
		}
	}

	void UIMiniMap::set_npclist_active(bool active)
	{
		listNpc_enabled = active;

		if (!active)
			select_npclist(-1);

		update_dimensions();
	}

	void UIMiniMap::update_dimensions()
	{
		if (type == Type::MIN)
		{
			dimension = min_dimensions;
		}
		else
		{
			Point<int16_t> base_dims = type == Type::MAX ? max_dimensions : normal_dimensions;
			dimension = base_dims;

			if (listNpc_enabled)
			{
				dimension += listNpc_dimensions;
				dimension.set_y(std::max(base_dims.y(), listNpc_dimensions.y()));
			}
		}
	}

	bool UIMiniMap::npclist_signature_changed()
	{
		// 签名 = 当前 npcs 容器的 size + 每个 oid（按容器迭代序）。
		// size 变化（含 0↔N）或任一条目 oid 变化即判定列表内容已失效。
		auto npcs = Stage::get().get_npcs().get_npcs();
		const size_t sig_size = npcs->size();
		std::vector<int32_t> sig_oids;
		sig_oids.reserve(sig_size);

		for (auto npc = npcs->begin(); npc != npcs->end(); ++npc)
			sig_oids.push_back(npc->second->get_oid());
		// unordered_map 迭代序不保证稳定，排序消除仅因哈希桶重排造成的假阳性。
		std::sort(sig_oids.begin(), sig_oids.end());

		const bool changed = !listNpc_sig_valid
			|| sig_size != listNpc_sig_size
			|| sig_oids != listNpc_sig_oids;

		if (changed)
		{
			listNpc_sig_size = sig_size;
			listNpc_sig_oids = std::move(sig_oids);
			listNpc_sig_valid = true;
			LOG(LOG_DEBUG, "UIMiniMap: npc signature changed size=" << sig_size << " map=" << mapid);
		}

		return changed;
	}

	void UIMiniMap::refresh_npclist_signature()
	{
		// 重建列表后同步签名基准（不触发重建本身）。
		auto npcs = Stage::get().get_npcs().get_npcs();
		listNpc_sig_size = npcs->size();
		listNpc_sig_oids.clear();
		listNpc_sig_oids.reserve(listNpc_sig_size);

		for (auto npc = npcs->begin(); npc != npcs->end(); ++npc)
			listNpc_sig_oids.push_back(npc->second->get_oid());
		std::sort(listNpc_sig_oids.begin(), listNpc_sig_oids.end());

		listNpc_sig_valid = true;
	}

	void UIMiniMap::refresh_npclist()
	{
		// 换图成功后的显式重建入口（SetFieldHandlers 在 reanchor 之后调用）。
		// 只重建列表数据，不动 mapid/地图资源（那些由 update() 的 mapid 差分负责）。
		LOG(LOG_DEBUG, "UIMiniMap: refresh_npclist (explicit, map=" << mapid << ")");
		update_npclist();
		refresh_npclist_signature();
	}

	void UIMiniMap::update_npclist()
	{
		listNpc_sprites.clear();
		listNpc_names.clear();
		listNpc_full_names.clear();
		listNpc_list.clear();
		selected = -1;
		listNpc_offset = 0;

		if (simpleMode)
			return;

		auto npcs = Stage::get().get_npcs().get_npcs();

		for (auto npc = npcs->begin(); npc != npcs->end(); ++npc)
		{
			// 存值快照，不持裸指针（NPC 对象可能在同 oid 下被 replace/delete）。
			listNpc_list.push_back(NpcListEntry{
				npc->second->get_oid(),
				npc->second->get_position() });

			auto n = static_cast<Npc*>(npc->second.get());
			std::string name = n->get_name();
			std::string func = n->get_func();

			if (func != "")
				name += " (" + func + ")";

			Text name_text = Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::WHITE, name);

			listNpc_names.emplace_back(name_text);
			listNpc_full_names.emplace_back(name);
		}

		for (size_t i = 0; i < listNpc_names.size(); i++)
			string_format::format_with_ellipsis(listNpc_names[i], LISTNPC_TEXT_WIDTH - (listNpc_names.size() > 8 ? 0 : 20));

		const Point<int16_t> listNpc_pos = Point<int16_t>(type == Type::MAX ? max_dimensions.x() : normal_dimensions.x(), 0);
		int16_t c_stretch = 20;
		int16_t m_stretch = 102;

		if (listNpc_names.size() > 8)
		{
			listNpc_slider = Slider(
				Slider::DEFAULT_SILVER, Range<int16_t>(23, 11 + LISTNPC_ITEM_HEIGHT * 8), listNpc_pos.x() + LISTNPC_ITEM_WIDTH + 1, 8, listNpc_names.size(),
				[&](bool upwards)
				{
					int16_t shift = upwards ? -1 : 1;
					bool above = listNpc_offset + shift >= 0;
					bool below = listNpc_offset + 8 + shift <= listNpc_names.size();

					if (above && below)
						listNpc_offset += shift;
				}
			);

			c_stretch += 12;
		}
		else
		{
			listNpc_slider.setenabled(false);
			m_stretch = LISTNPC_ITEM_HEIGHT * listNpc_names.size() - 34;
			c_stretch -= 17;
		}

		listNpc_sprites.emplace_back(listNpc["c"], DrawArgument(listNpc_pos + Point<int16_t>(CENTER_START_X, M_START), Point<int16_t>(c_stretch, m_stretch)));
		listNpc_sprites.emplace_back(listNpc["w"], DrawArgument(listNpc_pos + Point<int16_t>(0, M_START), Point<int16_t>(0, m_stretch)));
		listNpc_sprites.emplace_back(listNpc["e"], DrawArgument(listNpc_pos + Point<int16_t>(CENTER_START_X + c_stretch, M_START), Point<int16_t>(0, m_stretch)));
		listNpc_sprites.emplace_back(listNpc["n"], DrawArgument(listNpc_pos + Point<int16_t>(CENTER_START_X, 0), Point<int16_t>(c_stretch, 0)));
		listNpc_sprites.emplace_back(listNpc["s"], DrawArgument(listNpc_pos + Point<int16_t>(CENTER_START_X, M_START + m_stretch), Point<int16_t>(c_stretch, 0)));
		listNpc_sprites.emplace_back(listNpc["nw"], DrawArgument(listNpc_pos + Point<int16_t>(0, 0)));
		listNpc_sprites.emplace_back(listNpc["ne"], DrawArgument(listNpc_pos + Point<int16_t>(CENTER_START_X + c_stretch, 0)));
		listNpc_sprites.emplace_back(listNpc["sw"], DrawArgument(listNpc_pos + Point<int16_t>(0, M_START + m_stretch)));
		listNpc_sprites.emplace_back(listNpc["se"], DrawArgument(listNpc_pos + Point<int16_t>(CENTER_START_X + c_stretch, M_START + m_stretch)));

		listNpc_dimensions = Point<int16_t>(CENTER_START_X * 2 + c_stretch, M_START + m_stretch + 30);

		update_dimensions();
	}

	void UIMiniMap::draw_npclist(Point<int16_t> minimap_dims, float alpha) const
	{
		Animation npc_marker = Animation(marker["npc"]);

		for (Sprite sprite : listNpc_sprites)
			sprite.draw(position, alpha);

		Point<int16_t> listNpc_pos = position + Point<int16_t>(minimap_dims.x() + 10, 23);

		for (int8_t i = 0; i + listNpc_offset < listNpc_list.size() && i < 8; i++)
		{
			if (selected - listNpc_offset == i)
			{
				ColorBox highlight = ColorBox(LISTNPC_ITEM_WIDTH - (listNpc_slider.isenabled() ? 0 : 30), LISTNPC_ITEM_HEIGHT, Color::Name::YELLOW, 1.0f);
				highlight.draw(listNpc_pos);
			}

			// 绿点与名字按行高 LISTNPC_ITEM_HEIGHT 垂直居中（原写死 (0,2)/(14,-2)
			// 不随行高/字形变化，换字体或调行高即偏移）。
			// 绿点：保留原 draw 结构（center=dims/2、flip=false；缩放为 1 时 center 在
			// Texture::get_rectangle 里相消，pos 即 marker 原点落点），只把写死的 y=2
			// 换成按当前帧高度算的 (行高-图高)/2，使绿点随行高/帧尺寸自适应居中。
			const Point<int16_t> marker_dims = npc_marker.get_dimensions();
			const int16_t marker_y = static_cast<int16_t>((LISTNPC_ITEM_HEIGHT - marker_dims.y()) / 2);
			npc_marker.draw(DrawArgument(listNpc_pos + Point<int16_t>(0, marker_y), false, marker_dims / 2), alpha);

			// 名字：Text::draw 的 pos.y 是"行顶"（含 ink_offset 上空白），不是墨迹顶。
			// 目标墨迹顶取行高中线（与 UIStatsInfo.cpp:468 / UIDamageRank.cpp:759 同口径），
			// 再由 y_for_ink_top 按本行文字的当前字形反解绘制 y，避免手抄 bitmap_top
			// 导致的 1~3px 下沉（Graphics/Text.h:146-164 是垂直落位唯一真源）。
			const Text& npc_name = listNpc_names[listNpc_offset + i];
			const int16_t name_ink_h = std::min<int16_t>(LISTNPC_INK_HEIGHT, LISTNPC_ITEM_HEIGHT);
			const int16_t name_ink_top = static_cast<int16_t>((LISTNPC_ITEM_HEIGHT - name_ink_h) / 2);
			listNpc_names[listNpc_offset + i].draw(
				DrawArgument(listNpc_pos + Point<int16_t>(14, npc_name.y_for_ink_top(name_ink_top))));

			listNpc_pos.shift_y(LISTNPC_ITEM_HEIGHT);
		}

		if (listNpc_slider.isenabled())
			listNpc_slider.draw(position);

		if (selected >= 0)
		{
			Point<int16_t> npc_pos =
				(listNpc_list[selected].position + center_offset) / scale +
				map_marker_offset() +
				Point<int16_t>(0, static_cast<int16_t>(-npc_marker.get_dimensions().y() + (type == Type::MAX ? MAX_ADJ : 0)));

			selected_marker.draw(position + npc_pos, 0.5f);
		}
	}


	int32_t UIMiniMap::hit_npc_marker(Point<int16_t> cursor_relative) const
	{
		if (!has_map || type == Type::MIN)
			return 0;

		auto npcs = Stage::get().get_npcs().get_npcs();

		for (auto npc = npcs->begin(); npc != npcs->end(); ++npc)
		{
			Point<int16_t> canvas_pos = (npc->second->get_position() + center_offset) / scale;
			if (!canvas_pos_in_view(canvas_pos))
				continue;

			Point<int16_t> npc_pos = canvas_pos + map_marker_offset();
			Rectangle<int16_t> marker_spot = Rectangle<int16_t>(npc_pos - Point<int16_t>(4, 8), npc_pos);

			if (type == Type::MAX)
				marker_spot.shift(Point<int16_t>(0, MAX_ADJ));

			if (marker_spot.contains(cursor_relative))
				return npc->second->get_oid();
		}

		return 0;
	}

	bool UIMiniMap::hit_player_marker(Point<int16_t> cursor_relative, int32_t& cid, std::string& name, bool& is_self) const
	{
		cid = 0;
		name.clear();
		is_self = false;

		if (!has_map || type == Type::MIN)
			return false;

		const Point<int16_t> base = map_marker_offset();

		// 他角：marker["another"]，热区按绘制尺寸与半宽偏移对齐。
		Animation other_marker = Animation(marker["another"]);
		Point<int16_t> other_dims = other_marker.get_dimensions();
		Point<int16_t> other_off = other_dims / Point<int16_t>(2, 0);
		MapObjects* chars = Stage::get().get_chars().get_chars();

		for (auto chr = chars->begin(); chr != chars->end(); ++chr)
		{
			Point<int16_t> canvas_pos = (chr->second->get_position() + center_offset) / scale;
			if (!canvas_pos_in_view(canvas_pos))
				continue;

			Point<int16_t> draw_pos = canvas_pos - other_off + base;
			if (type == Type::MAX)
				draw_pos.shift(Point<int16_t>(0, MAX_ADJ));

			Rectangle<int16_t> spot(draw_pos, draw_pos + other_dims);
			if (!spot.contains(cursor_relative))
				continue;

			auto* ch = static_cast<Char*>(chr->second.get());
			cid = ch->get_oid();
			name = ch->get_name();
			is_self = false;
			return true;
		}

		// 自己：marker["user"] / player_marker。
		Point<int16_t> self_dims = player_marker.get_dimensions();
		Point<int16_t> self_off = self_dims / Point<int16_t>(2, 0);
		Point<int16_t> player_pos = Stage::get().get_player().get_position();
		Point<int16_t> canvas_pos = (player_pos + center_offset) / scale;
		if (!canvas_pos_in_view(canvas_pos))
			return false;

		Point<int16_t> draw_pos = canvas_pos - self_off + base;
		if (type == Type::MAX)
			draw_pos.shift(Point<int16_t>(0, MAX_ADJ));

		Rectangle<int16_t> spot(draw_pos, draw_pos + self_dims);
		if (!spot.contains(cursor_relative))
			return false;

		Player& self = Stage::get().get_player();
		cid = self.get_oid();
		name = self.get_name();
		is_self = true;
		return true;
	}

	void UIMiniMap::doubleclick(Point<int16_t> cursorpos)
	{
		// 2026-11-23 修复：双击 NPC（场景绿点 / 右侧 NPC 列表行）也要打开对话框。
		// 此前本函数只处理玩家 marker（CharInfo），NPC 双击直接 return —— 用户
		// "双击小地图NPC/列表NPC 半天打不开"的根因之一（双击事件被吃掉但无动作）。
		// 发包仍走单包 TALK_TO_NPC(58)，与单击同语义。
		Point<int16_t> cursor_relative = cursorpos - position;
		int32_t npc_oid = 0;

		// 右侧 NPC 列表行命中（与 send_cursor 同几何）。
		if (listNpc_enabled)
		{
			Point<int16_t> rel = cursor_relative - Point<int16_t>(10 + (type == Type::MAX ? max_dimensions : normal_dimensions).x(), 23);
			Rectangle<int16_t> list_bounds = Rectangle<int16_t>(0, LISTNPC_ITEM_WIDTH, 0, LISTNPC_ITEM_HEIGHT * 8);
			if (list_bounds.contains(rel))
			{
				const int16_t idx = listNpc_offset + static_cast<int16_t>(rel.y() / LISTNPC_ITEM_HEIGHT);
				if (idx >= 0 && idx < static_cast<int16_t>(listNpc_list.size()))
					npc_oid = listNpc_list[idx].oid;
			}
		}
		// 场景 NPC 绿点命中。
		if (npc_oid == 0)
			npc_oid = hit_npc_marker(cursor_relative);

		if (npc_oid > 0)
		{
			TalkToNPCPacket(npc_oid).dispatch();
			LOG(LOG_DEBUG, "UIMiniMap: talk-to-npc on doubleclick oid=" << npc_oid);
			return;
		}

		// 对齐 UIStateGame：他角 CharInfoRequestPacket；自己 UICharInfo。不实现原生 opcode 407。
		int32_t cid = 0;
		std::string name;
		bool is_self = false;

		if (!hit_player_marker(cursor_relative, cid, name, is_self))
			return;

		if (is_self)
			UI::get().emplace<UICharInfo>(cid);
		else
			CharInfoRequestPacket(cid).dispatch();
	}

	void UIMiniMap::rightclick(Point<int16_t> cursorpos)
	{
		// 对齐场景右击：他角/自己均可 UIContextMenu::open_at。
		int32_t cid = 0;
		std::string name;
		bool is_self = false;

		if (!hit_player_marker(cursorpos - position, cid, name, is_self))
			return;

		auto cm = UI::get().get_element<UIContextMenu>();
		if (!cm)
			cm = UI::get().emplace<UIContextMenu>();
		if (cm)
			cm->open_at(cursorpos, cid, name);
	}

	void UIMiniMap::select_npclist(int16_t choice)
	{
		if (selected == choice)
			return;

		if (selected >= 0 && selected < listNpc_names.size())
			listNpc_names[selected].change_color(Color::Name::WHITE);

		if (choice > listNpc_names.size() || choice < 0)
		{
			selected = -1;
		}
		else
		{
			selected = choice != selected ? choice : -1;

			if (selected >= 0)
				listNpc_names[selected].change_color(Color::Name::BLACK);
		}
	}
}