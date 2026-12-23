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
#include "UIWorldMap.h"

#include <cstdlib>

#include "UISoftKey.h"
#include "UIMiniMap.h"
#include "UINotice.h"

#include "../UI.h"

#include "../../Character/PartyModel.h"
#include "../KeyAction.h"
#include "../../Constants.h"
#include "../../Gameplay/Stage.h"
#include "../../IO/Components/MapleButton.h"
#include "../../Net/Packets/GameplayPackets.h"
#include "../../Net/Packets/MiscOutPackets.h"
#include "../../Net/Packets/MessagingPackets.h"
#include "../../Util/Locale.h"
#include "../../Util/Misc.h"
#include "../../Util/ResolutionTiers.h"
#include "../../Util/UiAssetResolve.h"

#include "../../MapleStory.h"

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace ms
{

	UIWorldMap::UIWorldMap() :
		UIDragElement<PosMAP>(),
		search_text_dim(Point<int16_t>(82, 14)),
		selected_map_id(0)
	{
		nl::node close = UiAssetResolve::close_btn();

		// window() 优先 UIWindow2：若现代根有 WorldMap 名但无 Border 九切片，会把
		// 带完整 Border 的 UIWindow.img 挡掉 → 键盘 W 开窗立刻 active=false。
		// 有 Border 才算可用；否则强制回落 legacy。
		nl::node WorldMap = UiAssetResolve::window("WorldMap");
		nl::node Border = WorldMap["Border"];

		if (!UiAssetResolve::usable(Border))
		{
			nl::node legacy = nl::nx::UI["UIWindow.img"]["WorldMap"];

			if (UiAssetResolve::usable(legacy["Border"]))
			{
				WorldMap = legacy;
				Border = legacy["Border"];
				UiAssetResolve::diag_once("worldmap border fallback",
					"UIWindow2 WorldMap lacks Border; using UIWindow.img/WorldMap");
			}
		}

		nl::node WorldMapSearch = WorldMap["WorldMapSearch"];

		if (!UiAssetResolve::usable(WorldMap) || !UiAssetResolve::usable(Border))
		{
			active = false;
			dimension = Point<int16_t>(0, 0);
			UiAssetResolve::diag_once("worldmap border", "UIWindow.img/WorldMap/Border missing");
			return;
		}

		nl::node backgrnd = WorldMapSearch["backgrnd"];
		nl::node MapHelper = nl::nx::Map["MapHelper.img"]["worldMap"];

		cur_pos = MapHelper["curPos"];
		party_pos = MapHelper["partyPos"]; // 队友点位（095 SetWorldMap SP_2317 partyPos 同款）

		for (size_t i = 0; i < MAPSPOT_TYPE_MAX; i++)
			npc_pos[i] = MapHelper["npcPos" + std::to_string(i)];

		// 任务标记图标（2B 快照包驱动）：本端无 QuestGuide/QuestMark，
		// 用 UIWindow.img/QuestIcon(0..9 十帧动画) 作"可接灯泡"；
		// Quest/notice1 作"可交付书"（缺帧时退化为不画，安全）。
		quest_bulb = Animation(nl::nx::UI["QuestIcon"]);
		quest_book = Animation(nl::nx::UI["Quest"]["notice1"]);

		// 大地图窗框：Border{0..7} 拼九切片（件→边框映射与算式见 evidence/w11-map/coords.md）。
		// 底图固定 640x470（WorldMap.img BaseImg），顶/底/侧带高宽从各 Border 件 WxH 推出。
		//
		// round96（P3 · corewindow/D10）083 对照：本端这套「由贴图件推导」与 083 的
		// 「外框硬编码」差 12x3，来源已坐实——
		//   083 `CWorldMapDlg::CreateWorldMapDlg @0x9eb366:139`
		//        `CDialog::CreateDlg(this, a2: 67, a3: 0, a4: 666, a5: 524, a6: 10, a7: 1, a8: 0)`
		//        → 外层 666x524；
		//   083 `CWorldMapDlg::OnCreate @0x9eb75b`
		//        `sub_9ECC4A(a1: 12, a2: 34, a3: 642, a4: 472)` → 内容区 (12,34) 642x472；
		//   本端 Backgrnd 640x470 + top 33 / bot 18 / side 7 → 654x521，内容 (7,33)。
		// 083 的 666 = 12 + 642 + 12、524 = 34 + 472 + 18，即两侧各留 12px 内边距；
		// 而 Border/3..4 实测仅 7px 宽，照搬硬编码会让贴图与内容之间留 5px 空隙（视觉破坏）。
		// 故本轮**不改几何**（`DECISIONS.md:101` 的 s9 布局优先口径不变），只把差值来源钉在这里；
		// 真要改须连同九切片重排一起做，真机对齐项见 PLT §55-3。
		const int16_t content_w = 640;
		const int16_t content_h = 470;
		const int16_t top_h = Texture(Border["0"]).height();   // 33
		const int16_t bot_h = Texture(Border["5"]).height();   // 18
		const int16_t side_w = Texture(Border["3"]).width();   // 7
		const int16_t tl_w = Texture(Border["0"]).width();     // 60
		const int16_t frame_w = content_w + side_w * 2;         // 654
		const int16_t frame_h = content_h + top_h + bot_h;      // 521
		const Point<int16_t> content_topleft(side_w, top_h);    // 底图左上角

		// topleft = 该件可见框左上角（屏幕相对窗口），按各件 origin 补偿。
		auto place = [&](const std::string& key, Point<int16_t> topleft, Point<int16_t> stretch)
		{
			nl::node piece = Border[key];

			if (!piece)
			{
				UiAssetResolve::diag_once("worldmap border " + key, "missing Border/" + key);
				return;
			}

			sprites.emplace_back(piece, DrawArgument(topleft + Texture(piece).get_origin(), stretch));
		};

		place("0", Point<int16_t>(0, 0), Point<int16_t>(0, 0));                               // 左上角
		place("1", Point<int16_t>(tl_w, 0), Point<int16_t>(frame_w - tl_w - side_w, 0));       // 上边
		place("2", Point<int16_t>(frame_w - side_w, 0), Point<int16_t>(0, 0));                 // 右上角
		place("3", Point<int16_t>(0, top_h), Point<int16_t>(0, content_h));                    // 左边
		place("4", Point<int16_t>(frame_w - side_w, top_h), Point<int16_t>(0, content_h));     // 右边
		place("5", Point<int16_t>(0, frame_h - bot_h), Point<int16_t>(0, 0));                  // 左下角
		place("6", Point<int16_t>(side_w, frame_h - bot_h), Point<int16_t>(content_w, 0));     // 下边
		place("7", Point<int16_t>(frame_w - side_w, frame_h - bot_h), Point<int16_t>(0, 0));   // 右下角

		search_background = backgrnd;
		search_notice = WorldMapSearch["notice"];

		// 192 原生搜索结果行：field/mob/npc 各有 mouseOverBase(115x13) + icon(11x11)。
		// origin 归零，按白名单区左上坐标排布，避免「下拉条」漂到输入框右下。
		const char* result_keys[3] = { "resultField", "resultMob", "resultNpc" };
		for (uint8_t i = 0; i < 3; i++)
		{
			nl::node row = WorldMapSearch[result_keys[i]];
			if (row)
			{
				result_row_bg[i] = row["mouseOverBase"];
				result_row_icon[i] = row["icon"];
				if (result_row_bg[i].is_valid())
				{
					Point<int16_t> o = result_row_bg[i].get_origin();
					if (o.x() || o.y())
						result_row_bg[i].shift(o);
				}
				if (result_row_icon[i].is_valid())
				{
					Point<int16_t> o = result_row_icon[i].get_origin();
					if (o.x() || o.y())
						result_row_icon[i].shift(o);
				}
			}
		}

		// 两侧把手箭头：复用原生 Basic.img/BtHide 的 normal 帧（13x12 黄绿底白左箭头）。
		// BtHide 是按钮容器（normal/mouseOver/pressed 子帧），必须取到 bitmap 帧，
		// 直接 Texture(容器) 会 is_valid()==false 导致箭头不渲染。
		collapse_arrow = nl::nx::UI["Basic.img"]["BtHide"]["normal"]["0"];

		bg_dimensions = Point<int16_t>(frame_w, frame_h);
		bg_search_dimensions = search_background.get_dimensions();

		int16_t bg_dimensions_x = bg_dimensions.x();
		int16_t bg_search_dimensions_x = bg_search_dimensions.x();

		background_dimensions = Point<int16_t>(bg_dimensions_x, 0);

		base_position = content_topleft;
		// base_img 还没加载时先退化成画布左上角，update_world() 会补上底图 origin。
		base_anchor = content_topleft;

		Point<int16_t> close_dimensions = Point<int16_t>(bg_dimensions_x - 22, 4);

		if (close)
			buttons[Buttons::BT_CLOSE] = std::make_unique<MapleButton>(close, close_dimensions);
		if (WorldMap["BtSearch"])
			buttons[Buttons::BT_SEARCH] = std::make_unique<MapleButton>(WorldMap["BtSearch"]);
		if (WorldMap["BtAutoFly_1"])
			buttons[Buttons::BT_AUTOFLY] = std::make_unique<MapleButton>(WorldMap["BtAutoFly_1"]);
		if (WorldMap["BtNaviRegister"])
			buttons[Buttons::BT_NAVIREG] = std::make_unique<MapleButton>(WorldMap["BtNaviRegister"]);
		if (close)
			buttons[Buttons::BT_SEARCH_CLOSE] = std::make_unique<MapleButton>(close, close_dimensions + Point<int16_t>(bg_search_dimensions_x, 0));
		if (WorldMapSearch["BtAllsearch"])
			buttons[Buttons::BT_ALLSEARCH] = std::make_unique<MapleButton>(WorldMapSearch["BtAllsearch"], background_dimensions);

		int16_t search_limit = 8;

		search_text = Textfield(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, Rectangle<int16_t>(get_search_pos(), get_search_pos() + search_text_dim), search_limit);
		// 2026-11-28 二次修正「输入框文字/竖线仍偏下」：
		// 用户 18:27 实拍像素测量：白框体 y≈20..40，文字墨迹 y≈35..48、竖线 y≈40..54
		// ——文字贴框底、竖线掉出框外。bounds.y=25 固定，A11M ink_offset 较大，
		// text_shift=4 时墨迹中心≈41.5，需上移约 10px 才居中（目标中心≈31）。
		// 故 text_shift 由 4 改为 -6：墨迹中心≈31、竖线起笔≈30，均落在框内居中。
		search_text.set_text_shift(Point<int16_t>(0, -6));
		// 地图名检索支持中文：开启系统 IME（focus_textfield 据此启动 SDL 文本输入）。
		search_text.set_accept_unicode(true);
		// 回车搜索：输入框聚焦时按键被 focused 元素拦截，UIWorldMap::send_key 收不到；
		// 正道是 Textfield 的 RETURN → onreturn 回调（Keyboard.cpp 回车映射为
		// KeyAction::RETURN=62，不是字面 13）。BtAllsearch 按钮仍走 submit_native_search。
		search_text.set_enter_callback([this](std::string) {
			submit_native_search();
		});

		mob_panel.set_select_callback([this](int32_t mob_id)
		{
			on_mob_selected(mob_id);
		});
		mob_panel.set_content_height(bg_dimensions.y());
		// 用户决策：移除自定义右侧搜索面板，改用 192 原生搜索轨（WorldMapSearch）。
		// 面板数据逻辑保留作 fallback/内部选中，但不再显示与接收输入。
		map_search_panel.set_visible(false);
		map_search_panel.set_content_height(bg_dimensions.y());
		map_search_panel.set_select_callback([this](int32_t id)
		{
			select_map_spot(id);
		});
		// todo 8：双击结果行 = 跳到该图所属分区并选中它。
		map_search_panel.set_doubleclick_handler([this](int32_t id)
		{
			jump_to_map_region(id);
		});

		if (kUseMapInfoPanel)
		{
			info_panel.set_select_callback([this](int32_t mob_id)
			{
				on_mob_selected(mob_id);
			});
			info_panel.set_content_height(bg_dimensions.y());
		}

		// 旧 WorldMapSearch 轨在本 v83 包缺素材（backgrnd 为空）→ 默认隐藏，避免右侧漂浮无框搜索文字；
		// 搜索改由新 UIMapSearchPanel 接管。素材齐备时仍按原生启用旧轨。
		set_search(search_background.is_valid());

		// 083 HitTest @0x9eb9b2：a3 > 0x18(24) 为客户区，否则标题栏。
		// 本端 dragarea.y 即可拖拽的标题栏高度，对齐 0x18=24。
		dragarea = Point<int16_t>(bg_dimensions_x, 0x18);

		// 首次打开（未拖动过）按视口居中，避免固定默认坐标在大窗口下偏左上。
		center_if_position_unset(bg_dimensions);

		// Center 策略：1280×720 保留 PosMAP 绝对读数；其它档位视口居中。
		set_layout_policy(LayoutPolicy::Center);
		if (Constants::Constants::get().get_viewwidth() != ResolutionTiers::LOGIN_W
			|| Constants::Constants::get().get_viewheight() != ResolutionTiers::LOGIN_H)
			center_on_screen();

		// 083 原生打开世界地图 = 总图 WorldMap.img（所有大区 spot + MapLink）。
		// W 开窗走 emplace（构造后直接 active），不经过 toggle_active；
		// 必须在构造末尾加载总图，并把 mapid 设为当前地图，避免首帧 update() 的
		// `if (mid != mapid)` 用 user_map（角色所在分区）覆盖总图。
		mapid = Stage::get().get_mapid();
		update_world("WorldMap");
	}

	void UIWorldMap::update_screen(int16_t new_width, int16_t new_height)
	{
		UIElement::update_screen(new_width, new_height);
		ensure_panels_on_screen();
	}

	void UIWorldMap::draw(float alpha) const
	{
		if (mob_panel.is_visible())
			mob_panel.draw(alpha);

		if (kUseMapInfoPanel && left_expand > 0.001f && info_panel.is_visible())
			info_panel.draw(alpha);

		if (right_expand > 0.001f && map_search_panel.is_visible())
			map_search_panel.draw(alpha);

		UIElement::draw_sprites(alpha);

		if (search)
		{
			search_background.draw(position + background_dimensions);
			// notice 是空结果占位（origin=-28,-221 相对搜索轨锚点居中）；
			// 有结果时隐藏，避免与列表叠在一起。
			if (native_results.empty())
				search_notice.draw(position + background_dimensions);
			// 竖杠对齐：draw 不再用硬编码 -5（那是旧的木牌基线补偿，与本端
			// 原生搜索轨槽不符，光标竖杠明显偏高）；与 update 统一的锚点由
			// Textfield 内部 bounds + text_shift 决定，这里只传零偏移。
			search_text.draw(Point<int16_t>(0, 0));

			// 结果列表画在搜索轨白框内容区内（非输入框旁下拉）。
			Point<int16_t> result_origin = get_native_result_origin();
			const uint8_t row_max = native_row_max();
			uint8_t shown = 0;
			for (size_t i = native_result_offset; i < native_results.size() && shown < row_max; i++, shown++)
			{
				const SearchRow& row = native_results[i];
				Point<int16_t> rowpos = result_origin + Point<int16_t>(0, shown * NATIVE_ROW_H);
				uint8_t kind = row.kind < 3 ? row.kind : 0;
				if (native_hover_row == static_cast<int16_t>(shown) && result_row_bg[kind].is_valid())
					result_row_bg[kind].draw(rowpos);
				if (result_row_icon[kind].is_valid())
					result_row_icon[kind].draw(rowpos + Point<int16_t>(1, (NATIVE_ROW_H - result_row_icon[kind].height()) / 2));
				// 文字墨迹在行内垂直居中（Text::draw 传基线，中文行高≈13，
				// 旧代码 draw(rowpos+14,0) 让文字压到下一行 → 重叠）。
				// 2026-11-28：maxwidth=104 会让较长地图名【折行】，两行挤进 18px 行距
				// → 视觉重叠/模糊（用户 mp4 反馈）。改为 0 不折行。
				// 超宽行跑马灯：按 UTF-8 字符滚动取子串，保证长名能看全且不溢出框外。
				const int16_t VIS_W = 100; // 缩进14后可用宽度，不超框右缘
				Text full(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, row.label, 0);
				std::string shown_text = row.label;
				if (full.width() > VIS_W)
				{
					// UTF-8 字符边界表（跳过 0x80-0xBF 续字节）
					std::vector<size_t> bounds;
					for (size_t k = 0; k < row.label.size(); ++k)
						if ((static_cast<unsigned char>(row.label[k]) & 0xC0) != 0x80)
							bounds.push_back(k);
					bounds.push_back(row.label.size());
					const size_t nchars = bounds.size() > 0 ? bounds.size() - 1 : 0;
					if (nchars > 0)
					{
						// 每 55ms 前进一个字符，走完一圈再来（含末尾停顿）
						static const auto t0 = std::chrono::steady_clock::now();
						const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
							std::chrono::steady_clock::now() - t0).count();
						const size_t cycle = nchars + 6; // +6 帧停顿
						const size_t head = static_cast<size_t>((ms / 55) % cycle);
						if (head < nchars)
						{
							// 从 head 开始累加字符直到接近 VIS_W
							size_t end = head;
							int16_t w = 0;
							while (end < nchars)
							{
								std::string one(row.label, bounds[end], bounds[end + 1] - bounds[end]);
								Text probe(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, one, 0);
								if (w + probe.width() > VIS_W)
									break;
								w += probe.width();
								++end;
							}
							if (end > head)
								shown_text = row.label.substr(bounds[head], bounds[end] - bounds[head]);
						}
					}
				}
				Text label(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::BLACK, shown_text, 0);
				const int16_t ink_top = rowpos.y() + (NATIVE_ROW_H - label.height()) / 2;
				label.draw(Point<int16_t>(rowpos.x() + 14, label.y_for_ink_top(ink_top)));
			}
		}

		// 底图本身带 origin (320, 235)，加回 origin 才能把可见左上角落在 base_position。
		base_img.draw(position + base_position + base_img.get_origin());

		// 收起/展开箭头：仅左侧保留（左信息面板在用）。右侧搜索面板已移除，
		// 右箭头是无功能孤儿控件 → 用户 2026-11-21 要求删除。
		draw_tab(get_left_tab_rect(), left_state, true);

		if (link_images.size() > 0)
		{
			for (auto& iter : buttons)
			{
				if (const auto button = iter.second.get())
				{
					if (iter.first >= Buttons::BT_LINK0 && button->get_state() == Button::State::MOUSEOVER)
					{
						if (link_images.find(iter.first) != link_images.end())
						{
							link_images.at(iter.first).draw(position + base_anchor);
							break;
						}
					}
				}
			}
		}

		// 083 Draw 绘制选中 spot 的 path 位图（路线示意）。
		// 之前基于错误注释「083 不画 path」删除了它——worldmap-anchor.md:94/117 实证 083 画 path。
		if (show_path_img && path_img.is_valid())
			path_img.draw(position + base_anchor);

		// 高亮绘制 helper：2026-11-28 修复「自己的拼图高亮成别人的地图」。
		// 一个地图号会出现在多个 spot 的 mapNo 里，按 map_id 反查会画到 WZ 顺序
		// 靠前的错误 spot；改为点击时直接记录 spot 下标，优先高亮该 spot。
		// 083 Draw @0x9ebe24：高亮画的是 spot 条目 [10] 的 WZ canvas（贴图），
		// 不是 ColorBox 自造色块。该 canvas 由 SetWorldMap 按 type 从 MapHelper/worldMap
		// 系列加载（sub_9ECE30/9ECF85 未导出，133函数表外）。
		// 本端严格用 WZ 的 spot marker 贴图放大重绘作为高亮，不引入任何自造几何色块。
		auto draw_highlight = [&](const MapSpot& spot, Point<int16_t> spot_pos) {
			// 083 一手校准（worldmap-anchor.md:96,121）：黄色选中光晕「正好框住那颗点位贴图」，
			// 判定区 = 选中光晕区 = marker 可见框外扩 4，两者自洽。
			// 对应 083 Draw @0x9ebe42 的 spot[10] 高亮（本端 WZ 无独立高亮 canvas，
			// 按此规格用 ColorBox 画黄框套住 marker 可见框）。
			Point<int16_t> mdim = spot.marker.get_dimensions();
			Point<int16_t> hb = spot_pos - spot.marker.get_origin();
			ColorBox glow(mdim.x() + 12, mdim.y() + 12, Color::Name::YELLOW, 0.35f);
			ColorBox ring(mdim.x() + 6, mdim.y() + 6, Color::Name::YELLOW, 0.6f);
			glow.draw(hb - Point<int16_t>(6, 6));
			ring.draw(hb - Point<int16_t>(3, 3));
		};

		for (size_t si = 0; si < map_spots.size(); ++si)
		{
			auto& spot = map_spots[si];
			// spot 存的是「点位锚点」：marker 贴图以自己的 origin 落在这个点上。
			Point<int16_t> spot_pos = spot.first + position + base_anchor;

			// 只高亮鼠标真正 hover / 点击的确切 spot，绝不按 map_id 反查。
			// 旧实现有「direct<0 时按 selected_map_id 反查」分支：一个 map_id 常在多个
			// spot 的 mapNo 里 → 反查到 WZ 顺序靠前的冰峰雪域，导致 hover 玩具城却高亮冰峰雪域。
			// 已彻底删除该反查，高亮只跟随确切命中的 spot。
			// 高亮锁定 tooltip 当前显示的 spot：鼠标移到 tooltip 弹窗上会误命中下方 spot，
			// 若用实时 hover_spot_index 会导致「tooltip 玩具城、高亮地球防御本部」。
			int16_t direct = tooltip_spot_index >= 0 ? tooltip_spot_index
				: (hover_spot_index >= 0 ? hover_spot_index : selected_spot_index);
			spot.second.marker.draw(spot_pos);
			// 083 Draw @0x9ebe24：高亮画在普通 marker 之后，不被盖住。
			if (direct == static_cast<int16_t>(si))
			{
				draw_highlight(spot.second, spot_pos);
			}
		}

		// 队友点位（095 SetWorldMap SP_2317 partyPos 同款）：读 PartyModel 常驻 mapid，
		// 定位到队员所在地图的 spot 上（地图粒度，服务端不下发地图内 x/y）。
		{
			const auto& party = PartyModel::get().data();
			for (const auto& member : party.members)
			{
				if (!member.online || member.mapid <= 0)
					continue;
				for (const auto& spot : map_spots)
				{
					bool hit = false;
					for (int32_t id : spot.second.map_ids)
						if (id == member.mapid) { hit = true; break; }
					if (hit)
					{
						party_pos.draw(spot.first + position + base_anchor, alpha);
						break;
					}
				}
			}
		}

		// 任务标记（2B 快照包 0x17C）：可接=灯泡动画、可交付=书图标，常驻显示。
		for (const auto& mark : map_quest_marks)
		{
			if (!mark.can_accept && !mark.can_complete)
				continue;
			for (const auto& spot : map_spots)
			{
				bool hit = false;
				for (int32_t id : spot.second.map_ids)
					if (id == mark.mapid) { hit = true; break; }
				if (!hit)
					continue;
				Point<int16_t> mp = spot.first + position + base_anchor;
				if (mark.can_accept)
					quest_bulb.draw(mp, alpha);
				else if (mark.can_complete)
					quest_book.draw(mp, alpha);
				break;
			}
		}

		bool found = false;

		if (!found)
		{
			for (auto spot : map_spots)
			{
				for (auto map_id : spot.second.map_ids)
				{
					if (map_id == mapid)
					{
						found = true;
						// 2026-11-26 闪退守卫：MapList/type 来自 WZ，npc_pos 数组只有
						// MAPSPOT_TYPE_MAX(4) 项。type>=4 时原代码直接越界写读 →
						// 未定义行为/堆损坏（用户报「大地图打开闪退」）。越界时退化为
						// 只画 cur_pos，不画 npc 标记，保证开窗不崩。
						if (spot.second.type < MAPSPOT_TYPE_MAX)
							npc_pos[spot.second.type].draw(spot.first + position + base_anchor, alpha);
						cur_pos.draw(spot.first + position + base_anchor, alpha);
						break;
					}
				}

				if (found)
					break;
			}
		}

		// 在线玩家已改由悬浮 tooltip 的 Players 分区呈现（见 send_cursor / MapTooltip::set_players），
		// 不再在底图右上固定层绘制，避免与 tooltip 双绘重叠。

		// 083 SetWorldMapDeeper 子图下钻浮层：多地图 spot 的子地图选择列表。
		if (sub_visible && !sub_entries.empty())
		{
			Rectangle<int16_t> sb = sub_bounds();
			ColorBox(sb.width(), sb.height(), Color::Name::BLACK, 0.85f).draw(DrawArgument(sb.get_left_top()));
			Text(Text::Font::A11M, Text::Alignment::LEFT, Color::Name::YELLOW,
				Locale::text("uiworldmap.submap_title")).draw(Point<int16_t>(sb.left() + 8, sb.top() + 4));
			for (size_t i = 0; i < sub_entries.size(); i++)
			{
				const SubEntry& e = sub_entries[i];
				int16_t y = sb.top() + 22 + static_cast<int16_t>(i) * 18;
				e.label.draw(Point<int16_t>(sb.left() + 10, y));
			}
		}

		UIElement::draw_buttons(alpha);
	}

	void UIWorldMap::update()
	{
		int32_t mid = Stage::get().get_mapid();

		if (mid != mapid)
		{
			mapid = mid;

			// 分区名 = "WorldMap" + 3 位 prefix（WorldMap000/010/050…）。旧代码
			// "WorldMap0"+prefix 对 prefix=0/2/5/55 拼成 WorldMap00/02/05/055 全错，
			// 静默回落到 WorldMap.img（副本/跨大陆地图显示不对的根因之一）。
			const int32_t prefix = static_cast<int32_t>(mapid / 10000000);
			std::ostringstream poss;
			poss << "WorldMap" << std::setw(3) << std::setfill('0') << prefix;
			user_map = poss.str();

			update_world(user_map);

			// 任务标记快照（2B 0x17C→请求 0x11E）：切到新分区按 prefix 请求一次，
			// 去重靠 quests_req_region，避免每帧发包。
			if (active && quests_req_region != prefix)
			{
				quests_req_region = prefix;
				WorldMapQuestMarksRequestPacket(prefix).dispatch();
				LOG(LOG_DEBUG, "[UIWorldMap] quest marks request prefix=" << prefix);
			}
		}

		search_text.update(get_search_pos(), search_text_dim);

		for (size_t i = 0; i < MAPSPOT_TYPE_MAX; i++)
			npc_pos[i].update(1);
		party_pos.update(1);
		quest_bulb.update(1);
		quest_book.update(1);

		cur_pos.update();

		sync_side_panels();
		advance_side(left_expand, left_state);
		advance_side(right_expand, right_state);
		layout_panels();
		mob_panel.update();
		map_search_panel.update();
		info_panel.update();

		UIElement::update();
	}

	void UIWorldMap::toggle_active()
	{
		UIElement::toggle_active();

		if (!active)
		{
			clear_side_panels();
			set_search(true);
			// 与构造一致：打开显示总图 WorldMap.img；mapid 同步当前值避免 update() 覆盖。
			mapid = Stage::get().get_mapid();
			update_world("WorldMap");
		}
		else
		{
			// 打开大地图：清 quest 请求去重，让 update() 按当前分区重新拉一次快照。
			quests_req_region = -1;
			// 打开大地图：默认两侧收起，纯看地图更干净（低分辨率也不会被挤爆）。
			left_state = SideState::COLLAPSED;
			right_state = SideState::COLLAPSED;
			left_expand = 0.0f;
			right_expand = 0.0f;
			left_pinned = false;
			right_pinned = false;
			layout_panels();
		}
	}

	void UIWorldMap::shallower()
	{
		// 083 SetWorldMapShallower @0x9ee507：优先从层级栈弹回上一级（支持多级下钻）。
		if (!map_level_stack.empty())
		{
			std::string back = map_level_stack.back();
			map_level_stack.pop_back();
			Sound(Sound::Name::SELECTMAP).play();
			clear_side_panels();
			update_world(back);
		}
		else if (parent_map != "")
		{
			Sound(Sound::Name::SELECTMAP).play();
			clear_side_panels();
			update_world(parent_map);
		}
		else
		{
			clear_side_panels();
			toggle_active();
			update_world(user_map);
		}
	}

	void UIWorldMap::rightclick(Point<int16_t>)
	{
		// 083 OnMouseButton @0x9ee6f3：a2==517（右键）→ SetWorldMapShallower。
		if (active)
			shallower();
	}

	void UIWorldMap::send_key(int32_t keycode, bool pressed, bool escape)
	{
		if (pressed && escape)
		{
			// 083 SetWorldMapShallower：子图浮层打开时，Esc 先返回（关闭浮层）。
			if (sub_visible)
			{
				sub_visible = false;
				sub_entries.clear();
				return;
			}
			if (search)
			{
				set_search(false);
			}
			else
			{
				shallower();
			}
			return;
		}
		if (!pressed) return;
		if (keycode == 'S' || keycode == 's' || keycode == 'F' || keycode == 'f')
		{
			set_search(true);
			if (selected_map_id != 0) {
				request_teleport(selected_map_id);
				LOG(LOG_DEBUG, "UIWorldMap: SoftKey teleport selected=" << selected_map_id);
			} else {
				
			}
		}
		else if (keycode == 'T' || keycode == 't' || keycode == KeyAction::Id::RETURN)
		{
			// 搜索轨开启且输入框有内容时，回车/RETURN 提交原生搜索；否则仍是传送。
			// （输入框聚焦时走 set_enter_callback 回调，这里覆盖非聚焦场景；
			//  KeyAction::RETURN=62，旧代码写 13 永远不命中 → 回车无效。）
			if (search && !search_text.get_text().empty())
			{
				submit_native_search();
				return;
			}
			if (selected_map_id != 0)
			{
				request_teleport(selected_map_id);
				LOG(LOG_DEBUG, "UIWorldMap: teleport selected=" << selected_map_id);
			}
		}
		else if (keycode == 'M' || keycode == 'm')
		{
			auto mm = UI::get().get_element<UIMiniMap>();
			if (!mm)
				mm = UI::get().emplace<UIMiniMap>(Stage::get().get_player().get_stats());
			else if (!mm->is_active())
				mm->makeactive();
		}
		else if (keycode == 'X' || keycode == 'x')
		{
			toggle_left();
		}
		else if (keycode == 'P' || keycode == 'p')
		{
			set_search(!search);
			toggle_right();
		}
		else if (keycode == 'L' || keycode == 'l')
		{
			int32_t mid = selected_map_id;
			if (mid <= 0)
				mid = Stage::get().get_mapid();
			if (mid > 0) {
				WorldMapPlayersPacket(mid).dispatch();
				LOG(LOG_DEBUG, "UIWorldMap: Players map=" << mid);
			} else {
				
			}
		}
	}

	void UIWorldMap::send_scroll(double yoffset)
	{
		// 左侧信息面板不是 UIElement，收不到 UIStateGame::send_scroll 广播；
		// 由本窗（唯一宿主）按光标门控转发给它的怪物/掉落双 slider。
		if (kUseMapInfoPanel && info_panel.is_visible()
			&& info_panel.get_bounds().contains(UI::get().get_cursor_position()))
		{
			info_panel.send_scroll(yoffset);
		}
	}

	UIElement::Type UIWorldMap::get_type() const
	{
		return TYPE;
	}

	bool UIWorldMap::is_in_range(Point<int16_t> cursor_position) const
	{
		if (UIElement::is_in_range(cursor_position))
			return true;

		if (mob_panel.is_visible() && mob_panel.get_bounds().contains(cursor_position))
			return true;

		if (kUseMapInfoPanel && info_panel.is_visible() && info_panel.get_bounds().contains(cursor_position))
			return true;

		if (map_search_panel.is_visible() && map_search_panel.get_bounds().contains(cursor_position))
			return true;

		// 左侧收起/展开把手（右箭头已按用户要求删除）并入命中区，
		// 否则 get_front 派发不到本元素 → 点击把手变成「点击窗外」（地图失活/穿透）。
		if (get_left_tab_rect().contains(cursor_position))
			return true;

		return false;
	}

	Button::State UIWorldMap::button_pressed(uint16_t buttonid)
	{
		if (buttonid >= Buttons::BT_LINK0)
		{
			// 083 SetWorldMapDeeper：用 link 条目的 linkMap 分区名进入子分区（无 mapid 除法）。
			// 压入「当前实际显示的分区」而非恒定的 user_map，供 Shallower 逐级回退。
			Sound(Sound::Name::SELECTMAP).play();
			map_level_stack.push_back(current_map);
			clear_side_panels();
			update_world(link_maps[buttonid]);

			return Button::State::IDENTITY;
		}

		switch (buttonid)
		{
			case Buttons::BT_CLOSE:
				clear_side_panels();
				deactivate();
				return Button::State::NORMAL;
			case Buttons::BT_SEARCH:
				set_search(!search);
				return Button::State::NORMAL;
			case Buttons::BT_SEARCH_CLOSE:
				set_search(false);
				return Button::State::NORMAL;
			case Buttons::BT_ALLSEARCH:
				submit_native_search();
				return Button::State::NORMAL;
			case Buttons::BT_AUTOFLY:
				Sound(Sound::Name::BUTTONCLICK).play();
				autofly_to_selected();
				return Button::State::NORMAL;
			case Buttons::BT_NAVIREG:
				Sound(Sound::Name::BUTTONCLICK).play();
				toggle_navi_register();
				return Button::State::NORMAL;
			default:
				return Button::State::DISABLED;
		}
	}

	void UIWorldMap::remove_cursor()
	{
		UIDragElement::remove_cursor();

		UI::get().clear_tooltip(Tooltip::Parent::WORLDMAP);

		show_path_img = false;
		hover_spot_index = -1;
		tooltip_spot_index = -1;
		mob_panel.remove_cursor();
		map_search_panel.remove_cursor();

		if (kUseMapInfoPanel)
			info_panel.remove_cursor();
	}

	Cursor::State UIWorldMap::send_cursor(bool clicked, Point<int16_t> cursorpos)
	{
		// 注意：不要在此处无条件清 hover_spot_index。
		// 光标移到侧栏/tooltip 上会提前 return，若在此清掉，draw 高亮会回退到
		// 残留的 selected_spot_index（冰峰雪域），而 tooltip 仍是刚 hover 的玩具城
		// → 出现「tooltip 玩具城、高亮冰峰雪域」。只在下面真正未命中 spot 时清。

		// 083 Deeper 子图浮层：优先处理点击（在 spot/面板之前）。
		if (sub_visible)
		{
			Rectangle<int16_t> sb = sub_bounds();
			if (sb.contains(cursorpos))
			{
				for (size_t i = 0; i < sub_entries.size(); i++)
				{
					int16_t y = sb.top() + 22 + static_cast<int16_t>(i) * 18;
					Rectangle<int16_t> row(sb.left() + 6, sb.right() - 6, y, y + 18);
					if (row.contains(cursorpos))
					{
						if (clicked)
						{
							int32_t target = sub_entries[i].mapid;
							sub_visible = false;
							sub_entries.clear();
							select_map_spot(target);
						}
						return clicked ? Cursor::State::CLICKING : Cursor::State::CANCLICK;
					}
				}
				return Cursor::State::IDLE;
			}
			// 点击浮层外 → 关闭（Shallower 语义），本次点击不再触发 spot 选中。
			if (clicked)
			{
				sub_visible = false;
				sub_entries.clear();
				return Cursor::State::CLICKING;
			}
		}

		// 左侧把手：悬停显示 tip，点击切换收起/展开。右侧箭头已删除（无功能孤儿控件）。
		const Rectangle<int16_t> ltab = get_left_tab_rect();

		if (ltab.contains(cursorpos))
		{
			// 展开/收起态给不同提示。
			const bool expanded_like = (left_state == SideState::EXPANDING || left_state == SideState::EXPANDED);
			UI::get().show_text(Tooltip::Parent::WORLDMAP,
				expanded_like ? Locale::text("uiworldmap.558") : Locale::text("uiworldmap.557"));

			if (clicked)
				toggle_left();

			return clicked ? Cursor::State::CLICKING : Cursor::State::CANCLICK;
		}

		if (mob_panel.is_visible())
		{
			Cursor::State mob_state = mob_panel.send_cursor(clicked, cursorpos);

			if (mob_state != Cursor::State::IDLE || mob_panel.get_bounds().contains(cursorpos))
				return mob_state == Cursor::State::IDLE ? Cursor::State::IDLE : mob_state;
		}

		if (kUseMapInfoPanel && info_panel.is_visible())
		{
			Cursor::State info_state = info_panel.send_cursor(clicked, cursorpos);

			if (info_state != Cursor::State::IDLE || info_panel.get_bounds().contains(cursorpos))
				return info_state == Cursor::State::IDLE ? Cursor::State::IDLE : info_state;
		}

		if (map_search_panel.is_visible())
		{
			Cursor::State search_state = map_search_panel.send_cursor(clicked, cursorpos);

			if (search_state != Cursor::State::IDLE || map_search_panel.get_bounds().contains(cursorpos))
				return search_state == Cursor::State::IDLE ? Cursor::State::IDLE : search_state;
		}

		// 192 原生搜索结果行命中：悬停高亮 + 点击选中该图。
		native_hover_row = -1;
		if (search && !native_results.empty())
		{
			Point<int16_t> result_origin = get_native_result_origin();
			const uint8_t row_max = native_row_max();
			for (uint8_t i = 0; i < row_max && native_result_offset + i < native_results.size(); i++)
			{
				Rectangle<int16_t> rb(result_origin + Point<int16_t>(0, i * NATIVE_ROW_H),
					result_origin + Point<int16_t>(120, (i + 1) * NATIVE_ROW_H));
				if (rb.contains(cursorpos))
				{
					native_hover_row = static_cast<int16_t>(i);
					if (clicked)
						on_native_result_selected(native_results[native_result_offset + i]);
					return clicked ? Cursor::State::CLICKING : Cursor::State::CANCLICK;
				}
			}
		}

		if (Cursor::State new_state = search_text.send_cursor(cursorpos, clicked))
			return new_state;

		show_path_img = false;

		// 083 CWorldMapDlg::CheckSpotInfo@0x9edd67 权威判据（angel-map-decompile.json 逐行确认）：
		//   dx = abs(spot.x - cursor.x + 13); dy = abs(spot.y - (cursor.y - 35));
		//   tol = marker宽度 / 3 (sub_40B920(*v10)/3)；命中 dx<=tol && dy<=tol。
		// spot[0]/spot[1] 是标记中心锚点；+13/-35 是 083 窗口边框补偿（本端 cursor 已在窗口内，不需补偿）。
		size_t best_spot = map_spots.size();
		// 083 CheckSpotInfo @0x9edf27：首个命中即 break（不做距离比较）。
		for (size_t spi = 0; spi < map_spots.size(); ++spi)
		{
			auto& path = map_spots[spi];
			// 本端 spot 值(path.first)已是最终锚点（WZ vector 已含 shape origin）；
			// 真机验证：再叠加 marker.origin 会使命中偏移、点不中，故不重复补偿。
			Point<int16_t> mdim = path.second.marker.get_dimensions();
			Point<int16_t> anchor = path.first + position + base_anchor;
			// 083 CheckSpotInfo @0x9ede0b：tol = spot canvas 宽 / 3（下限 12 保证可点）。
			int16_t tol = static_cast<int16_t>(mdim.x() / 3);
			if (tol < 12) tol = 12;
			int64_t dx = static_cast<int64_t>(std::abs(anchor.x() - cursorpos.x()));
			int64_t dy = static_cast<int64_t>(std::abs(anchor.y() - cursorpos.y()));
			if (dx > tol || dy > tol)
				continue;
			best_spot = spi;
			break; // 083 首命中即退出
		}

		// 命中最近的 spot 后，走原选中/高亮/tooltip 逻辑。
		if (best_spot < map_spots.size())
		{
			auto& path = map_spots[best_spot];

				// 记录 hover 命中的 spot，供 draw 高亮优先用（消除 map_id 反查歧义）。
			hover_spot_index = static_cast<int16_t>(best_spot);

			path_img = path.second.path;
			show_path_img = path_img.is_valid();

			// 2026-11-28 修复「点玩具城区域却选中天空之城」：
			// 一个 spot 的 mapNo 列表含多个地图（实测 MapList/0 同时含天空之城
			// 2000000 与金银岛 10000/20000/30000），旧代码固定取 map_ids[0]
			// → 命中该 spot 时永远选到列表首项，与视觉地名不符。
			// spot.title 就是该标记的地名（缺 title 时用 get_map_info_by_id().full_name，
			// 见 update_world :1136），故按 full_name 精确匹配出真正对应的地图号。
			int32_t spot_map_id = 0;
			if (!path.second.map_ids.empty())
			{
				spot_map_id = path.second.map_ids[0];
				if (!path.second.title.empty())
				{
					// title 可能是「描述:地名」或「地名:地名」（如 童话村:童话村），
					// 旧实现用 full_name == title 精确匹配必然失败 → 回退 map_ids[0]
					// （落在冰峰雪域等错误地图）。改为按 ':' 拆段，任一段与地图名相等即命中。
					std::vector<std::string> title_parts;
					std::stringstream tss(path.second.title);
					std::string seg;
					while (std::getline(tss, seg, ':'))
						if (!seg.empty()) title_parts.push_back(seg);

					bool matched = false;
					for (int32_t cand : path.second.map_ids)
					{
						NxHelper::Map::MapInfo info = NxHelper::Map::get_map_info_by_id(cand);
						for (const std::string& part : title_parts)
						{
							if (info.full_name == part || info.name == part || info.street_name == part)
							{
								spot_map_id = cand;
								matched = true;
								break;
							}
						}
						if (matched) break;
					}
				}
			}

			// 悬浮即按需请求该地图在线玩家（服务端 750ms 缓存 + hover 去重），
			// 数据回包后由 set_map_players 合并进 tooltip 的 Players 分区。
			if (spot_map_id > 0 && hover_req_mapid != spot_map_id)
			{
				hover_req_mapid = spot_map_id;
				WorldMapPlayersPacket(spot_map_id).dispatch();
			}

			// 仅当回包归属与悬浮地图一致时把玩家塞进 tooltip，避免显示上一张图的列表。
			std::vector<MapTooltipPlayer> tip_players;
			if (players_mapid == spot_map_id)
			{
				tip_players.reserve(map_players.size());
				for (const auto& p : map_players)
					tip_players.push_back(MapTooltipPlayer{ p.name, p.level, p.channel });
			}

			// 锁定 tooltip 对应的 spot，供 draw 高亮使用（与 tooltip 内容严格一致）。
			tooltip_spot_index = static_cast<int16_t>(best_spot);
			UI::get().show_map(Tooltip::Parent::WORLDMAP, path.second.title, path.second.description,
				spot_map_id, path.second.bolded, false, tip_players);

			if (clicked && spot_map_id != 0)
			{
				// 单击直接选中该地图（与双击一致，不弹子图列表）。
				selected_spot_index = static_cast<int16_t>(best_spot);
				select_map_spot(spot_map_id);
				return Cursor::State::CLICKING;
			}

			return clicked ? Cursor::State::CLICKING : Cursor::State::CANCLICK;
		}

		// 083 CheckLinkInfo：link 用像素 alpha 命中，不是矩形。
		// 像素命中 link → 自己处理下钻；落在 link 矩形但透明 → 吞掉（避免误进大区）；
		// 其他区域 → 交基类（关闭/搜索按钮）。
		int link_hit = link_pixel_hit(cursorpos);
		if (link_hit >= 0)
		{
			if (clicked)
				button_pressed(static_cast<uint16_t>(link_hit));
			return clicked ? Cursor::State::CLICKING : Cursor::State::CANCLICK;
		}
		for (const auto& kv : link_images)
		{
			const Texture& tex = kv.second;
			if (!tex.is_valid()) continue;
			Point<int16_t> tl = position + base_anchor - tex.get_origin();
			Rectangle<int16_t> rect(tl, tl + tex.get_dimensions());
			if (rect.contains(cursorpos))
				return Cursor::State::IDLE; // link 矩形内但像素透明 → 吞掉，不进大区
		}
		return UIDragElement::send_cursor(clicked, cursorpos);
	}

	void UIWorldMap::set_search(bool enable)
	{
		search = enable;

		if (auto it = buttons.find(Buttons::BT_SEARCH_CLOSE); it != buttons.end() && it->second)
			it->second->set_active(enable);
		if (auto it = buttons.find(Buttons::BT_ALLSEARCH); it != buttons.end() && it->second)
			it->second->set_active(enable);

		if (enable)
		{
			search_text.set_state(Textfield::State::NORMAL);
			dimension = bg_dimensions + Point<int16_t>(bg_search_dimensions.x(), 0);
		}
		else
		{
			search_text.set_state(Textfield::State::DISABLED);
			dimension = bg_dimensions;
			clear_native_search();
		}

		sync_side_panels();
	}

	void UIWorldMap::clear_native_search()
	{
		native_results.clear();
		native_result_offset = 0;
		native_hover_row = -1;
	}

	uint8_t UIWorldMap::native_row_max() const
	{
		// 白框内容区高度 → 可排行数（含行距），有余量防溢出底边。
		const int16_t area_h = RESULT_AREA_BOTTOM - RESULT_AREA_TOP;
		int16_t rows = static_cast<int16_t>(area_h / NATIVE_ROW_H);
		if (rows < 1)
			rows = 1;
		if (rows > 40)
			rows = 40; // search 结果本身也截断在 40
		return static_cast<uint8_t>(rows);
	}

	Point<int16_t> UIWorldMap::get_native_result_origin() const
	{
		// 搜索轨背板 147x537，origin(0,0)，白框内容区 x≈8..137 / y≈18..525。
		// 结果起点 = RESULT_AREA_TOP（用户 2026-11-22 红框标注 y≈86），缩进 10px
		// 进白框，保证结果行落在灰框内、不与输入行/标题重叠。
		// 2026-11-28：用户要求结果列表再往右一点。x 由 +10 → +18。
		return position + background_dimensions + Point<int16_t>(18, RESULT_AREA_TOP);
	}

	void UIWorldMap::submit_native_search()
	{
		// 192 原生轨统一检索：输入地图名/街名/怪物名/NPC 名 → 命中统一索引 → 结果行高亮。
		// kind 分流结果行图标：0=field 1=mob 2=npc（对齐 resultField/Mob/Npc 素材）。
		clear_native_search();

		std::string q = string_format::tolower(search_text.get_text());
		if (q.empty())
			return;

		static const auto& index = []() -> const std::vector<NxHelper::Map::MapSearchEntry>& {
			static const std::vector<NxHelper::Map::MapSearchEntry> data = NxHelper::Map::get_map_search_index();
			return data;
		}();

		// 2026-11-28 修复「重名地图多、搜不出怪物」：
		// index 按 kind 排序（地图 kind0 在前），原单轮遍历 + 40 条上限会被同类
		// 重名地图占满，怪物/NPC（kind1/2）永远排不进结果。
		// 改为：先精确匹配怪物/NPC 名（用户搜怪名时优先出怪），再补地图；
		// 同时按 (kind,label) 去重，避免同名地图刷屏。
		constexpr size_t RESULT_LIMIT = 40;
		std::unordered_set<std::string> seen_labels;
		auto try_push = [&](const NxHelper::Map::MapSearchEntry& e, bool life_first) {
			std::string nm = string_format::tolower(e.name);
			std::string st = string_format::tolower(e.street);
			if (nm.find(q) == std::string::npos && st.find(q) == std::string::npos)
				return;
			// life_first 轮只收怪物/NPC；地图轮只收地图。
			if ((e.kind != 0) != life_first)
				return;
			std::string label;
			if (e.kind == 0)
			{
				label = e.name.empty() ? e.street : e.name;
				if (!e.street.empty() && e.street != e.name)
					label += " - " + e.street;
			}
			else
			{
				label = e.name;
				label += (e.kind == 1) ? " (怪物)" : " (NPC)";
			}
			std::string key = std::to_string(e.kind) + "|" + label;
			if (!seen_labels.insert(key).second)
				return;
			native_results.push_back(SearchRow{ e.id, label, e.kind });
		};
		for (const auto& e : index)
		{
			try_push(e, true);
			if (native_results.size() >= RESULT_LIMIT)
				return;
		}
		for (const auto& e : index)
		{
			try_push(e, false);
			if (native_results.size() >= RESULT_LIMIT)
				return;
		}
	}

	int32_t UIWorldMap::resolve_spot_mapid(int32_t map_id) const
	{
		if (map_id <= 0)
			return map_id;

		// 精确命中：某 spot 的 map_ids 直接包含该 mapid。
		for (const auto& spot : map_spots)
			for (int32_t id : spot.second.map_ids)
				if (id == map_id)
					return map_id; // 已在 spot 里，直接用原 id

		// 近似命中：细分 mapid 不在任何 spot 的 mapNo 里（如 100040100），
		// 退而取同 prefix 的第一个 spot 的代表 mapid，供高亮/点位显示。
		// 若整个分区都没 spot，则返回原 id（至少左侧信息面板仍可用精确 id）。
		const int64_t prefix = static_cast<int64_t>(map_id / 10000000);
		for (const auto& spot : map_spots)
		{
			for (int32_t id : spot.second.map_ids)
			{
				if (static_cast<int64_t>(id / 10000000) == prefix)
					return id;
			}
		}
		return map_id;
	}

	void UIWorldMap::on_native_result_selected(const SearchRow& row)
	{
		if (row.kind == 0)
		{
			// 地图结果：搜索索引给的是细分 mapid，可能与 spot 的 mapNo 粒度不一致；
			// 反查到同分区 spot 的代表 id 做选中/高亮，左侧信息面板用同一个 id。
			selected_spot_index = -1; // 搜索结果无 spot，回退 map_id 反查
			select_map_spot(resolve_spot_mapid(row.mapid));
			return;
		}

		// 怪物/NPC 结果：反查其出现的地图 id，跳到该分区并选中点位，
		// 再让左侧信息面板显示该怪的掉落/属性。找不到栖地图时只做提示，
		// 不臆造行为（避免静默跳错图）。
		int32_t map_of = NxHelper::Map::find_map_of_life(row.mapid, row.kind);
		if (map_of <= 0)
		{
			UI::get().show_text(Tooltip::Parent::WORLDMAP,
				Locale::text("uiworldmap.search_life_nowhere"));
			LOG(LOG_WARN, "[UIWorldMap] search life id=" << row.mapid
				<< " kind=" << static_cast<int>(row.kind) << " has no map");
			return;
		}

		jump_to_map_region(map_of);
		selected_spot_index = -1; // 搜索结果无 spot，回退 map_id 反查
		select_map_spot(map_of);

		if (kUseMapInfoPanel && row.kind == 1)
		{
			// 怪物：联动左侧信息面板详情 + 拉掉落（与点选怪物行同路径）。
			info_panel.set_mob(row.mapid);
			if (!right_pinned)
				expand_right();
		}

		LOG(LOG_INFO, "[UIWorldMap] search life selected id=" << row.mapid
			<< " kind=" << static_cast<int>(row.kind) << " map=" << map_of);
	}

	void UIWorldMap::autofly_to_selected()
	{
		if (selected_map_id <= 0)
		{
			UI::get().show_text(Tooltip::Parent::WORLDMAP, Locale::text("uiworldmap.autofly_nosel"));
			return;
		}
		// 装饰级指路（1A）：选中点位的 path 位图已在 draw 中常亮（黄高亮=相邻点位），
		// 明确提示"路线示意，非自动寻路"，避免玩家误以为是 A→B 原生寻路。
		UI::get().show_text(Tooltip::Parent::WORLDMAP, Locale::text("uiworldmap.autofly_route"));
		// 192「可以自动飞行」在当前技术栈以 !mapwarp 完成到达（服务端 MapWarpCommand）。
		request_teleport(selected_map_id);
	}

	void UIWorldMap::toggle_navi_register()
	{
		if (selected_map_id <= 0)
		{
			UI::get().show_text(Tooltip::Parent::WORLDMAP, Locale::text("uiworldmap.navireg_nosel"));
			return;
		}
		auto it = std::find(registered_maps.begin(), registered_maps.end(), selected_map_id);
		if (it != registered_maps.end())
		{
			registered_maps.erase(it);
			UI::get().show_text(Tooltip::Parent::WORLDMAP, Locale::text("uiworldmap.navireg_del"));
		}
		else
		{
			registered_maps.push_back(selected_map_id);
			UI::get().show_text(Tooltip::Parent::WORLDMAP, Locale::text("uiworldmap.navireg_add"));
		}
	}

	void UIWorldMap::update_world(std::string map)
	{
		current_map = map;
		nl::node WorldMap = nl::nx::Map["WorldMap"][map + ".img"];

		if (!WorldMap)
			WorldMap = nl::nx::Map["WorldMap"]["WorldMap.img"];

		base_img = WorldMap["BaseImg"][0];
		// 所有 640x470 底图的 origin 都是 (320, 235)（012 为 469 高、013/014 的 y=236、
		// 014 的 x=321），即「底图中心」；MapList/spot、MapList/path、MapLink/linkImg
		// 都是相对这个中心点存的偏移，所以画点位/路线/跳转图时要加 base_anchor
		// 而不是 base_position，否则整套点位会偏 (-320, -235)。
		base_anchor = base_position + base_img.get_origin();
		parent_map = WorldMap["info"]["parentMap"].get_string();

		link_images.clear();
		link_maps.clear();

		for (auto& iter : buttons)
			if (const auto button = iter.second.get())
				if (iter.first >= Buttons::BT_LINK0)
					button->set_active(false);

		size_t i = Buttons::BT_LINK0;

		for (nl::node link : WorldMap["MapLink"])
		{
			nl::node l = link["link"];
			Texture link_image = l["linkImg"];

			link_images[i] = link_image;
			link_maps[i] = l["linkMap"].get_string();

			buttons[i] = std::make_unique<AreaButton>(base_anchor - link_image.get_origin(), link_image.get_dimensions());
			buttons[i]->set_active(true);

			i++;
		}

		nl::node mapImage = nl::nx::Map["MapHelper.img"]["worldMap"]["mapImage"];
		nl::node npcPos0 = nl::nx::Map["MapHelper.img"]["worldMap"]["npcPos0"];

		map_spots.clear();
		selected_spot_index = -1; // spot 重建，旧下标失效
		hover_spot_index = -1;    // 083 LoadMapList 重置选中索引；旧下标指向已重建数组会错位
		tooltip_spot_index = -1;

		for (nl::node list : WorldMap["MapList"])
		{
			nl::node desc = list["desc"];
			nl::node mapNo = list["mapNo"];
			nl::node path = list["path"];
			nl::node spot = list["spot"];
			nl::node title = list["title"];
			nl::node type = list["type"];
			nl::node marker = mapImage[type];
			
			bool bolded = !desc.get_string().empty();

			std::vector<int32_t> map_ids;

			for (nl::node map_no : mapNo)
				map_ids.push_back(map_no);

			// 083 MapSpot 字段：从首项 mapid 取 street/map name/desc。
			NxHelper::Map::MapInfo info0 = map_ids.empty() ? NxHelper::Map::MapInfo{}
				: NxHelper::Map::get_map_info_by_id(map_ids[0]);

			if (!desc && !title)
			{
				NxHelper::Map::MapInfo map_info = NxHelper::Map::get_map_info_by_id(mapNo[0]);
				bolded = !map_info.description.empty();

				MapSpot ms{ map_info.description, path, map_info.full_name, type, marker, bolded, map_ids,
					info0.street_name, info0.name, info0.description };
				ms.link_type = link_maps.empty() ? 1 : 2;   // 083 [6] 有 link 子图标志
				ms.npc_flag = npcPos0[static_cast<int>(type)] ? 1 : 0; // 083 [8]
				ms.highlight_canvas = marker;                // 083 [10] 同源 WZ canvas
				map_spots.emplace_back(std::make_pair<Point<int16_t>, MapSpot>(spot, std::move(ms)));
			}
			else
			{
				MapSpot ms{ desc, path, title, type, marker, bolded, map_ids,
					info0.street_name, info0.name, info0.description };
				ms.link_type = link_maps.empty() ? 1 : 2;
				ms.npc_flag = npcPos0[static_cast<int>(type)] ? 1 : 0;
				ms.highlight_canvas = marker;
				map_spots.emplace_back(std::make_pair<Point<int16_t>, MapSpot>(spot, std::move(ms)));
			}
		}
	}

	Point<int16_t> UIWorldMap::get_search_pos()
	{
		return position + Point<int16_t>(bg_dimensions.x() + 13, 25);
	}

	int16_t UIWorldMap::search_rail_width() const
	{
		return search ? bg_search_dimensions.x() : 0;
	}

	Point<int16_t> UIWorldMap::get_mob_panel_pos() const
	{
		// Left-adsorb: flush against the world-map chrome.
		return position - Point<int16_t>(UIMapMobPanel::WIDTH, 0);
	}

	Point<int16_t> UIWorldMap::get_map_info_panel_pos() const
	{
		// 左吸附：面板右缘紧贴地图左缘（把手已入框内，不再留 TAB_W 间隙），收起时整体左移缓动。
		const int16_t slide = static_cast<int16_t>(UIMapInfoPanel::WIDTH * (1.0f - left_expand));
		return position - Point<int16_t>(UIMapInfoPanel::WIDTH + slide, 0);
	}

	Point<int16_t> UIWorldMap::get_map_search_panel_pos() const
	{
		// 右吸附：搜索面板左缘紧贴地图右缘（+搜索栏宽度，无把手间隙），收起时整体右移缓动。
		const int16_t slide = static_cast<int16_t>(UIMapSearchPanel::WIDTH * (1.0f - right_expand));
		return position + Point<int16_t>(bg_dimensions.x() + search_rail_width() + slide, 0);
	}

	void UIWorldMap::sync_side_panels()
	{
		if (mob_panel.is_visible() || map_search_panel.is_visible()
			|| (kUseMapInfoPanel && info_panel.is_visible()))
			ensure_panels_on_screen();

		mob_panel.set_content_height(bg_dimensions.y());
		map_search_panel.set_content_height(bg_dimensions.y());

		if (kUseMapInfoPanel)
		{
			info_panel.set_content_height(bg_dimensions.y());
			info_panel.set_position(get_map_info_panel_pos());
		}

		mob_panel.set_position(get_mob_panel_pos());
		map_search_panel.set_position(get_map_search_panel_pos());
		map_search_panel.set_back_handler([this]() {
			clear_side_panels();
			set_search(false);
			LOG(LOG_DEBUG, "UIWorldMap: MapSearch BtBack");
		});
	}

	void UIWorldMap::clear_side_panels()
	{
		selected_map_id = 0;
		mob_panel.clear();

		if (kUseMapInfoPanel)
			info_panel.clear();

		map_search_panel.set_teleport_enabled(false);
		map_search_panel.set_teleport_handler(nullptr);
	}

	void UIWorldMap::expand_left()
	{
		if (left_state == SideState::EXPANDED || left_state == SideState::EXPANDING)
			return;

		left_state = SideState::EXPANDING;
		left_pinned = false;

		// 用户直接点把手展开时，若已选中地图就补上信息面板内容，保证有可见反馈。
		if (kUseMapInfoPanel && selected_map_id != 0)
			info_panel.set_map(selected_map_id);

		layout_panels();
	}

	void UIWorldMap::collapse_left()
	{
		if (left_state == SideState::COLLAPSED || left_state == SideState::COLLAPSING)
			return;

		left_state = SideState::COLLAPSING;
		left_pinned = true;
		layout_panels();
	}

	void UIWorldMap::toggle_left()
	{
		if (left_state == SideState::COLLAPSED || left_state == SideState::COLLAPSING)
			expand_left();
		else
			collapse_left();
	}

	void UIWorldMap::expand_right()
	{
		if (right_state == SideState::EXPANDED || right_state == SideState::EXPANDING)
			return;

		right_state = SideState::EXPANDING;
		right_pinned = false;
		layout_panels();
	}

	void UIWorldMap::collapse_right()
	{
		if (right_state == SideState::COLLAPSED || right_state == SideState::COLLAPSING)
			return;

		right_state = SideState::COLLAPSING;
		right_pinned = true;
		layout_panels();
	}

	void UIWorldMap::toggle_right()
	{
		if (right_state == SideState::COLLAPSED || right_state == SideState::COLLAPSING)
			expand_right();
		else
			collapse_right();
	}

	void UIWorldMap::advance_side(float& value, SideState& state)
	{
		if (state == SideState::EXPANDING)
		{
			value += Constants::TIMESTEP / SIDE_EXPAND_MS;

			if (value >= 1.0f)
			{
				value = 1.0f;
				state = SideState::EXPANDED;
			}
		}
		else if (state == SideState::COLLAPSING)
		{
			value -= Constants::TIMESTEP / SIDE_EXPAND_MS;

			if (value <= 0.0f)
			{
				value = 0.0f;
				state = SideState::COLLAPSED;
			}
		}
	}

	void UIWorldMap::layout_panels()
	{
		if (kUseMapInfoPanel)
			info_panel.set_position(get_map_info_panel_pos());

		map_search_panel.set_position(get_map_search_panel_pos());
	}

	Rectangle<int16_t> UIWorldMap::get_left_tab_rect() const
	{
		const int16_t ty = (bg_dimensions.y() - TAB_H) / 2;
		// 把手移入世界地图框内（左侧内缘），不再外凸在窗体外。
		return Rectangle<int16_t>(
			position.x(), position.x() + TAB_W,
			position.y() + ty, position.y() + ty + TAB_H);
	}

	Rectangle<int16_t> UIWorldMap::get_right_tab_rect() const
	{
		const int16_t ty = (bg_dimensions.y() - TAB_H) / 2;
		return Rectangle<int16_t>(
			position.x() + bg_dimensions.x() - TAB_W, position.x() + bg_dimensions.x(),
			position.y() + ty, position.y() + ty + TAB_H);
	}

	Rectangle<int16_t> UIWorldMap::sub_bounds() const
	{
		// 子图浮层：世界地图中部偏右，宽 180，行高 18，按条目数定高。
		constexpr int16_t SUB_W = 180;
		constexpr int16_t SUB_LINE = 18;
		constexpr int16_t SUB_HEADER = 22;
		int16_t h = static_cast<int16_t>(SUB_HEADER + sub_entries.size() * SUB_LINE + 6);
		int16_t x = position.x() + bg_dimensions.x() / 2 + 20;
		int16_t y = position.y() + bg_dimensions.y() / 2 - h / 2;
		return Rectangle<int16_t>(x, x + SUB_W, y, y + h);
	}

	size_t UIWorldMap::resolve_hover_spot(Point<int16_t> cursorpos, int32_t& out_mapid) const
	{
		// 083 CheckSpotInfo 权威判据：spot 中心锚点 + 容差，首命中即 break。
		size_t best = map_spots.size();
		for (size_t spi = 0; spi < map_spots.size(); ++spi)
		{
			auto& path = map_spots[spi];
			// 本端 spot 值已是最终锚点，不重复叠加 marker.origin（同上）。
			Point<int16_t> mdim = path.second.marker.get_dimensions();
			Point<int16_t> anchor = path.first + position + base_anchor;
			// 083 CheckSpotInfo @0x9ede0b：tol = canvas 宽 / 3（下限 12 保证可点）。
			int16_t tol = static_cast<int16_t>(mdim.x() / 3);
			if (tol < 12) tol = 12;
			int64_t dx = static_cast<int64_t>(std::abs(anchor.x() - cursorpos.x()));
			int64_t dy = static_cast<int64_t>(std::abs(anchor.y() - cursorpos.y()));
			if (dx > tol || dy > tol) continue;
			best = spi;
			break; // 083 首命中即退出
		}
		out_mapid = 0;
		if (best >= map_spots.size()) return best;
		// title 拆段匹配出真实 mapid（与 send_cursor 一致）。
		auto& path = map_spots[best];
		if (!path.second.map_ids.empty())
		{
			out_mapid = path.second.map_ids[0];
			if (!path.second.title.empty())
			{
				std::vector<std::string> parts;
				std::stringstream tss(path.second.title);
				std::string seg;
				while (std::getline(tss, seg, ':')) if (!seg.empty()) parts.push_back(seg);
				bool matched = false;
				for (int32_t cand : path.second.map_ids)
				{
					NxHelper::Map::MapInfo info = NxHelper::Map::get_map_info_by_id(cand);
					for (const std::string& part : parts)
						if (info.full_name == part || info.name == part || info.street_name == part)
						{ out_mapid = cand; matched = true; break; }
					if (matched) break;
				}
			}
		}
		return best;
	}

	int UIWorldMap::link_pixel_hit(Point<int16_t> cursorpos) const
	{
		// 083 CheckLinkInfo @0x9ee234：linkImg 像素级 alpha 命中（不是矩形）。
		// linkImg 以 origin 落在 base_anchor：可见左上角 = base_anchor - origin。
		for (const auto& kv : link_images)
		{
			uint16_t bid = kv.first;
			const Texture& tex = kv.second;
			if (!tex.is_valid()) continue;
			Point<int16_t> tl = position + base_anchor - tex.get_origin();
			int16_t lx = static_cast<int16_t>(cursorpos.x() - tl.x());
			int16_t ly = static_cast<int16_t>(cursorpos.y() - tl.y());
			if (lx < 0 || ly < 0 || lx >= tex.width() || ly >= tex.height())
				continue;
			std::vector<uint8_t> bgra;
			if (!tex.copy_pixels(bgra)) continue;
			// BGRA，alpha 在索引 3；083 HIBYTE(v37)!=0 即 alpha 非 0 命中。
			size_t idx = static_cast<size_t>(ly) * tex.width() + lx;
			if (idx * 4 + 3 < bgra.size() && bgra[idx * 4 + 3] != 0)
				return static_cast<int>(bid);
		}
		return -1;
	}

	void UIWorldMap::draw_tab(const Rectangle<int16_t>& rect, SideState state, bool left) const
	{
		if (!collapse_arrow.is_valid())
			return;

		const Point<int16_t> tl = rect.get_left_top();
		const Point<int16_t> dim = collapse_arrow.get_dimensions();

		// 箭头放大 2x（原 13x12 → 26x24），居中绘制在把手命中区内。
		// 把手已移入世界地图框内，不再绘制外凸棕色背景，仅保留箭头作展开/收起指示。
		const float scale = 2.0f;
		const int16_t aw = static_cast<int16_t>(dim.x() * scale);
		const int16_t ah = static_cast<int16_t>(dim.y() * scale);

		// 收起时箭头指向面板所在侧（外），展开时指向内（表示收起动作）。
		const bool expanded_like = (state == SideState::EXPANDING || state == SideState::EXPANDED);
		const bool flip = left ? expanded_like : !expanded_like;

		const Point<int16_t> ap = tl + Point<int16_t>(
			(TAB_W - aw) / 2 + (flip ? aw : 0),
			(TAB_H - ah) / 2);
		collapse_arrow.draw(DrawArgument(ap, flip ? -scale : scale, scale));
	}

	void UIWorldMap::ensure_panels_on_screen()
	{
		const int16_t margin = 4;
		const int16_t view_w = Constants::Constants::get().get_viewwidth();

		// 仅当面板实际展开（缓动进度 > 0）才参与贴边布局，默认收起时不挤动地图。
		const bool left_visible = kUseMapInfoPanel
			? (info_panel.is_visible() && left_expand > 0.001f)
			: mob_panel.is_visible();
		const int16_t left_width = kUseMapInfoPanel ? UIMapInfoPanel::WIDTH : UIMapMobPanel::WIDTH;

		if (left_visible)
		{
			const int16_t need_left = left_width + margin;

			if (position.x() < need_left)
				position = Point<int16_t>(need_left, position.y());
		}

		{
			int16_t right_extra = 0;

			if (map_search_panel.is_visible() && right_expand > 0.001f)
				right_extra = static_cast<int16_t>(right_extra + UIMapSearchPanel::WIDTH);

			if (right_extra > 0)
			{
				const int16_t right_edge = static_cast<int16_t>(
					position.x() + bg_dimensions.x() + search_rail_width() + right_extra + margin);

				if (right_edge > view_w)
				{
					int16_t shift = static_cast<int16_t>(right_edge - view_w);
					position = Point<int16_t>(position.x() - shift, position.y());

					if (left_visible)
					{
						const int16_t need_left = left_width + margin;

						if (position.x() < need_left)
							position = Point<int16_t>(need_left, position.y());
					}
				}
			}
		}
	}

	void UIWorldMap::select_map_spot(int32_t map_id)
	{
		selected_map_id = map_id;

		if (kUseMapInfoPanel)
		{
			// 信息面板接管左侧：旧 mob_panel 仅保留代码，不显示（D2 并存）。
			mob_panel.clear();
			info_panel.set_map(map_id);
			// 选中地图点 = 触发左侧信息面板展开（除非用户手动收起过）。
			if (!left_pinned)
				expand_left();
		}
		else
		{
			mob_panel.set_map(map_id);
		}

		// 选中地图点：左侧信息面板接管（含掉落），右侧仅搜索。
		ensure_panels_on_screen();
		mob_panel.set_position(get_mob_panel_pos());

		if (kUseMapInfoPanel)
			info_panel.set_position(get_map_info_panel_pos());

		map_search_panel.set_position(get_map_search_panel_pos());
		map_search_panel.set_teleport_enabled(map_id != 0);
		map_search_panel.set_teleport_handler([this]() {
			request_teleport(selected_map_id);
		});
		map_search_panel.set_selected_map(map_id);

		// 点地图点位 → 右侧搜索框回填地图名并触发搜索（用户要求联动）。
		if (search && map_id > 0)
		{
			NxHelper::Map::MapInfo info = NxHelper::Map::get_map_info_by_id(map_id);
			const std::string& keyword = info.name.empty() ? info.full_name : info.name;
			if (!keyword.empty())
			{
				search_text.change_text(keyword);
				submit_native_search();
			}
		}

		// 0x178 玩家层：选中即请求（服务端 CACHE_TTL_MS=750，短时重复命中缓存）。
		// SoftKey「L」保留为手动刷新/无选中时输入 mapid 的调试通道。
		if (map_id > 0)
		{
			WorldMapPlayersPacket(map_id).dispatch();
			map_players.clear();
			players_mapid = 0;	// 应答到达前视为无数据，避免显示上一图的列表
			LOG(LOG_DEBUG, "[UIWorldMap] WORLD_MAP_PLAYERS request map=" << map_id);
		}

		LOG(LOG_INFO, "[UIWorldMap] selected_map_id=" << selected_map_id);
	}

	void UIWorldMap::doubleclick(Point<int16_t> cursorpos)
	{
		// 右侧搜索结果行双击（跳分区）。
		if (map_search_panel.is_visible())
			map_search_panel.doubleclick(cursorpos);

		// 083 语义：双击 spot → Deeper 进入该 spot 对应的子分区（用户实测：时间停止之湖→WorldMap022）。
		// 优先用 tooltip 锁定的 spot（用户视觉确认的地名），与高亮严格一致；
		// 48px 容差下就近命中可能选相邻 spot，但 tooltip 锁定的是用户实际 hover 的那个。
		int32_t mapid = 0;
		size_t spot = resolve_hover_spot(cursorpos, mapid);
		if (tooltip_spot_index >= 0 && static_cast<size_t>(tooltip_spot_index) < map_spots.size())
		{
			spot = static_cast<size_t>(tooltip_spot_index);
			mapid = map_spots[spot].second.map_ids.empty() ? 0 : map_spots[spot].second.map_ids[0];
		}
		if (spot < map_spots.size() && mapid > 0)
		{
			// 从该 spot 的 map_ids 中挑一个能映射到真实分区的，进入子图。
			// 映射表来自 tools/_map_spot_region.py 的「总图 spot mapNo ∩ 子分区 MapList mapNo 精确交集」实算，
			// 不是 mapid/1e7 猜测，也不是范围包含（范围重叠会错配）。
			std::string region;
			for (int32_t mid : map_spots[spot].second.map_ids)
			{
				int32_t pref = mid / 1000000;
				if (pref == 1 || pref == 2) region = "WorldMap000";
				else if (pref >= 100 && pref <= 110) region = "WorldMap010";
				else if (pref == 120) region = "WorldMap011";
				else if (pref == 200 || pref == 211 || pref == 280) region = "WorldMap020";
				else if (pref == 230) region = "WorldMap040";
				else if (pref == 240) region = "WorldMap050";
				else if (pref == 260 || pref == 261) region = "WorldMap070";
				else if (pref == 270 || pref == 271) region = "WorldMap080";
				else if (pref == 130) region = "WorldMap090";
				else if (pref == 140) region = "WorldMap100";
				else if (pref == 220 || pref == 221 || pref == 222) region = "WorldMap022";  // 玩具城/时间停止之湖/童话村同属图1（用户实测）
				else if (pref == 540 || pref == 541) region = "WorldMap220";
				else if (pref == 550 || pref == 551) region = "WorldMap230";
				else if (pref == 600 || pref == 610 || pref == 682) region = "WorldMap142";
				else if (pref == 701 || pref == 702) region = "WorldMap143";
				if (!region.empty()) break;
			}
			if (!region.empty())
			{
				Sound(Sound::Name::SELECTMAP).play();
				map_level_stack.push_back(current_map);
				clear_side_panels();
				update_world(region);
			}
			else
			{
				// 无子分区：选中 + 展开信息面板。
				selected_spot_index = static_cast<int16_t>(spot);
				select_map_spot(mapid);
				expand_left();
			}
		}
	}

	void UIWorldMap::show_map_region(int32_t map_id)
	{
		if (!is_active())
			makeactive();
		jump_to_map_region(map_id);
	}

	// mapid → 所属分区：分区名 = "WorldMap" + 3 位 prefix，与 update() 同口径。
	void UIWorldMap::jump_to_map_region(int32_t map_id)
	{
		if (map_id <= 0)
			return;
		selected_spot_index = -1; // 分区跳转无 spot，回退 map_id 反查

		std::ostringstream ross;
		ross << "WorldMap" << std::setw(3) << std::setfill('0') << (map_id / 10000000);
		const std::string region = ross.str();

		// 不支持场景（095 MarkMapLocation_InWorldMap@0x823480 同款）：分区不存在
		// （副本/事件/跨大陆无法在世界地图定位）→ UIOk Notice 弹窗提示，不再静默失败。
		if (!nl::nx::Map["WorldMap"][region + ".img"])
		{
			LOG(LOG_WARN, "[UIWorldMap] jump_to_map_region: no such region " << region << " (map=" << map_id << ")");
			UI::get().emplace<UIOk>(
				Locale::text("uiworldmap.navi_unsupported"),
				[](bool) {});
			return;
		}

		Sound(Sound::Name::SELECTMAP).play();

		clear_side_panels();
		update_world(region);
		select_map_spot(map_id);

		LOG(LOG_INFO, "[UIWorldMap] jumped to region " << region << " map=" << map_id);
	}


	void UIWorldMap::request_teleport(int32_t map_id)
	{
		if (map_id == 0)
			return;

		constexpr int64_t MAPWARP_COST = 100000;
		if (Stage::get().get_player().get_inventory().get_meso() < MAPWARP_COST)
		{
			// 事件驱动现取（不进绑定表）：这条文案每次点击都可能带不同数值，
			// 属于「有第二个写入点且由事件驱动」那一类，按绑定判据不许上表。
			UI::get().emplace<UIOk>(
				Locale::format("mapwarp.insufficient", std::to_string(MAPWARP_COST)),
				[](bool) {});
			return;
		}

		GeneralChatPacket("!mapwarp " + std::to_string(map_id), true).dispatch();
		LOG(LOG_DEBUG, "UIWorldMap: request_teleport !mapwarp map=" << map_id);
	}

	void UIWorldMap::set_map_players(int32_t map_id, std::vector<WorldMapPlayer>&& players)
	{
		// 乱序陈旧应答丢弃：只接受当前选中图的回包。
		if (map_id != selected_map_id)
			return;

		map_players = std::move(players);
		players_mapid = map_id;
	}

	void UIWorldMap::set_quest_marks(int32_t prefix, std::vector<WorldMapQuestMarks>&& marks)
	{
		// 乱序陈旧应答丢弃：只接受当前分区的快照（切分区后旧包作废）。
		if (prefix != mapid / 10000000)
			return;

		map_quest_marks = std::move(marks);
		marks_region = prefix;
		LOG(LOG_INFO, "[UIWorldMap] quest marks prefix=" << prefix << " n=" << map_quest_marks.size());
	}

	void UIWorldMap::on_mob_selected(int32_t mob_id)
	{
		if (kUseMapInfoPanel)
		{
			info_panel.set_mob(mob_id);
			// 选中怪物：展开左侧信息 + 右侧掉落（除非用户手动收起过）。
			if (!left_pinned)
				expand_left();
			if (!right_pinned)
				expand_right();
		}

		ensure_panels_on_screen();
		map_search_panel.set_position(get_map_search_panel_pos());

		if (kUseMapInfoPanel)
			info_panel.set_position(get_map_info_panel_pos());
	}
}
