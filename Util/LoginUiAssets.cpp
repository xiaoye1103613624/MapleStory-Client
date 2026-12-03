//////////////////////////////////////////////////////////////////////////////////
//	Login UI asset probes for create-character dual-path.
//////////////////////////////////////////////////////////////////////////////////
// MapleStory.h defines USE_NX / backend switches — must come before nx headers.
#include "../MapleStory.h"

#include "LoginUiAssets.h"

#include "../Configuration.h"
#include "LoginSkinAssets.h"
#include "Resource/ResourceService.h"

#include <chrono>
#include <fstream>
#include <mutex>

#ifdef USE_NX
#include <nlnx/nx.hpp>
#endif

namespace ms
{
	namespace LoginUiAssets
	{
		namespace
		{
			void append_log(const char* level, const std::string& message)
			{
				static std::mutex mtx;
				std::lock_guard<std::mutex> lock(mtx);

				std::ofstream out("_create_char.log", std::ios::app);
				if (!out)
					return;

				const auto now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
				out << "[" << level << "] " << message << "\n";
				(void)now;
			}
		}

		bool has_race_select_new()
		{
#ifdef USE_NX
			nl::node order = LoginSkinAssets::ui_node("Login.img")["RaceSelect_new"]["order"];
			return static_cast<bool>(order) && order.size() > 0;
#else
			return false;
#endif
		}

		bool has_customize_char()
		{
#ifdef USE_NX
			nl::node node = LoginSkinAssets::ui_node("Login.img")["CustomizeChar"];
			return static_cast<bool>(node) && node.size() > 0;
#else
			return false;
#endif
		}

		std::string configured_create_char_mode()
		{
			std::string mode = Configuration::get().get_create_char_mode();
			if (mode != "classic" && mode != "modern")
				return "auto";
			return mode;
		}

		bool use_classic_race_select()
		{
			// [192 整链] 192 模式强制 modern 书架（30 职业）：Login192.img 无 classic
			// RaceSelect 节点，classic 只剩 5 卡 LocalPng 兜底，无法选 30 职业。
			// 放在配置判断之前，确保 create_char=classic 时 192 仍走书架。083 不受影响。
			if (LoginSkinAssets::use_192())
				return false;

			// 配置开关 ui.create_char 优先：classic/modern 强制，auto 沿用资源探测。
			// 页1/页2 共用 configured_create_char_mode()，避免混合模式。
			const std::string mode = configured_create_char_mode();
			if (mode == "classic")
				return true;
			if (mode == "modern")
				return false;

			// auto（旧行为）：Prefer classic RaceSelect (5-card: 骑士团/冒险家/战神/龙神/双刀)
			// whenever Login.img/RaceSelect exists. RaceSelect_new book UI leaves Dual/Evan
			// disabled and was the reason they did not appear beside the three race cards.
#ifdef USE_NX
			nl::node classic = LoginSkinAssets::ui_node("Login.img")["RaceSelect"];
			if (static_cast<bool>(classic) && classic.size() > 0)
				return true;
#endif
			return !has_race_select_new();
		}

		bool use_classic_creation()
		{
			// [192 整链] 192 模式创角页2 必须走 modern（CustomizeChar 节点），与页1书架一致。
			if (LoginSkinAssets::use_192())
				return false;

			const std::string mode = configured_create_char_mode();
			if (mode == "classic")
				return true;
			if (mode == "modern")
				return false;
			return !has_customize_char();
		}

		std::string classic_newchar_root(const std::string& classType)
		{
			if (classType == "1000")
				return "NewCharKnight";
			if (classType == "2000")
				return "NewCharAran";
			return "NewChar";
		}

		int classic_signboard_index(const std::string& classType)
		{
			if (classType == "1000")
				return 1;
			if (classType == "2000")
				return 2;
			return 0;
		}

		// [2026-12-03 缺失逻辑修复] 零转换 img 后端下 Etc 是 lazy 根，
		// 直接 nl::nx::Etc["MakeCharInfo.img"] 不会触发 ensure → 恒空 → 创角外观池全空、
		// 名称显示 NULL。改用 ResourceService::query_img_file 直读单文件
		// （与 SetItemData.cpp:53 同口径），绕过整根同步加载。
		// 注意：返回 node 仅在下次查询前可靠；调用方 load_classic_char_look 在两次调用
		// 之间同步消费完毕（load_classic_gender_pool 即时拷贝 id 到 vector），安全。
		nl::node classic_makechar_male(const std::string& classType)
		{
			nl::node root = res::ResourceService::get().query_img_file(
				res::RootId::Etc, "Etc", "MakeCharInfo.img");
			// Explorer: Info/Char*; Cygnus: PremiumChar*; Aran: OrientChar* (polearm pool).
			if (classType == "1000")
				return root["PremiumCharMale"];
			if (classType == "2000")
				return root["OrientCharMale"];
			return root["Info"]["CharMale"];
		}

		nl::node classic_makechar_female(const std::string& classType)
		{
			nl::node root = res::ResourceService::get().query_img_file(
				res::RootId::Etc, "Etc", "MakeCharInfo.img");
			if (classType == "1000")
				return root["PremiumCharFemale"];
			if (classType == "2000")
				return root["OrientCharFemale"];
			return root["Info"]["CharFemale"];
		}

		void log_info(const std::string& message)
		{
			append_log("INFO", message);
		}

		void log_error(const std::string& message)
		{
			append_log("ERROR", message);
		}
	}
}
