//////////////////////////////////////////////////////////////////////////////////
// BeautyState — 美容院造型槽客户端状态（服务端 0x174 DATA 下发）。
//////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <array>
#include <cstdint>

namespace ms
{
	namespace BeautyState
	{
		// 本地槽位容量上限（与服务端 BeautyConfig.HARD_CAP=60 对齐）。
		// 服务端可配置更小容量；客户端按服务端下发的 count 读取，取 min(count, MAX_SLOTS)，
		// 缩容不越界、不报错。
		static constexpr int32_t MAX_SLOTS = 60;

		struct Slot
		{
			int32_t id = 0;      // hair/face/skin id（按 tab）
			bool saved = false;  // 该槽已保存
		};

		void apply(int32_t unlocked, int32_t capacity,
			const std::array<int32_t, MAX_SLOTS>& hair, const std::array<int32_t, MAX_SLOTS>& face,
			const std::array<int32_t, MAX_SLOTS>& skin,
			const std::array<bool, MAX_SLOTS>& hairSaved, const std::array<bool, MAX_SLOTS>& faceSaved,
			const std::array<bool, MAX_SLOTS>& skinSaved);

		int32_t unlocked();
		/** 服务端当前下发容量（已夹到 [0,MAX_SLOTS]）；UI 按此决定可见槽数 */
		int32_t capacity();
		/** tab: 0 Hair, 1 Face, 2 Skin */
		const Slot& slot(int32_t tab, int32_t index);
		void mark_opened();
		bool has_data();
	}
}
