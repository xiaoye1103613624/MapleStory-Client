////////////////////////////////////////////////////////////////////////////////
//  BagWindowSync — 收纳背包 S→C 0x3725 快照的收包线程/主线程桥接
//
//  收包线程 handler 只解析字节并 enqueue；主线程（UIBagWindow::update）pump。
//  与 CashShopWindowSync 同款模式，避免跨线程碰 UI。方法全 inline，免改 vcxproj。
//
//  2026-12-01 扩展决策（README:48-49）：快照新增 atCapacity（该类是否已达上限）。
//  wire 约定（与服务端 subagent 对齐）：atCapacity 作为 1 个 byte(0/1) **追加在
//  count×item 之后（包尾）**。放包尾是零回归关键：服务端尚未加该字段时客户端可选读取
//  （recv.available()==0 → 保持 false），不会把标志字节误插进 slotLimit/count 之间
//  导致 count 读到错位值而越界。字段落地在 WaveAShellHandlers.cpp BagWindowHandler::handle。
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
		// 2026-12-01：该类槽位是否已达上限（EXPAND 置灰依据）。服务端未下发时默认 false。
		bool atCapacity = false;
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
