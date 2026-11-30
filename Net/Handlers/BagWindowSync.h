////////////////////////////////////////////////////////////////////////////////
//  BagWindowSync — 收纳背包 S→C 0x3725 快照的收包线程/主线程桥接
//
//  收包线程 handler 只解析字节并 enqueue；主线程（UIBagWindow::update）pump。
//  与 CashShopWindowSync 同款模式，避免跨线程碰 UI。方法全 inline，免改 vcxproj。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstdint>
#include <mutex>
#include <queue>
#include <vector>

namespace ms
{
	struct BagSlotItem
	{
		int16_t slot = 0;
		int32_t itemId = 0;
		int16_t quantity = 0;
		bool cash = false;
	};

	struct BagWindowSnapshot
	{
		int8_t kind = 0;
		int16_t slotLimit = 0;
		std::vector<BagSlotItem> items;
	};

	class BagWindowSync
	{
	public:
		static void enqueue(BagWindowSnapshot snap)
		{
			std::lock_guard<std::mutex> lock(mtx());
			queue().push(std::move(snap));
		}

		static bool pump(BagWindowSnapshot& out)
		{
			std::lock_guard<std::mutex> lock(mtx());
			if (queue().empty())
				return false;
			out = std::move(queue().front());
			queue().pop();
			return true;
		}

		static void clear()
		{
			std::lock_guard<std::mutex> lock(mtx());
			while (!queue().empty())
				queue().pop();
		}

	private:
		// 函数内静态，规避头文件多 TU 的 ODR；实例唯一。
		static std::mutex& mtx()
		{
			static std::mutex m;
			return m;
		}
		static std::queue<BagWindowSnapshot>& queue()
		{
			static std::queue<BagWindowSnapshot> q;
			return q;
		}
	};
}
