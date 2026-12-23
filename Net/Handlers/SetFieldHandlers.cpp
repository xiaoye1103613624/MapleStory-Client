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
#include "../../Graphics/GraphicsGL.h"
#include "SetFieldHandlers.h"

#include "Helpers/CharacterParser.h"
#include "Helpers/LoginParser.h"

#include "../Packets/GameplayPackets.h"

#include "../../Audio/Audio.h"
#include "../../Configuration.h"
#include "../../Util/ResolutionTiers.h"

#include "../../Character/CombatPanelStats.h"
#include "../../Character/SkillBonusCache.h"
#include "../../Data/EquipGrowthData.h"
#include "../../Gameplay/Stage.h"
#include "../../IO/UI.h"
#include "../../IO/Window.h"

#include "../../IO/UITypes/UICharSelect.h"
#include "../../IO/UITypes/UIMiniMap.h"
#include "../../IO/UITypes/UIStatusMessenger.h"
#include "../../Graphics/Color.h"

#include "../../Util/Misc.h"
#include "../../Util/PerfLog.h"
#include "../../Util/Resource/ResourceService.h"

#include <chrono>
#include <fstream>
#include <string>

namespace ms
{
	static void enter_game_log(const std::string& line)
	{
		LOG(LOG_DEBUG, line);

		// Release 下 LOG 被定义成 void(0)（MapleStory.h:77），所有 [SetField]
		// 行都不落盘，白屏时拿不到 Stage::load 是否抛异常的实锤。这里额外写
		// exe 同目录 setfield_trace.log，绕过日志级别，供进图问题取证。
		static std::ofstream trace("E:\\MXD\\BeiDou-Client-xy\\setfield_trace.log", std::ios::app);
		if (trace.is_open())
		{
			trace << line << std::endl;
			trace.flush();
		}
	}

	// 选角进游戏后按 window.game_* 设置视口；登录/选角/世界/频道恒 1280×720。
	// 只写 Constants：本函数在 Window::fadeout 的回调里，禁止调 check_events()
	// （回调内 initwindow → GraphicsGL::reinit 会清掉刚上传的图块导致黑屏）。
	// 实际建窗由下一帧 MapleStory::update() 的 Window::check_events 完成。
	static void apply_game_viewsize()
	{
		const int tier = static_cast<int>(Setting<GameTier>::get().load());
		const int16_t fallback_w = static_cast<int16_t>(Setting<GameWidth>::get().load());
		const int16_t fallback_h = static_cast<int16_t>(Setting<GameHeight>::get().load());
		const int16_t max_w = Configuration::get().get_max_width();
		const int16_t max_h = Configuration::get().get_max_height();

		int16_t width = 0;
		int16_t height = 0;
		const int chosen = ResolutionTiers::resolve_game_size(
			tier, fallback_w, fallback_h, max_w, max_h, width, height);

		if (chosen < 0)
		{
			LOG(LOG_WARN, "[MR] game tier " << tier << " exceeds desktop "
				<< max_w << "x" << max_h << " and no tier fits; keeping viewport");
			return;
		}

		// 仅当「显式选了某一档且该档超桌面」才算回落；TIER_NONE(255) 走 fallback 不算。
		if (chosen != tier && ResolutionTiers::valid(tier))
		{
			LOG(LOG_WARN, "[MR] game tier " << tier << " exceeds desktop; fall back to tier " << chosen);
			// 同步内存值，避免设置窗下拉显示与实际视口不一致（不在此处写盘）。
			Setting<GameTier>::get().save(static_cast<uint8_t>(chosen));
			Setting<GameWidth>::get().save(static_cast<uint16_t>(width));
			Setting<GameHeight>::get().save(static_cast<uint16_t>(height));
		}

		ResolutionTiers::apply_viewsize(width, height);
		// 视口切换后主动刷新背景平铺（多分辨率自适应 A+C）：进游戏/换图/退出商城
		// 都经过这里。Background::draw/天气 draw_list 另每帧实时重算作双保险。
		Stage::get().on_viewport_changed();
		LOG(LOG_INFO, "[MR] enter game viewport " << width << "x" << height << " tier=" << chosen);
	}

	void SetFieldHandler::transition(int32_t mapid, uint8_t portalid, bool enter_game) const
	{
		// 淡出+淡入各 1/step 个 TIMESTEP(8ms) 拍：0.025→40 拍=320ms/侧，
		// 0.04→25 拍=200ms/侧（Wave P 丝滑批，原生无此长黑窗）。
		// 保留黑场是为遮住装图卡顿，不是留 640ms 仪式感。
		float fadestep = 0.04f;

		Window::get().fadeout(
			fadestep,
			[mapid, portalid, enter_game]()
			{
				// Wave 0.1 仪器：淡出回调整体跑在一帧里，它的耗时 = 用户感知的
				// "换图黑一下"。分段 mark 到 boot_perf.log（debug.perf_log 开关）。
				const auto seg_t0 = std::chrono::steady_clock::now();
				// 捕获 [&]：body 要读外层 lambda 捕获的 mapid —— 显式只捕
				// seg_t0 时外层按值捕获名在嵌套 lambda 里不可见（C3493 根因）。
				auto seg = [&](const char* label)
				{
					const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
						std::chrono::steady_clock::now() - seg_t0).count();
					perf::mark("SETFIELD", std::string(label) + " map=" + std::to_string(mapid)
						+ " cum_ms=" + std::to_string(ms));
				};

				// Always unlock after the fade even if map/HUD load throws —
				// otherwise GraphicsGL stays locked (black screen) while BGM
				// already started in Stage::respawn, and the main thread can
				// appear "Not Responding".
				enter_game_log(std::string("[SetField] fade done map=") + std::to_string(mapid)
					+ " portal=" + std::to_string(portalid)
					+ " enter_game=" + (enter_game ? "1" : "0"));

				// 2026-12-07: 过场动画暂时关闭——P0黑屏止血（play_map_name在unload_atlas前加载纹理，
				// 随后unload_atlas清空atlas导致过场纹理失效/黑幕残留）。待重做正确时序后恢复。
				// GraphicsGL::get().play_map_name(mapid);

				// 首次进游戏也清空 atlas：登录期 MapLogin 大背景已占满 atlas，
				// 装图中途 clearinternal 会打乱已上传图块 → 黑屏+BGM。
				GraphicsGL::get().unload_atlas();
				enter_game_log(enter_game
					? "[SetField] unload_atlas (enter_game)"
					: "[SetField] unload_atlas (map transfer)");
				seg("after_unload_atlas");

				// P-A：不再在黑罩内同步跑 ensure_map_roots（实测 Mob 106s/Npc 55s
				// 是"黑屏一直加载"真凶）。Mob/Npc 改由 Stage::load → ensure_map_entities
				// 按当前图聚合加载（P-B），且随后切换在淡入期继续泵帧，黑罩只留过场时长。
				// 保留 seg 埋点位置以对齐历史 boot_perf 数据口径。
				seg("after_ensure_map_roots (skipped: P-A)");

				try
				{
					Stage::get().load(mapid, portalid);
					enter_game_log("[SetField] Stage::load ok");

					// 2026-11-29 回退"二次 clear_spawns"一刀切：
					// 该做法在 fadeout 回调里把登录/进图期间【合法到达】的 NPC/Mob/Drop
					// spawn 包一起清掉，导致"登录 NPC 不见了"（实测回归）。
					// 根因：SET_FIELD 后服务端紧接着发当前图实体 spawn，这些包在 fadeout
					// 的 ~200ms 内入队，正是新图需要的合法数据，不能一刀切。
					// 恢复 reanchor_spawns：按当前图 foothold 判定 + resolve 就近落地，
					// 合法包保留（位置校正）、旧图残留包（当前图无落脚点）丢弃。
					// 与 MinMS MapNpcs::spawn 的 instantiate(physics) 物理校验同语义。
					Stage::get().get_npcs().reanchor_spawns(Stage::get().get_physics());
					Stage::get().get_mobs().reanchor_spawns(Stage::get().get_physics());
					Stage::get().get_drops().reanchor_spawns(Stage::get().get_physics());
					enter_game_log("[SetField] reanchor_spawns (npc+mob+drop) done");

					// 2026-11-21：显式触发小地图"非玩家"列表重建（换图刷新新入口）。
					// 原实现靠 UIMiniMap::update 每帧 mapid 差分：fadeout 时 clear() 已清
					// npcs 但 mapid 未变 → 不刷；load 设新 mapid 后 npcs 为空 → 刷出空
					// 列表，之后 spawn 进来 mapid 不再变 → 永不刷新。这里在 load+reanchor
					// 成功后主动重建一次，UIMiniMap::update 的 size/oid 签名检测作兜底。
					if (auto minimap = UI::get().get_element<UIMiniMap>())
						minimap->refresh_npclist();

					Window::get().poll_events();
					seg("after_stage_load");
				}
				catch (const std::exception& ex)
				{
					enter_game_log(std::string("[SetField] Stage::load FAILED: ") + ex.what());
				}

				// Pump messages only — do NOT call check_events() here.
				// check_events may call initwindow → GraphicsGL::reinit, and the
				// old reinit wiped the atlas after Stage::load had already
				// uploaded tiles (BGM on, still locked → black + Not Responding).
				Window::get().poll_events();

				UI::get().enable();
				Timer::get().start();
				GraphicsGL::get().unlock();
				enter_game_log("[SetField] GraphicsGL unlocked");
				// after_stage_load→after_unlock 差值 = HUD 构建 + 视口切换成本；
				// 首帧真正的贴图上传发生在解锁后的第一个 draw（不在本回调内）。
				seg("after_unlock");

				// 所有 SET_FIELD（首次进游戏 / 换图 / 传送 / 退出商城）都按 window.game_*
				// 恢复游戏视口：全屏商城由 SetCashShopHandler::transition 锁 800×600，
				// 若只在 enter_game 分支恢复，退出商城后视口会一直停在商城尺寸。
				// 只写 Constants；实际建窗等下一帧主循环 check_events 完成（本回调内禁止
				// 调 check_events：reinit 会清掉刚上传的图块导致黑屏）。
				apply_game_viewsize();

				// Switch to GAME UI after the map is loaded (and GL unlocked).
				// Constructing StatusBar3/UIWindow2 HUD while locked used to
				// freeze the client on v83 packs that only ship StatusBar /
				// UIWindow.
				if (enter_game)
				{
					try
					{
						UI::get().change_state(UI::State::GAME);
						enter_game_log("[SetField] UI State::GAME ok");
					}
					catch (const std::exception& ex)
					{
						enter_game_log(std::string("[SetField] UI State::GAME FAILED: ") + ex.what());
					}

					Window::get().poll_events();
				}

				try
				{
					Stage::get().transfer_player();
					enter_game_log("[SetField] transfer_player ok");
					seg("total");
				}
				catch (const std::exception& ex)
				{
					enter_game_log(std::string("[SetField] transfer_player FAILED: ") + ex.what());
				}

				Window::get().poll_events();
				enter_game_log(std::string("[SetField] fadeprocedure done locked=")
					+ (GraphicsGL::get().is_locked() ? "1" : "0"));
			});

		GraphicsGL::get().lock();
		// 换图保留天气状态：消除 clear→0x373D 之间的"闪白天"，路灯不重新暖灯。
		Stage::get().clear(true);
		Timer::get().start();
	}

	void SetFieldHandler::handle(InPacket& recv) const
	{
		// 旧实现每次 SET_FIELD 都把 window.width/height 回灌 Constants —— 那是登录基准，
		// 换图/传送时会把游戏内已切换的分辨率覆盖掉。游戏态视口统一由
		// transition() 按 window.game_* 恢复（含 enter_game=false 的换图/退出商城），
		// 登录态由 UI::change_state(State::LOGIN) 恢复；此处不再回灌。
		enter_game_log("[SetField] HANDLE ENTER");

		int32_t channel = recv.read_int();
		enter_game_log("[SetField] channel=" + std::to_string((int)channel));

		// 服务端每次 SET_FIELD 的首个 int 就是**当前 0 基频道号**
		// （BeiDou-Server_s9 util/PacketCreator.java:995 getCharInfo / :1076 getWarpToMap
		//  都写 `getClient().getChannel() - 1`）。换频后客户端是重连到新频道服再收
		// SET_FIELD，这里不存的话 Configuration::channelid 会一直停在登录时选的那条，
		// UIChannel 就把「当前频道」画错、同频道保护也随之失效（服务端对同频道换频
		// 是直接 disconnect 的）。
		Configuration::get().set_channelid(static_cast<uint8_t>(channel));

		int8_t mode1 = recv.read_byte();
		int8_t mode2 = recv.read_byte();
		enter_game_log("[SetField] mode1=" + std::to_string((int)mode1) + " mode2=" + std::to_string((int)mode2));

		if (mode1 == 0 && mode2 == 0)
		{
			enter_game_log("[SetField] -> change_map");
			change_map(recv, channel);
		}
		else
		{
			enter_game_log("[SetField] -> set_field");
			set_field(recv);
		}
		enter_game_log("[SetField] HANDLE EXIT");
	}

	void SetFieldHandler::change_map(InPacket& recv, int32_t) const
	{
		recv.skip(3);

		int32_t mapid = recv.read_int();
		int8_t portalid = recv.read_byte();
		while (recv.available())
			recv.skip_byte();

		// 2026-11-29：换图也把服务端权威 mapid/portal 写回 player.stats，
		// 消除踩门本地预测（check_portals 的 warpinfo.mapid）残留导致的
		// 后续换线/传送用错图。mapid 为服务端下发，客户端遵守，非反作弊字段。
		// 换图必在进游戏后，player 已由 loadplayer 建立，stats 可直接写。
		Stage::get().get_player().get_stats().set_mapid(mapid);
		Stage::get().get_player().get_stats().set_portal(static_cast<uint8_t>(portalid));

		// 换图过密，不 tip
		transition(mapid, portalid, false);
	}

	void SetFieldHandler::set_field(InPacket& recv) const
	{
		enter_game_log("[SetField] set_field ENTRY avail=" + std::to_string(recv.available()));
		// 2026-11-29 修复：战斗面板属性（CombatPanelStats / 0x175）是角色属性，
		// 不随换图失效。旧逻辑在这里 clear()→synced=false，而服务端进图后从不重发 0x175，
		// 导致进图后详细属性整片显示"-"（用户真机反馈）。移除非必要的 clear，
		// 保留 0x175 的 synced 数据与真值；只有套装/装备成长 tip 需要按图清空。
		// SkillBonusCache / EquipGrowthData 仍按原逻辑清（它们与当前图/装备成长态相关）。
		SkillBonusCache::get().clear();
		EquipGrowthData::clear_all();
		recv.skip(23);
		enter_game_log("[SetField] set_field after_skip avail=" + std::to_string(recv.available()));

		int32_t cid = recv.read_int();
		enter_game_log("[SetField] set_field cid=" + std::to_string(cid));

		// 选角进游戏时 UICharSelect 还在，从它取 entry；游戏内换频道重连后
		// UICharSelect 已销毁，改从 Stage 的登录期快照重建（对齐 MinMS
		// SetfieldHandlers::set_field 的 charselect / has_char_entry 双分支）。
		// 旧实现只认 UICharSelect，换频道后进来的 SET_FIELD 被直接 return，
		// 人/地图/其他玩家/怪物全落不了地。
		const CharEntry* playerentry = nullptr;
		bool was_ingame = false;

		if (auto charselect = UI::get().get_element<UICharSelect>())
		{
			playerentry = &charselect->get_character(cid);
		}
		else if (Stage::get().has_char_entry(cid))
		{
			enter_game_log("[SetField] set_field reusing Stage char snapshot (channel hop)");
			playerentry = &Stage::get().get_char_entry();
			was_ingame = true;
		}
		else
		{
			enter_game_log("[SetField] set_field aborted: no UICharSelect and no matching Stage snapshot");
			LOG(LOG_ERROR, "[SetField] enter-game without CharEntry source; reconnect required");
			return;
		}

		if (playerentry->id != cid)
		{
			enter_game_log(std::string("[SetField] set_field aborted: cid mismatch want=")
				+ std::to_string(cid) + " got=" + std::to_string(playerentry->id));
			LOG(LOG_ERROR, "[SetField] character id mismatch cid=" << cid);
			return;
		}

		// 2026-12-07: 删除 was_ingame 的提前 change_state——loadplayer(:362)后
		// enter_game(:216)已用新player重建HUD；此处用旧player引用重建是纯浪费，
		// 且会导致出商城时HUD重建2次。

		enter_game_log("[SetField] set_field get_character ok id=" + std::to_string(playerentry->id));
		try
		{
		Stage::get().loadplayer(*playerentry);
		enter_game_log("[SetField] loadplayer done");

		// SET_FIELD 携带服务端刚从 DB 装载并修正过的权威角色状态；CHARLIST 的
		// entry 只服务于选角页，其当前 HP/MP 在部分服务端版本是新手默认值。
		// 旧实现把 parse_stats 的返回值丢弃，Player 一直沿用选角页数据，
		// 于是进图首帧出现 50/3622 这类假血条，直到后续 STAT_CHANGED 才纠正。
		// 这里把进图包 stats 应用回 Player，保证「下线多少、上线就是多少」。
		StatsEntry fieldstats = LoginParser::parse_stats(recv);
		enter_game_log("[SetField] parse_stats done");

		Player& player = Stage::get().get_player();

		static const MapleStat::Id synced_stats[] = {
			MapleStat::Id::LEVEL, MapleStat::Id::JOB,
			MapleStat::Id::STR, MapleStat::Id::DEX, MapleStat::Id::INT, MapleStat::Id::LUK,
			MapleStat::Id::HP, MapleStat::Id::MAXHP,
			MapleStat::Id::MP, MapleStat::Id::MAXMP,
			MapleStat::Id::AP, MapleStat::Id::SP, MapleStat::Id::FAME
		};

		auto& playerstats = player.get_stats();

		for (MapleStat::Id id : synced_stats)
			playerstats.set_stat(id, fieldstats.stats[id]);

		// Evan/龙神：把逐职业 SP 表同步进玩家（parse_stats 已从 wire 落库）。
		// 单槽 SP 对 Evan 恒 0，真正的剩余点在 sp_slots，技能窗按当前页取对应槽。
		playerstats.set_sp_slots(fieldstats.sp_slots);

		playerstats.set_exp(fieldstats.exp);

		recv.read_byte(); // 'buddycap'

		if (recv.read_bool())
			recv.read_string(); // 'linkedname'

		CharacterParser::parse_inventory(recv, player.get_inventory());
		enter_game_log("[SetField] parse_inventory done");
		CharacterParser::parse_skillbook(recv, player.get_skills());
		enter_game_log("[SetField] parse_skillbook done");
		CharacterParser::parse_cooldowns(recv, player);
		enter_game_log("[SetField] parse_cooldowns done");
		CharacterParser::parse_questlog(recv, player.get_quests());
		enter_game_log("[SetField] parse_questlog done");
		CharacterParser::parse_minigame(recv);
		CharacterParser::parse_ring1(recv);
		enter_game_log("[SetField] parse_ring1 done");
		CharacterParser::parse_ring2(recv);
		enter_game_log("[SetField] parse_ring2 done");
		CharacterParser::parse_ring3(recv, player.get_marriage());
		enter_game_log("[SetField] parse_ring3 done");
		CharacterParser::parse_teleportrock(recv, player.get_teleportrock());
		enter_game_log("[SetField] parse_teleportrock done");
		CharacterParser::parse_monsterbook(recv, player.get_monsterbook());
		enter_game_log("[SetField] parse_monsterbook done");
		CharacterParser::parse_nyinfo(recv);
		enter_game_log("[SetField] parse_nyinfo done");
		CharacterParser::parse_areainfo(recv);
		enter_game_log("[SetField] parse_areainfo done");
		enter_game_log("[SetField] all parse_* done");
		while (recv.available())
			recv.skip_byte();

		player.recalc_stats(true);
		enter_game_log("[SetField] recalc_stats done");

		PlayerUpdatePacket().dispatch();
		enter_game_log("[SetField] PlayerUpdatePacket done");

		// 2026-11-29 换线/传送地图错乱根治：
		// SET_FIELD 包里的 fieldstats.mapid/portal 是服务端权威位置（s9
		// PacketCreator.addCharStats:215-216 writeInt(mapId)+writeByte(spawn)），
		// 而 player.get_stats().get_mapid() 只是本地预测值（check_portals 踩门时
		// set_mapid(warpinfo.mapid) 写入，换线时还是换线前的旧图）。
		// 旧实现没把权威值写回，transition 用旧值 → 换线后显示错图、传送级联错乱。
		// 这里在 transition 前把权威 mapid/portal 同步进 player.stats 并直接用权威值。
		// 注意：mapid 是服务端下发、客户端遵守，不涉及反作弊校验降级。
		playerstats.set_mapid(fieldstats.mapid);
		playerstats.set_portal(fieldstats.portal);

		uint8_t portalid = fieldstats.portal;
		int32_t mapid = fieldstats.mapid;

		enter_game_log("[SetField] before transition mapid=" + std::to_string(mapid)
			+ " portal=" + std::to_string((int)portalid)
			+ " (authoritative from fieldstats)");

		transition(mapid, portalid, true);
		enter_game_log("[SetField] transition returned");

		Sound(Sound::Name::GAMESTART).play();
		}
		catch (const std::exception& err)
		{
			enter_game_log(std::string("[SetField] THREW: ") + err.what() + " remain=" + std::to_string(recv.length()));
		}
	}
}