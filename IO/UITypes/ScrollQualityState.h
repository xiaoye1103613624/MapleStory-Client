////////////////////////////////////////////////////////////////////////////////
//  ScrollQualityState — 197 强化卷品质 S→C 数据的单例落地（供 handler 写入、UI 读取）
//
//  字段严格按 lead 下发的协议约定（服务端 ScrollQualityHandler.java 已提交，按此读取）：
//   · SCROLL_QUALITY_LIST   0x3795(14229)：int count + ×{byte index,
//       string name, int successRate, int need, int mask,
//       int valuesCount, int[] values}
//   · SCROLL_QUALITY_RESULT 0x3796(14230)：int mode + int code + int equipSlot
//       （code 0成功/1概率失败降星/2无装备/3越界/4痕迹不足/5无槽/6非法/7异常）
//
//  收包线程只写这些 POD/vector，UI 从主线程读取；粒度与 UIAuctionState /
//  UIFamiliarState 同口径：列表不是高速流，最坏读到上一帧快照，不引入队列/互斥。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ms
{
    // 单条强化卷品质记录：字段顺序与 0x3795 写出顺序一一对应。
    struct ScrollEntry
    {
        uint8_t index = 0;             // 卷轴序号（byte，和服务端 side 的 byte 写出对齐）
        std::string name;              // 卷轴名称（服务端 writeAscii/writeMapleText）
        int32_t successRate = 0;       // 成功率（服务端 writeInt）
        int32_t need = 0;              // 所需痕迹数量（int）
        int32_t mask = 0;              // 属性掩码（int）
        std::vector<int32_t> values;   // valuesCount 个 int 属性值
    };

    class ScrollQualityState
    {
    public:
        // 函数内静态跨 translation unit 唯一（C++11 线程安全）。
        static ScrollQualityState& get()
        {
            static ScrollQualityState instance;
            return instance;
        }

        // --- 0x3795 列表 ---
        std::vector<ScrollEntry> list;
        uint32_t list_seq = 0;    // 列表完整覆盖后 +1，UI 据此重建渲染行

        // --- 0x3796 操作反馈 ---
        int32_t last_mode = 0;
        int32_t last_code = 0;
        int32_t last_equip_slot = 0;
        uint32_t result_seq = 0;

        // 列表完整覆盖：handler 解析完 count 条后一次性提交，避免半截列表被 UI 看见。
        void set_list(std::vector<ScrollEntry>&& rows)
        {
            list = std::move(rows);
            ++list_seq;
        }

        void set_result(int32_t mode, int32_t code, int32_t equip_slot)
        {
            last_mode = mode;
            last_code = code;
            last_equip_slot = equip_slot;
            ++result_seq;
        }
    };
}
