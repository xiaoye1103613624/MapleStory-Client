//////////////////////////////////////////////////////////////////////////////////
// BeautyState.cpp — 见 .h。
//////////////////////////////////////////////////////////////////////////////////
#include "BeautyState.h"

#include <algorithm>

namespace ms
{
	namespace BeautyState
	{
		namespace
		{
			int32_t g_unlocked = 0;
			int32_t g_capacity = 0;
			std::array<Slot, MAX_SLOTS> g_hair, g_face, g_skin;
			bool g_data = false;
		}

		void apply(int32_t unlocked, int32_t capacity,
			const std::array<int32_t, MAX_SLOTS>& hair, const std::array<int32_t, MAX_SLOTS>& face,
			const std::array<int32_t, MAX_SLOTS>& skin,
			const std::array<bool, MAX_SLOTS>& hairSaved, const std::array<bool, MAX_SLOTS>& faceSaved,
			const std::array<bool, MAX_SLOTS>& skinSaved)
		{
			g_unlocked = unlocked;
			// 容量夹到 [0,MAX_SLOTS]：服务端缩容时只取到新上限，超出槽不落地，不越界。
			g_capacity = std::max(0, std::min<int32_t>(capacity, MAX_SLOTS));
			for (int i = 0; i < MAX_SLOTS; ++i)
			{
				g_hair[i] = { hair[i], hairSaved[i] };
				g_face[i] = { face[i], faceSaved[i] };
				g_skin[i] = { skin[i], skinSaved[i] };
			}
			g_data = true;
		}

		int32_t unlocked() { return g_unlocked; }
		int32_t capacity() { return g_capacity; }
		const Slot& slot(int32_t tab, int32_t index)
		{
			// 边界防护：越界/未就绪时返回静态空槽，杜绝 UB（c0000409 fastfail 嫌疑面）。
			static const Slot empty{};
			if (index < 0 || index >= MAX_SLOTS) return empty;
			if (tab == 0) return g_hair[index];
			if (tab == 1) return g_face[index];
			return g_skin[index];
		}
		void mark_opened() { /* OPEN 应答仅表示窗口可显示，无数据落地 */ }
		bool has_data() { return g_data; }
	}
}
