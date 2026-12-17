//////////////////////////////////////////////////////////////////////////////////
//	ResolutionTiers — 多分辨率档位服务（头文件内实现）
//
//	档位表与顺序以用户 2026-12-17 确认的 13 档列表为准（见 SysOpt 下拉截图）：
//	SVGA/XGA/HD/Steam Deck/WXGA/HD+/FHD/WUXGA/UW-FHD/1440p/WQXGA/UW-QHD/4K。
//	前 9 档中的 800x600/1024x768/1366x768/1600x900/1920x1080/1280x720/2560x1440
//	与插件 rs.cpp::rs_tier_dims 同源；1440x900/1680x1050 按新表移除，另补 6 档。
//	注意：档位顺序变更后，旧 config.ini 的 window.game_tier 数值会按新表重新解释
//	（如旧 tier=5 的 1280x720 现在是 tier=2）；game_width/game_height 同时存储，
//	需要保留旧配置语义时应手工改回对应档位。全头文件 inline 实现是为了不新增
//	.cpp、不改 MapleStory.vcxproj（该工程文件有并发改动史，R28-B4 已明确回避）。
//
//	语义：window.width/height 是登录态基准（恒 1280×720）；进入游戏后按
//	window.game_tier / window.game_width / window.game_height 切换。档位合法时以
//	档位表为准（避免配置里宽高与档位不一致），否则用宽高；缺键时回落登录尺寸。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../Constants.h"

#include <cstdint>

namespace ms
{
	namespace ResolutionTiers
	{
		struct Tier
		{
			int16_t width;
			int16_t height;
		};

		// 登录/选角/世界/频道视口：UI/Login.img/Common/frame 的原生尺寸，永不随档位变化。
		inline constexpr int16_t LOGIN_W = 1280;
		inline constexpr int16_t LOGIN_H = 720;

		// 全屏商城态画布：CashShop.img/Base/backgrnd 实测 800×600（Angel CCashShop）。
		// 商城态内禁止实时切档；退出商城后由 SET_FIELD → apply_game_viewsize 恢复 game_*。
		inline constexpr int16_t CASHSHOP_W = 800;
		inline constexpr int16_t CASHSHOP_H = 600;

		inline constexpr int TIER_COUNT = 13;
		// 255 = 未显式选档（使用 window.game_width/game_height，兼容旧配置）。
		inline constexpr uint8_t TIER_NONE = 255;

		// 顺序见文件头 13 档表；tier 2 = 1280×720 恰好等于登录尺寸，
		// 不能因为「与登录同宽高」就误判成登录态（rs.cpp L1505-1509 的黑屏坑）。
		inline constexpr Tier TIERS[TIER_COUNT] =
		{
			{ 800, 600 },		// 0  SVGA
			{ 1024, 768 },		// 1  XGA
			{ 1280, 720 },		// 2  HD（== 登录尺寸，非登录态判定依据）
			{ 1280, 800 },		// 3  Steam Deck
			{ 1366, 768 },		// 4  WXGA
			{ 1600, 900 },		// 5  HD+
			{ 1920, 1080 },		// 6  FHD
			{ 1920, 1200 },		// 7  WUXGA
			{ 2560, 1080 },		// 8  UW-FHD
			{ 2560, 1440 },		// 9  1440p
			{ 2560, 1600 },		// 10 WQXGA
			{ 3440, 1440 },		// 11 UW-QHD
			{ 3840, 2160 }		// 12 4K
		};

		inline constexpr const char* LABELS[TIER_COUNT] =
		{
			"800 x 600 (SVGA)", "1024 x 768 (XGA)", "1280 x 720 (HD)",
			"1280 x 800 (Steam Deck)", "1366 x 768 (WXGA)", "1600 x 900 (HD+)",
			"1920 x 1080 (FHD)", "1920 x 1200 (WUXGA)", "2560 x 1080 (UW-FHD)",
			"2560 x 1440 (1440p)", "2560 x 1600 (WQXGA)", "3440 x 1440 (UW-QHD)",
			"3840 x 2160 (4K)"
		};

		inline bool valid(int tier)
		{
			return tier >= 0 && tier < TIER_COUNT;
		}

		inline bool dims_from_tier(int tier, int16_t& out_width, int16_t& out_height)
		{
			if (!valid(tier))
				return false;

			out_width = TIERS[tier].width;
			out_height = TIERS[tier].height;
			return true;
		}

		// 精确匹配优先；无精确档位时按面积最接近的一档反查（用于下拉显示，
		// 不用于决定实际视口 —— 实际视口只认档位表或显式 game_width/height）。
		// 旧版按宽高阈值硬编码 9 档；新表存在「同宽不同高」档（1280x720/1280x800、
		// 1920x1080/1920x1200、2560x1080/1440/1600），阈值无法区分，故改面积最近。
		inline int tier_from_dims(int16_t width, int16_t height)
		{
			for (int i = 0; i < TIER_COUNT; ++i)
			{
				if (TIERS[i].width == width && TIERS[i].height == height)
					return i;
			}

			const int64_t area = static_cast<int64_t>(width) * height;
			int best = 0;
			int64_t best_diff = -1;

			for (int i = 0; i < TIER_COUNT; ++i)
			{
				const int64_t tier_area = static_cast<int64_t>(TIERS[i].width) * TIERS[i].height;
				int64_t diff = tier_area - area;

				if (diff < 0)
					diff = -diff;

				if (best_diff < 0 || diff < best_diff)
				{
					best_diff = diff;
					best = i;
				}
			}

			return best;
		}

		inline const char* label(int tier)
		{
			return valid(tier) ? LABELS[tier] : "";
		}

		// 精确档位反查：只有宽高与某档逐像素相等时才返回序号，否则 -1。
		// 与 tier_from_dims（含「最近档」回退）区分，专供配置兼容判定使用：
		// 配置里 game_width/game_height 存的是用户真实选择，重排档位后不能被序号覆盖。
		inline int exact_tier_from_dims(int16_t width, int16_t height)
		{
			for (int i = 0; i < TIER_COUNT; ++i)
			{
				if (TIERS[i].width == width && TIERS[i].height == height)
					return i;
			}

			return -1;
		}

		// 档位大于桌面时回落到「不超过桌面的最大可用档」；若连 800×600 都放不下返回 -1。
		// 不自动切全屏、不允许窗口越界（用户决策 D2）。
		inline int clamp_to_desktop(int tier, int16_t max_width, int16_t max_height)
		{
			int16_t width = 0;
			int16_t height = 0;

			if (dims_from_tier(tier, width, height)
				&& width <= max_width && height <= max_height)
				return tier;

			int best = -1;
			int64_t best_area = -1;

			for (int i = 0; i < TIER_COUNT; ++i)
			{
				const int16_t w = TIERS[i].width;
				const int16_t h = TIERS[i].height;

				if (w > max_width || h > max_height)
					continue;

				const int64_t area = static_cast<int64_t>(w) * h;

				if (area > best_area)
				{
					best_area = area;
					best = i;
				}
			}

			return best;
		}

		// 成对写入视口尺寸：只改一半会产生一帧的中间态（Window::check_events 每帧读 Constants）。
		inline void apply_viewsize(int16_t width, int16_t height)
		{
			Constants::Constants::get().set_viewsize(width, height);
		}

		// SysOpt OK：必须先关掉模态，再在下一帧 UIStateGame 里 apply。
		// 插件 rs.cpp Destructor_hook 注释「switch-under-modal + StatusBar recreate hung」；
		// 旧实现在 SysOpt::update 里同帧 apply_viewsize + deactivate，仍可能让
		// 下一帧 initwindow/StatusBar 重建撞上未销毁的模态状态 → 卡死后 0xC0000374。
		inline int16_t deferred_w = 0;
		inline int16_t deferred_h = 0;
		inline bool deferred_pending = false;

		inline void queue_viewsize(int16_t width, int16_t height)
		{
			deferred_w = width;
			deferred_h = height;
			deferred_pending = true;
		}

		inline void clear_deferred_viewsize()
		{
			deferred_pending = false;
		}

		// 若有排队视口则写入 Constants；返回是否刚应用（供调用方拆掉已关闭的 SysOpt）。
		inline bool apply_deferred_viewsize()
		{
			if (!deferred_pending)
				return false;

			deferred_pending = false;
			apply_viewsize(deferred_w, deferred_h);
			return true;
		}

		// 从配置项解析进图视口：tier 合法时以档位表为准，否则用 fallback 宽高
		// （window.game_width/height，缺键时已由 Configuration::load 规整为登录尺寸）。
		// 超桌面时回落到「不超过桌面的最大可用档」，不自动切全屏（用户决策 D2）。
		// 返回实际使用的 tier；-1 表示连 800×600 都放不下，调用方应保持当前视口。
		inline int resolve_game_size(int tier, int16_t fallback_w, int16_t fallback_h,
			int16_t max_w, int16_t max_h, int16_t& out_w, int16_t& out_h)
		{
			if (valid(tier))
				dims_from_tier(tier, out_w, out_h);
			else
			{
				out_w = fallback_w;
				out_h = fallback_h;
			}

			if (out_w <= max_w && out_h <= max_h)
				return valid(tier) ? tier : tier_from_dims(out_w, out_h);

			const int requested = valid(tier) ? tier : tier_from_dims(out_w, out_h);
			const int clamped = clamp_to_desktop(requested, max_w, max_h);

			if (clamped < 0)
				return -1;

			dims_from_tier(clamped, out_w, out_h);
			return clamped;
		}
	}
}
