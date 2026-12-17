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
#include "Configuration.h"
#include "MapleStory.h"
#include "Util/Locale.h"

#include "Util/Resource/Keyring.h"

#include "Constants.h"
#include "Util/Misc.h"
#include "Util/ResolutionTiers.h"

#include <fstream>
#include <sstream>
#include <vector>
#include <sys/stat.h>
#ifdef __ANDROID__
#include <unistd.h>
#endif

namespace ms
{
	// =========================================================================
	// Settings 写盘模板
	//
	// 它解决三个问题：
	//   1. 稳定顺序：settings 存放在 TypeMap 中，遍历顺序不确定，
	//      直接遍历写出会导致每次退出都打乱行序，配置 diff 无从比对；
	//   2. 分组与注释：按业务含义分组，并给每个键写明含义/取值，
	//      保证"配置文件本身可读"，而不只是一堆键值；
	//   3. 可发现性：新增配置项必须登记在这里，否则不会被持久化。
	//
	// key 必须与 Configuration.h 中对应 Entry 的层级键名严格一致，
	// 写盘时按 '.' 展开为缩进层级（"server.ip" -> "server:\n  ip: ..."）。
	// =========================================================================
	struct SettingDoc
	{
		const char* section;	// 分组标题，连续相同的项归在同一个注释块下
		const char* key;		// 点分层级键名
		const char* comment;	// 写在键上方的说明
	};

	// 每一层缩进的空格数，与 xy-config.yaml 保持相同。
	constexpr size_t INDENT_WIDTH = 2;

	const SettingDoc SETTINGS_ORDER[] =
	{
		// 登录服务器
		{ "config.section.1",	"server.ip",			"config.comment.server.ip" },
		{ "config.section.1",	"server.port",			"config.comment.server.port" },

		// 数据源
		{ "config.section.2",	"data.format",			"config.comment.data.format" },
		{ "config.section.2",	"data.dir",			"config.comment.data.dir" },
		{ "config.section.2",	"data.keymode",			"config.comment.data.keymode" },
		{ "config.section.2",	"data.keyfile",			"config.comment.data.keyfile" },

		// HTTP 补丁（独立于游戏服）
		{ "config.section.3",	"patch.enabled",			"config.comment.patch.enabled" },
		{ "config.section.3",	"patch.url",			"config.comment.patch.url" },
		{ "config.section.3",	"patch.channel",			"config.comment.patch.channel" },
		{ "config.section.3",	"patch.timeout_ms",			"config.comment.patch.timeout_ms" },
		{ "config.section.3",	"patch.retries",			"config.comment.patch.retries" },
		{ "config.section.3",	"patch.allow_skip",			"config.comment.patch.allow_skip" },

		// 启动
		{ "config.section.4",	"boot.logo",			"config.comment.boot.logo" },
		{ "config.section.4",	"boot.logo.frame_ms",			"config.comment.boot.logo.frame_ms" },

		// 窗口
		{ "config.section.5",	"window.width",			"config.comment.window.width" },
		{ "config.section.5",	"window.height",			"config.comment.window.height" },
		{ "config.section.5",	"window.fullscreen",			"config.comment.window.fullscreen" },
		{ "config.section.5",	"window.vsync",			"config.comment.window.vsync" },
		{ "config.section.5",	"window.game_width",			"config.comment.window.game_width" },
		{ "config.section.5",	"window.game_height",			"config.comment.window.game_height" },
		{ "config.section.5",	"window.game_tier",			"config.comment.window.game_tier" },

		// 字体
		{ "config.section.6",	"font.path.normal",			"config.comment.font.path.normal" },
		{ "config.section.6",	"font.path.bold",			"config.comment.font.path.bold" },

		// 音频
		{ "config.section.7",	"audio.bgm.volume",			"config.comment.audio.bgm.volume" },
		{ "config.section.7",	"audio.sfx.volume",			"config.comment.audio.sfx.volume" },

		// 登录
		{ "config.section.8",	"login.save",			"config.comment.login.save" },
		{ "config.section.8",	"login.account",			"config.comment.login.account" },
		{ "config.section.8",	"login.world",			"config.comment.login.world" },
		{ "config.section.8",	"login.channel",			"config.comment.login.channel" },
		{ "config.section.8",	"login.region",			"config.comment.login.region" },
		{ "config.section.8",	"login.character",			"config.comment.login.character" },
		{ "config.section.8",	"login.auto",			"config.comment.login.auto" },

		// 聊天栏
		{ "config.section.9",	"chat.blacklist",		"config.comment.chat.blacklist" },
		{ "config.section.9",	"chat.max",			"config.comment.chat.max" },
		{ "config.section.9",	"chat.x",			"config.comment.chat.x" },
		{ "config.section.9",	"chat.y",			"config.comment.chat.y" },

		// 小地图
		{ "config.section.10",	"minimap.type",			"config.comment.minimap.type" },
		{ "config.section.10",	"minimap.simple",			"config.comment.minimap.simple" },
		{ "config.section.10",	"minimap.default_helpers",			"config.comment.minimap.default_helpers" },

		// 系统设置（对应原生注册表 so* 行；滑条存 0..100 百分比，下拉存序号）
		{ "config.section.11",	"ui.sysopt.quality",			"config.comment.ui.sysopt.quality" },
		{ "config.section.11",	"ui.sysopt.mouse_speed",			"config.comment.ui.sysopt.mouse_speed" },
		{ "config.section.11",	"ui.sysopt.hp_warn",			"config.comment.ui.sysopt.hp_warn" },
		{ "config.section.11",	"ui.sysopt.mp_warn",			"config.comment.ui.sysopt.mp_warn" },
		{ "config.section.11",	"ui.sysopt.skill_effects",			"config.comment.ui.sysopt.skill_effects" },
		{ "config.section.11",	"ui.sysopt.window_mode",			"config.comment.ui.sysopt.window_mode" },
		{ "config.section.11",	"ui.sysopt.alt_enter",			"config.comment.ui.sysopt.alt_enter" },
		{ "config.section.11",	"ui.sysopt.mob_info",			"config.comment.ui.sysopt.mob_info" },
		{ "config.section.11",	"ui.sysopt.screenshot_path",			"config.comment.ui.sysopt.screenshot_path" },

		// 游戏设置（UIGameOpt 十二项勾选的位掩码，bit0..11 = OPTION_*）
		{ "config.section.12",	"ui.gameopt.mask",			"config.comment.ui.gameopt.mask" },

		// 自动喝药（挂机辅助绑定，0 = 未绑定）
		{ "config.section.13",	"ui.autopot.hp_item",			"config.comment.ui.autopot.hp_item" },
		{ "config.section.13",	"ui.autopot.mp_item",			"config.comment.ui.autopot.mp_item" },

		// 界面开关
		{ "config.section.14",	"ui.buff_timer",			"config.comment.ui.buff_timer" },
		{ "config.section.14",	"ui.softkey.hotkeys",		"config.comment.ui.softkey.hotkeys" },
		{ "config.section.14",	"ui.equip_compare",			"config.comment.ui.equip_compare" },
		{ "config.section.14",	"ui.damage_skin",			"config.comment.ui.damage_skin" },
		{ "config.section.14",	"ui.language",			"config.comment.ui.language" },
		{ "config.section.14",	"ui.theme",			"config.comment.ui.theme" },
		{ "config.section.14",	"ui.side_icons",			"config.comment.ui.side_icons" },
		{ "config.section.14",	"ui.maplepoints.local",			"config.comment.ui.maplepoints.local" },

		// 界面位置（关闭客户端时的最后窗口位置）
		{ "config.section.15",	"ui.position.stats",			"config.comment.ui.position.stats" },
		{ "config.section.15",	"ui.position.eqinv",			"config.comment.ui.position.eqinv" },
		{ "config.section.15",	"ui.position.inv",			"config.comment.ui.position.inv" },
		{ "config.section.15",	"ui.position.skill",			"config.comment.ui.position.skill" },
		{ "config.section.15",	"ui.position.quest",			"config.comment.ui.position.quest" },
		{ "config.section.15",	"ui.position.map",			"config.comment.ui.position.map" },
		{ "config.section.15",	"ui.position.userlist",			"config.comment.ui.position.userlist" },
		{ "config.section.15",	"ui.position.chat",			"config.comment.ui.position.chat" },
		{ "config.section.15",	"ui.position.minimap",			"config.comment.ui.position.minimap" },
		{ "config.section.15",	"ui.position.shop",			"config.comment.ui.position.shop" },
		{ "config.section.15",	"ui.position.notice",			"config.comment.ui.position.notice" },
		{ "config.section.15",	"ui.position.maplechat",			"config.comment.ui.position.maplechat" },
		{ "config.section.15",	"ui.position.channel",			"config.comment.ui.position.channel" },
		{ "config.section.15",	"ui.position.joypad",			"config.comment.ui.position.joypad" },
		{ "config.section.15",	"ui.position.event",			"config.comment.ui.position.event" },
		{ "config.section.15",	"ui.position.keyconfig",			"config.comment.ui.position.keyconfig" },
		{ "config.section.15",	"ui.position.optionmenu",			"config.comment.ui.position.optionmenu" },
		{ "config.section.15",	"ui.position.charinfo",			"config.comment.ui.position.charinfo" },
		{ "config.section.15",	"ui.position.messenger",			"config.comment.ui.position.messenger" },
		{ "config.section.15",	"ui.position.partysearch",			"config.comment.ui.position.partysearch" },
		{ "config.section.15",	"ui.position.delivery",			"config.comment.ui.position.delivery" },
		{ "config.section.15",	"ui.position.storebank",			"config.comment.ui.position.storebank" },
		{ "config.section.15",	"ui.position.vicioushammer",			"config.comment.ui.position.vicioushammer" },
		{ "config.section.15",	"ui.position.vegaspell",			"config.comment.ui.position.vegaspell" },
		{ "config.section.15",	"ui.position.cashgachapon",			"config.comment.ui.position.cashgachapon" },
		{ "config.section.15",	"ui.position.remotegachapon",			"config.comment.ui.position.remotegachapon" },
		{ "config.section.15",	"ui.position.family",			"config.comment.ui.position.family" },
		{ "config.section.15",	"ui.position.familytree",			"config.comment.ui.position.familytree" },
		{ "config.section.15",	"ui.position.memo",			"config.comment.ui.position.memo" },
		{ "config.section.15",	"ui.position.gameopt",			"config.comment.ui.position.gameopt" },
		{ "config.section.15",	"ui.position.sysopt",			"config.comment.ui.position.sysopt" },
		{ "config.section.15",	"ui.position.dailygift",			"config.comment.ui.position.dailygift" },
		{ "config.section.15",	"ui.position.witchforest",			"config.comment.ui.position.witchforest" },
		{ "config.section.15",	"ui.position.breakthroughstone",	"config.comment.ui.position.breakthroughstone" },
		{ "config.section.15",	"ui.position.partyrace",			"config.comment.ui.position.partyrace" },

		// 伤害
		{ "config.section.16",	"damage.long_lines",			"config.comment.damage.long_lines" },
		{ "config.section.16",	"damage.cap",			"config.comment.damage.cap" },

		// 调试
		{ "config.section.17",	"debug.packet_dump",			"config.comment.debug.packet_dump" },
		{ "config.section.17",	"debug.perf_log",			"config.comment.debug.perf_log" },
		{ "config.section.17",	"debug.gm_smoke",			"config.comment.debug.gm_smoke" },
		{ "config.section.17",	"debug.gm_smoke_mob",			"config.comment.debug.gm_smoke_mob" },
		{ "config.section.17",	"debug.gm_smoke_count",			"config.comment.debug.gm_smoke_count" },
	};

	constexpr size_t SETTINGS_ORDER_SIZE = sizeof(SETTINGS_ORDER) / sizeof(SETTINGS_ORDER[0]);

	// 把 "ui.position.stats" 拆成 ["ui", "position", "stats"]。
	std::vector<std::string> split_key(const std::string& key)
	{
		std::vector<std::string> parts;
		std::string part;
		std::istringstream stream(key);

		while (getline(stream, part, '.'))
			if (!part.empty())
				parts.push_back(part);

		return parts;
	}

	Configuration::Configuration()
	{
		settings.emplace<ServerIP>();
		settings.emplace<ServerPort>();
		settings.emplace<DataFormat>();
		settings.emplace<ResourceNxCache>();
		settings.emplace<DataDir>();
		settings.emplace<KeyMode>();
		settings.emplace<KeyFile>();
		settings.emplace<PatchEnabled>();
		settings.emplace<PatchUrl>();
		settings.emplace<PatchChannel>();
		settings.emplace<PatchTimeoutMs>();
		settings.emplace<PatchRetries>();
		settings.emplace<PatchAllowSkip>();
		settings.emplace<FastLogin>();
		settings.emplace<Fullscreen>();
		settings.emplace<Width>();
		settings.emplace<Height>();
		settings.emplace<GameWidth>();
		settings.emplace<GameHeight>();
		settings.emplace<GameTier>();
		settings.emplace<VSync>();
		settings.emplace<BootLogo>();
		settings.emplace<BootLogoFrameMs>();
		settings.emplace<DamageLongLines>();
		settings.emplace<DamageCap>();
		settings.emplace<BuffTimer>();
		settings.emplace<SoftkeyHotkeys>();
		settings.emplace<EquipCompare>();
		settings.emplace<UiLanguage>();
		settings.emplace<HudTheme>();
		settings.emplace<SideIconsEnabled>();
		settings.emplace<FontPathNormal>();
		settings.emplace<FontPathBold>();
		settings.emplace<BGMVolume>();
		settings.emplace<SFXVolume>();
		settings.emplace<SaveLogin>();
		settings.emplace<DefaultAccount>();
		settings.emplace<DefaultWorld>();
		settings.emplace<DefaultChannel>();
		settings.emplace<DefaultRegion>();
		settings.emplace<DefaultCharacter>();
		settings.emplace<MaplePointsLocal>();
		settings.emplace<AutoHpPotItem>();
		settings.emplace<AutoMpPotItem>();
		settings.emplace<AutoLogin>();
		settings.emplace<AutoPass>();
		settings.emplace<BlackList>();
		settings.emplace<ChatViewMax>();
		settings.emplace<ChatViewX>();
		settings.emplace<ChatViewY>();
		settings.emplace<PosSTATS>();
		settings.emplace<PosEQINV>();
		settings.emplace<PosINV>();
		settings.emplace<PosSKILL>();
		settings.emplace<PosQUEST>();
		settings.emplace<PosMAP>();
		settings.emplace<PosUSERLIST>();
		settings.emplace<PosCHAT>();
		settings.emplace<PosMINIMAP>();
		settings.emplace<PosSHOP>();
		settings.emplace<PosNOTICE>();
		settings.emplace<PosMAPLECHAT>();
		settings.emplace<PosCHANNEL>();
		settings.emplace<PosJOYPAD>();
		settings.emplace<PosEVENT>();
		settings.emplace<PosDAILYGIFT>();
		settings.emplace<PosKEYCONFIG>();
		settings.emplace<PosOPTIONMENU>();
		settings.emplace<PosGAMEOPT>();
		settings.emplace<PosSYSOPT>();
		settings.emplace<GameOptMask>();
		settings.emplace<SysOptQuality>();
		settings.emplace<SysOptMouseSpeed>();
		settings.emplace<SysOptHpWarn>();
		settings.emplace<SysOptMpWarn>();
		settings.emplace<SysOptSkillEffects>();
		settings.emplace<SysOptWindowMode>();
		settings.emplace<SysOptAltEnter>();
		settings.emplace<SysOptMobInfo>();
		settings.emplace<SysOptScreenshotPath>();
		settings.emplace<PosCHARINFO>();
		settings.emplace<PosMESSENGER>();
		settings.emplace<PosPARTYSEARCH>();
		settings.emplace<PosDELIVERY>();
		settings.emplace<PosSTOREBANK>();
		settings.emplace<PosVICIOUSHAMMER>();
		settings.emplace<PosVEGASPELL>();
		settings.emplace<PosENHANCE>();
		settings.emplace<PosCASHGACHAPON>();
		settings.emplace<PosREMOTEGACHAPON>();
		settings.emplace<PosFAMILY>();
		settings.emplace<PosFAMILYTREE>();
		settings.emplace<PosMEMO>();
		settings.emplace<PosGUILDBBS>();
		settings.emplace<PosPARTYRACE>();
		settings.emplace<MiniMapType>();
		settings.emplace<MiniMapSimpleMode>();
		settings.emplace<MiniMapDefaultHelpers>();
		settings.emplace<PacketDumpLog>();
		settings.emplace<PerfLogEnabled>();
		settings.emplace<GmSmokeEnabled>();
		settings.emplace<GmSmokeMob>();
		settings.emplace<GmSmokeCount>();

		load();
	}

	Configuration::~Configuration()
	{
		// 真机取证：优雅退出路径（关窗 → 退出确认「确定」→ 进程消失）**跑不到这个析构**，
		// 所以凡是「指望退出时自动落盘」的设置其实都没落盘。要立刻生效的项必须自己显式
		// 调 Configuration::get().save()（UIChatBar 老 HUD 拖框高即如此）。
		// 证据：evidence/w4-chatbar/coords-expand.md §6.1。
		//
		// Release 退出闪退真因（2026-11-18 dump）：Locale 单例常先于 Configuration
		// 析构，save() 里 Locale::text → unordered_map::find 空桶 AV（0xC0000005 @
		// xhash）。Locale::alive() 门闩已兜底；此处再跳过无 Locale 的注释翻译路径。
#ifndef _DEBUG
		save();
#endif
	}

	namespace
	{
		////////////////////////////////////////////////////////////////////////////////
		// R28-B5 字体兜底
		//
		// 默认字体从 SimHei 换成思源宋体，simhei.ttf 已随仓库删除；而装机上残留的
		// Settings / xy-config.yaml 里仍可能写着旧路径 ⇒ FreeType 打不开 face，
		// 所有文字（连拉丁一起）渲染成空白，现场看起来像"客户端坏了"而不是"少个字体"。
		// 所以在"配置值覆盖默认值"这一步拦一道：字体键且指向的文件不存在 ⇒ 保留打包默认，
		// 并留一条上线级 WARN（装机要靠这行定位，不是临时调试日志）。
		////////////////////////////////////////////////////////////////////////////////
		bool is_font_path_key(const std::string& name)
		{
			return name == "font.path.normal" || name == "font.path.bold";
		}

		bool file_present(const std::string& path)
		{
#if defined(_WIN32)
			struct _stat st;

			return _stat(path.c_str(), &st) == 0;
#else
			struct stat st;

			return ::stat(path.c_str(), &st) == 0;
#endif
		}

		/// true = 这一条是"指向不存在文件的字体路径"，调用方应当不覆盖当前值。
		bool stale_font_path(const std::string& name, const std::string& incoming, const std::string& current)
		{
			if (!is_font_path_key(name) || file_present(incoming))
				return false;

			LOG(LOG_WARN, "config: font path \"" << incoming << "\" not found, keeping \"" << current << "\"");

			return true;
		}
	}

	void Configuration::load()
	{
		// 收集所有已知配置项的名字。解析器用它区分两种"冒号后没有值"的情况：
		// 分组标题（server:）与取值被清空的设置项（login.account:）。
		std::unordered_set<std::string> leaf_keys;

		for (const auto& setting : settings)
		{
			if (!setting.second)
				continue;

			leaf_keys.insert(setting.second->name);
		}

		// 用户级配置：客户端退出时按 SAVE_ORDER 写回。
		std::unordered_map<std::string, std::string> rawsettings = parse_config_file(FILENAME, leaf_keys);

		// 部署级配置：与 Settings 完全同格式，但优先级更高，
		// 便于在不动用户设置的前提下固定服务器地址、数据后端等部署相关取值。
		xysettings = parse_config_file(XYCONFIG_FILENAME, leaf_keys);

		for (const auto& kv : xysettings)
			rawsettings[kv.first] = kv.second;

		// 记录文件修改时间，供运行时按需热重载（如修改跳转网址）。
		{
			std::time_t wt = 0;
			if (get_xy_mtime(wt))
				xy_last_write = wt;
		}

#ifdef __ANDROID__
		// [DBG-CFG] 临时诊断：记录 load 发生时的 cwd、xy-config.yaml 是否可打开、
		// 以及解析出的键数量，用于判断单例是否在 chdir 之前就被构造。
		{
			char cwdbuf[512] = { 0 };
			std::ofstream dbg("_config_debug.log", std::ios::app);
			dbg << "load: cwd=" << (::getcwd(cwdbuf, sizeof(cwdbuf)) ? cwdbuf : "(getcwd failed)")
				<< " raw_keys=" << rawsettings.size()
				<< " xy_keys=" << xysettings.size()
				<< " xy_file_open=" << (std::ifstream(XYCONFIG_FILENAME).good() ? 1 : 0)
				<< '\n';
			const auto it = rawsettings.find("server.ip");
			dbg << "  server.ip=" << (it == rawsettings.end() ? std::string("(absent)") : it->second) << '\n';
			for (const auto& kv : rawsettings)
				dbg << "  key=[" << kv.first << "] = [" << kv.second << "]\n";
		}
#endif

		// Replace default values with loaded values.
		// 取值为空也要生效：旧实现用 "split + 2 < line.size()" 过滤，
		// 会把 "Account =" 这类空值整条丢弃，导致"清空账号名"无法保存。
		for (auto& setting : settings)
		{
			if (!setting.second)
				continue;

			auto rsiter = rawsettings.find(setting.second->name);

			if (rsiter != rawsettings.end()
				&& !stale_font_path(setting.second->name, rsiter->second, setting.second->value))
				setting.second->value = rsiter->second;
		}

		apply_login_viewsize();
		// 2026-12-09统一：登录视口恒1280x720(LOGIN_W/H)，不随用户配置档位变化，消除视口口径打架。
		const int16_t login_width = ResolutionTiers::LOGIN_W;
		const int16_t login_height = ResolutionTiers::LOGIN_H;

		// 旧配置没有 window.game_* 时，游戏档位回落到登录尺寸（零回归）。
		// 2026-12-17 档位表由 9 档重排为 13 档：旧 game_tier 序号已改变语义，
		// 但 game_width/game_height 存的是用户真实像素选择。启动时若二者精确命中
		// 某档却与 game_tier 指向的档不一致，以宽高为准重建 tier（兼容迁移）；
		// 宽高不是精确档（旧版自定义尺寸）时才沿用 game_tier 或显式宽高。
		const uint8_t game_tier = Setting<GameTier>::get().load();
		int16_t game_width = 0;
		int16_t game_height = 0;
		int resolved_tier = static_cast<int>(game_tier);

		game_width = static_cast<int16_t>(Setting<GameWidth>::get().load());
		game_height = static_cast<int16_t>(Setting<GameHeight>::get().load());

		const bool has_dims = rawsettings.count("window.game_width") > 0
			&& rawsettings.count("window.game_height") > 0;
		const bool dims_ok = has_dims && game_width >= 640 && game_height >= 480;
		const int dims_tier = dims_ok
			? ResolutionTiers::exact_tier_from_dims(game_width, game_height)
			: -1;

		if (dims_tier >= 0)
		{
			// 宽高精确命中档位：以宽高为真值，顺带纠正/补写 game_tier。
			resolved_tier = dims_tier;
		}
		else if (!ResolutionTiers::dims_from_tier(resolved_tier, game_width, game_height))
		{
			// 既非精确档、tier 又非法：回落到登录尺寸（零回归）。
			game_width = login_width;
			game_height = login_height;
			resolved_tier = static_cast<int>(ResolutionTiers::TIER_NONE);
		}

		// 回写纠正后的 tier，保证 UI 下拉高亮与进图视口用同一档。
		if (resolved_tier >= 0 && resolved_tier != static_cast<int>(game_tier))
			Setting<GameTier>::get().save(static_cast<uint8_t>(resolved_tier));

		// 回灌规整后的值，保证 UI 下拉、进图切换、写盘三处看到同一组数。
		Setting<GameWidth>::get().save(static_cast<uint16_t>(game_width));
		Setting<GameHeight>::get().save(static_cast<uint16_t>(game_height));
		LOG(LOG_INFO, "[MR] login=" << login_width << "x" << login_height
			<< " game=" << game_width << "x" << game_height
			<< " tier=" << resolved_tier << " (raw=" << static_cast<int>(game_tier) << ")");
		}

	std::unordered_map<std::string, std::string> Configuration::parse_config_file(
		const char* filename, const std::unordered_set<std::string>& leaf_keys) const
	{
		std::unordered_map<std::string, std::string> result;

		// 二进制读取：避免不同平台的换行转换干扰，也便于统一处理 UTF-8 BOM。
		std::ifstream file(filename, std::ios::binary);

		if (!file.is_open())
			return result;

		std::ostringstream buffer;
		buffer << file.rdbuf();

		std::string contents = buffer.str();

		// UTF-8 BOM：本项目的配置文件统一保存为**不带 BOM** 的 UTF-8，
		// 但手工编辑时可能被编辑器加上，读取阶段直接剥掉，
		// 否则首行的键名会带上 "\xEF\xBB\xBF" 前缀而永远匹配不上。
		if (contents.size() >= 3
			&& static_cast<unsigned char>(contents[0]) == 0xEF
			&& static_cast<unsigned char>(contents[1]) == 0xBB
			&& static_cast<unsigned char>(contents[2]) == 0xBF)
		{
			contents.erase(0, 3);
		}

		// 去掉首尾空白（含 '\r'，兼容外部工具写出的 CRLF）。
		auto trim = [](const std::string& s)
		{
			auto first = s.find_first_not_of(" \t\r\n");

			if (first == std::string::npos)
				return std::string();

			auto last = s.find_last_not_of(" \t\r\n");

			return s.substr(first, last - first + 1);
		};

		// 记录父节点栈（缩进, 键名），用于把缩进还原成 "a.b.c" 形式的层级键。
		std::vector<std::pair<int, std::string>> stack;
		std::string line;
		std::istringstream stream(contents);

		while (getline(stream, line))
		{
			int indent = 0;
			while (indent < static_cast<int>(line.size()) && (line[indent] == ' ' || line[indent] == '\t'))
				indent++;

			std::string content = trim(line);

			if (content.empty() || content[0] == '#')
				continue;

			// key/value 分隔符：第一个后跟空白或位于行尾的冒号，
			// 避免把 "http://..." 中的 "://" 当作分隔符。
			size_t split = std::string::npos;
			for (size_t i = 0; i < content.size(); i++)
			{
				if (content[i] == ':')
				{
					if (i + 1 >= content.size() || content[i + 1] == ' ' || content[i + 1] == '\t')
					{
						split = i;
						break;
					}
				}
			}

			if (split == std::string::npos)
				continue;

			std::string key = trim(content.substr(0, split));
			std::string value = trim(content.substr(split + 1));

			if (key.empty())
				continue;

			// 弹出缩进 >= 当前层的父节点（处理同层兄弟）。
			while (!stack.empty() && indent <= stack.back().first)
				stack.pop_back();

			// 层级键 = 父节点栈自外向内 + 本行键名。栈里存的是由外向内的顺序，
			// 所以必须正向拼接；早期版本反着 prepend（"a.b.c" 会变成 "c.a.b"），
			// 于是所有三级键都对不上 Entry::name —— 31 个 ui.position.* 窗口坐标、
			// audio.*.volume、font.path.*、ui.autopot.* 等 39 项在 Settings 里改了也不生效，
			// 每次启动都退回代码默认值（拖动过的位置也会被"重置"，其实是被忽略）。
			std::string composite;
			for (const auto& p : stack)
			{
				composite += p.second;
				composite += '.';
			}
			composite += key;

			if (value.empty() && leaf_keys.find(composite) == leaf_keys.end())
			{
				// 无值且不是已知配置项：视为分组节点，压栈供子键拼接。
				stack.push_back({ indent, key });
			}
			else
			{
				// 已知配置项的空值同样要记录，否则"清空某个设置"无法生效。
				result[composite] = value;
			}
		}

		return result;
	}

	bool Configuration::get_xy_mtime(std::time_t& out) const
	{
#if defined(_WIN32)
		struct _stat st;
		if (_stat(XYCONFIG_FILENAME, &st) != 0)
			return false;
		out = st.st_mtime;
#else
		struct stat st;
		if (::stat(XYCONFIG_FILENAME, &st) != 0)
			return false;
		out = st.st_mtime;
#endif
		return true;
	}

	void Configuration::apply_login_viewsize()
	{
		// 2026-12-09统一：登录视口恒1280x720(LOGIN_W/H)，单一真源。
		const int16_t login_width = ResolutionTiers::LOGIN_W;
		const int16_t login_height = ResolutionTiers::LOGIN_H;
		Constants::Constants::get().set_viewsize(login_width, login_height);
	}

	void Configuration::reload_xy_config()
	{
		// 与 load() 保持一致：热重载时同样要提供已知配置项集合，
		// 否则 xy-config.yaml 里的分组标题会被误当成设置项。
		std::unordered_set<std::string> leaf_keys;

		for (const auto& setting : settings)
		{
			if (!setting.second)
				continue;

			leaf_keys.insert(setting.second->name);
		}

		xysettings = parse_config_file(XYCONFIG_FILENAME, leaf_keys);

		// 部署级覆盖写回 Entry，使 Setting<>::load / get_ui_language 立即生效。
		for (auto& setting : settings)
		{
			if (!setting.second)
				continue;

			auto it = xysettings.find(setting.second->name);
			if (it != xysettings.end()
				&& !stale_font_path(setting.second->name, it->second, setting.second->value))
				setting.second->value = it->second;
		}

		// Windows 构造期 cwd 未就绪读到默认 083，reload 才拿到 192 → 必须重算视口。
		apply_login_viewsize();

		std::time_t wt = 0;
		if (get_xy_mtime(wt))
			xy_last_write = wt;
	}

	void Configuration::reload_if_changed()
	{
		std::time_t wt = 0;
		if (!get_xy_mtime(wt))
			return;

		if (wt == xy_last_write)
			return;

		const std::string lang_before = Setting<UiLanguage>::get().load();
		reload_xy_config();

		// 语言变更（或任意 xy 热重载）时刷新 locale，保证文案实时切换。
		if (Setting<UiLanguage>::get().load() != lang_before)
			Locale::get().reload();
	}

	// 2026-12-10 配置收敛：登录 URLs 改由服务端 CLIENT_CONFIG(0x37A0) 下发，
	// 本地 xy-config.yaml 的 login.urls.* 覆盖已彻底移除（见需求/开发详细文档）。
	// 取值只有两级：服务端下发值（非空才认）→ 源码内置常量兜底。

	void Configuration::save() const
	{
		// 二进制写出：保证不产生 UTF-8 BOM，也不会被 CRT 改写成 CRLF，
		// 使 Settings 在任何工具下都保持「UTF-8 无 BOM + LF」的一致形态。
		std::ofstream config(FILENAME, std::ios::binary);

		if (!config.is_open())
			return;

		config << "# MapleStory client settings\n"
			   << "#\n"
			   << "# 本文件在客户端退出时自动生成，键名采用小写点分的层级命名，\n"
			   << "# 按缩进展开分组（例如 server.ip 写作 server: 之下的 ip:）。\n"
			   << "#\n"
			   << "# 优先级：同目录下的 xy-config.yaml（部署级）> 本文件（用户级）> 内置默认值。\n"
			   << "# 想固定某项部署取值时，请在 xy-config.yaml 中用同名层级键覆盖，\n"
			   << "# 而不是改这里（本文件会被客户端覆写）。\n"
			   << "#\n"
			   << "# 编码：UTF-8（无 BOM），换行：LF。\n";

		std::string current_section;
		std::vector<std::string> open_groups;

		for (size_t i = 0; i < SETTINGS_ORDER_SIZE; i++)
		{
			const SettingDoc& doc = SETTINGS_ORDER[i];

			// 换分组：输出分组标题，并重新从顶层开始展开缩进。
			if (current_section != doc.section)
			{
				current_section = doc.section;

				config << "\n# ---- " << Locale::text(doc.section) << " ----\n";

				open_groups.clear();
			}

			const std::vector<std::string> parts = split_key(doc.key);

			if (parts.empty())
				continue;

			// 保留与上一行相同的分组前缀，只补齐发生变化的那几层。
			size_t common = 0;
			while (common < open_groups.size()
				&& common + 1 < parts.size()
				&& open_groups[common] == parts[common])
			{
				common++;
			}

			open_groups.resize(common);

			while (open_groups.size() + 1 < parts.size())
			{
				const std::string indent(open_groups.size() * INDENT_WIDTH, ' ');

				config << indent << parts[open_groups.size()] << ":\n";

				open_groups.push_back(parts[open_groups.size()]);
			}

			const std::string indent(open_groups.size() * INDENT_WIDTH, ' ');

			config << indent << "# " << Locale::text(doc.comment) << "\n";

			const std::string* value = find_value(doc.key);

			config << indent << parts.back() << ": " << (value ? *value : "") << "\n";
		}
	}

	const std::string* Configuration::find_value(const std::string& key) const
	{
		for (const auto& setting : settings)
		{
			if (!setting.second)
				continue;

			if (setting.second->name == key)
				return &setting.second->value;
		}

		return nullptr;
	}

	void Configuration::BoolEntry::save(bool b)
	{
		value = b ? "true" : "false";
	}

	bool Configuration::BoolEntry::load() const
	{
		return value == "true";
	}

	void Configuration::StringEntry::save(std::string str)
	{
		value = str;
	}

	std::string Configuration::StringEntry::load() const
	{
		return value;
	}

	void Configuration::PointEntry::save(Point<int16_t> vec)
	{
		value = vec.to_string();
	}

	Point<int16_t> Configuration::PointEntry::load() const
	{
		std::string xstr = value.substr(1, value.find(",") - 1);
		std::string ystr = value.substr(value.find(",") + 1, value.find(")") - value.find(",") - 1);

		auto x = string_conversion::or_zero<int16_t>(xstr);
		auto y = string_conversion::or_zero<int16_t>(ystr);

		return { x, y };
	}

	bool Configuration::get_show_fps() const
	{
		return SHOW_FPS;
	}

	bool Configuration::get_show_packets() const
	{
		return SHOW_PACKETS;
	}

	bool Configuration::get_auto_login() const
	{
		// opt-in 自动登录：由 login.auto 配置驱动（Release 亦生效），供自动化/调试直连。
		return Setting<AutoLogin>::get().load();
	}

	uint8_t Configuration::get_auto_world()
	{
		return auto_world;
	}

	uint8_t Configuration::get_auto_channel()
	{
		return auto_channel;
	}

	std::string Configuration::get_auto_acc()
	{
		if (!auto_acc.empty())
			return auto_acc;

		// 回退到已保存的登录账号（login.account）。
		return Setting<DefaultAccount>::get().load();
	}

	std::string Configuration::get_auto_pass()
	{
		if (!auto_pass.empty())
			return auto_pass;

		// 回退到配置中的自动登录密码（login.pass）。
		return Setting<AutoPass>::get().load();
	}

	std::string Configuration::get_auto_pic()
	{
		return auto_pic;
	}

	int32_t Configuration::get_auto_cid()
	{
		return auto_cid;
	}

	std::string Configuration::get_title() const
	{
		return TITLE;
	}

	std::string Configuration::get_version() const
	{
		return VERSION;
	}

	std::string Configuration::get_data_format() const
	{
		return Setting<DataFormat>::get().load();
	}

	std::string Configuration::get_data_dir() const
	{
		return Setting<DataDir>::get().load();
	}

	bool Configuration::get_resource_nxcache() const
	{
		return Setting<ResourceNxCache>::get().load();
	}

	ms::res::KeyMode Configuration::get_keymode() const
	{
		std::string v = Setting<KeyMode>::get().load();
		if (v == "builtin")
			return ms::res::KeyMode::Builtin;
		if (v == "external")
			return ms::res::KeyMode::External;
		return ms::res::KeyMode::Auto;
	}

	std::string Configuration::get_keyfile() const
	{
		return Setting<KeyFile>::get().load();
	}

	bool Configuration::get_buff_timer() const
	{
		return Setting<BuffTimer>::get().load();
	}

	bool Configuration::get_softkey_hotkeys() const
	{
		return Setting<SoftkeyHotkeys>::get().load();
	}

	bool Configuration::get_boot_logo() const
	{
		return Setting<BootLogo>::get().load();
	}

	uint16_t Configuration::get_boot_logo_frame_ms() const
	{
		// 非法/缺省值（0）回落到 100ms 的数据默认帧长；再限幅到 10~1000ms，
		// 避免配置成 0 时困在"每帧 0ms"或写成超大值导致长时间黑屏。
		uint32_t ms = Setting<BootLogoFrameMs>::get().load();

		if (ms < 10)
			ms = 40;
		else if (ms > 1000)
			ms = 1000;

		return static_cast<uint16_t>(ms);
	}

	bool Configuration::get_equip_compare() const
	{
		return Setting<EquipCompare>::get().load();
	}

	int32_t Configuration::get_damage_skin() const
	{
		// Invalid / negative / out-of-range config falls back to 0 (BasicEff).
		const std::string v = Setting<DamageSkin>::get().load();
		try {
			size_t pos = 0;
			long long n = std::stoll(v, &pos);
			if (pos != v.size() || n < 0 || n > 2147483647LL)
				return 0;
			return static_cast<int32_t>(n);
		} catch (...) {
			return 0;
		}
	}

	void Configuration::set_damage_skin(int32_t skin)
	{
		Setting<DamageSkin>::get().save(std::to_string(skin < 0 ? 0 : skin));
	}

	bool Configuration::get_damage_long_lines() const
	{
		return Setting<DamageLongLines>::get().load();
	}

	int64_t Configuration::get_damage_cap() const
	{
		// 0 = 使用内置 2^53；任何配置值都不允许超过 double 精确整数上限。
		constexpr uint64_t EXACT_INT_LIMIT = 9007199254740992ULL;
		uint64_t cap = 0;

		try
		{
			cap = std::stoull(Setting<DamageCap>::get().load());
		}
		catch (const std::exception&)
		{
			cap = 0;
		}

		if (cap == 0 || cap > EXACT_INT_LIMIT)
			cap = EXACT_INT_LIMIT;

		return static_cast<int64_t>(cap);
	}

	std::string Configuration::get_ui_language() const
	{
		std::string lang = Setting<UiLanguage>::get().load();
		return lang.empty() ? std::string("zh-CN") : lang;
	}

	void Configuration::set_ui_language(const std::string& lang)
	{
		Setting<UiLanguage>::get().save(lang);
	}

	std::string Configuration::get_hud_theme() const
	{
		std::string theme = Setting<HudTheme>::get().load();
		return theme.empty() ? std::string("auto") : theme;
	}

	void Configuration::set_hud_theme(const std::string& theme)
	{
		Setting<HudTheme>::get().save(theme.empty() ? "auto" : theme);
	}

	bool Configuration::get_fast_login() const
	{
		return Setting<FastLogin>::get().load();
	}

	bool Configuration::get_patch_enabled() const
	{
		return Setting<PatchEnabled>::get().load();
	}

	std::string Configuration::get_patch_url() const
	{
		return Setting<PatchUrl>::get().load();
	}

	std::string Configuration::get_login_music() const
	{
		return LoginMusic;
	}

	std::string Configuration::get_login_music_sea() const
	{
		return LoginMusicSEA;
	}

	std::string Configuration::get_login_music_newtro() const
	{
		return LoginMusicNewtro;
	}

	// 服务端下发值优先（非空才认），否则回退源码内置常量。
	std::string Configuration::get_joinlink() const
	{
		return srv_joinlink.empty() ? std::string(JOINLINK) : srv_joinlink;
	}

	std::string Configuration::get_website() const
	{
		return srv_website.empty() ? std::string(WEBSITE) : srv_website;
	}

	std::string Configuration::get_findid() const
	{
		return srv_findid.empty() ? std::string(FINDID) : srv_findid;
	}

	std::string Configuration::get_findpass() const
	{
		return srv_findpass.empty() ? std::string(FINDPASS) : srv_findpass;
	}

	bool Configuration::get_cashshop_window_mode() const
	{
		return srv_cashshop_window_mode;
	}

	void Configuration::apply_server_config(const std::string& joinlink, const std::string& website,
	                                        const std::string& findid, const std::string& findpass,
	                                        bool cashshop_window_mode)
	{
		// 空串视为"服务端未配置该项"，保留内置兜底（与旧 get_url 空串回退语义一致）。
		if (!joinlink.empty())
			srv_joinlink = joinlink;
		if (!website.empty())
			srv_website = website;
		if (!findid.empty())
			srv_findid = findid;
		if (!findpass.empty())
			srv_findpass = findpass;
		srv_cashshop_window_mode = cashshop_window_mode;
	}

	std::string Configuration::get_resetpic() const
	{
		return RESETPIC;
	}

	std::string Configuration::get_chargenx() const
	{
		return CHARGENX;
	}

	void Configuration::set_macs(char* macs)
	{
		MACS = macs;
	}

	void Configuration::set_hwid(char* hwid, char* volumeSerialNumber)
	{
		VolumeSerialNumber = volumeSerialNumber;

		std::string newHWID;

		newHWID.append(hwid);
		newHWID.append("_");

		std::string part1 = VolumeSerialNumber.substr(0, 2);
		std::string part2 = VolumeSerialNumber.substr(2, 2);
		std::string part3 = VolumeSerialNumber.substr(4, 2);
		std::string part4 = VolumeSerialNumber.substr(6, 2);

		// TODO: VolumeSerialNumber was not eight characters long, added fix for last part.
		// TODO: Need to look into why the VolumeSerialNumber was seven characters long
		part4 = string_format::pad_string(part4, 2);

		newHWID.append(part4);
		newHWID.append(part3);
		newHWID.append(part2);
		newHWID.append(part1);

		HWID = newHWID;
	}

	void Configuration::set_max_width(int16_t max_width)
	{
		MAXWIDTH = max_width;
	}

	void Configuration::set_max_height(int16_t max_height)
	{
		MAXHEIGHT = max_height;
	}

	std::string Configuration::get_macs()
	{
		return MACS;
	}

	std::string Configuration::get_hwid()
	{
		return HWID;
	}

	std::string Configuration::get_vol_serial_num()
	{
		return VolumeSerialNumber;
	}

	int16_t Configuration::get_max_width()
	{
		return MAXWIDTH;
	}

	int16_t Configuration::get_max_height()
	{
		return MAXHEIGHT;
	}

	bool Configuration::get_rightclicksell()
	{
		return rightclicksell;
	}

	void Configuration::set_rightclicksell(bool value)
	{
		rightclicksell = value;
	}

	bool Configuration::get_show_weekly()
	{
		return show_weekly;
	}

	void Configuration::set_show_weekly(bool value)
	{
		show_weekly = value;
	}

	bool Configuration::get_start_shown()
	{
		return start_shown;
	}

	void Configuration::set_start_shown(bool value)
	{
		start_shown = value;
	}

	uint8_t Configuration::get_worldid()
	{
		return worldid;
	}

	void Configuration::set_worldid(uint8_t id)
	{
		worldid = id;
	}

	uint8_t Configuration::get_channelid()
	{
		return channelid;
	}

	void Configuration::set_channelid(uint8_t id)
	{
		channelid = id;
	}

	void Configuration::set_channel_total(int8_t wid, uint8_t count)
	{
		channel_totals()[wid] = count;
	}

	uint8_t Configuration::get_channel_total(int8_t wid)
	{
		auto it = channel_totals().find(wid);

		return it != channel_totals().end() ? it->second : 0;
	}

	std::unordered_map<int8_t, uint8_t>& Configuration::channel_totals()
	{
		// 函数内静态：避免静态初始化顺序问题，也不改 Configuration 的实例布局。
		static std::unordered_map<int8_t, uint8_t> totals;

		return totals;
	}

	bool Configuration::get_admin()
	{
		return admin;
	}

	void Configuration::set_admin(bool value)
	{
		admin = value;
	}

	bool Configuration::get_caps_lock_enabled()
	{
		return caps_lock_enabled;
	}

	void Configuration::set_caps_lock_enabled(int value)
	{
		caps_lock_enabled = value;
	}
}