////////////////////////////////////////////////////////////////////////////////
//  InheritState — 装备继承（传承卷轴）S→C 数据的单例落地
//
//  2026-11-26 协议契约（服务端代理同步实现，严格一致）：
//   S→C INHERIT_RESULT 0x3798(14232)：int mode + int code
//     · mode=0 开窗校验回应：code 0=可开窗（其余码视为不可开窗，不臆造具体语义）
//     · mode=1 执行结果：code 0=成功 / 1=无卷轴 / 2=无源 / 3=无目标 / 4=错误
//   handler 只写这些 POD，UI 主线程按 seq 比对回填提示；与 ScrollQualityState
//   同口径（列表/结果不是高速流，最坏读到上一帧快照，不引入队列/互斥）。
//////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstdint>

namespace ms
{
    class InheritState
    {
    public:
        static InheritState& get()
        {
            static InheritState instance;
            return instance;
        }

        // --- 0x3798 回包字段 ---
        int32_t last_mode = -1;
        int32_t last_code = -1;

        // 每次完整收包 +1；UI 据此判定有新回包并回填反馈。
        uint32_t result_seq = 0;

        // 双击 2538000 时缓存的卷轴背包槽：发 mode0(open) 前写入，
        // handler 收到 mode0 code0 时用它 emplace<UIInheritance>(scrollSlot)。
        int32_t pending_scroll_slot = 0;

        // 开窗等待标记：true 表示已发 open 且尚未收到 mode0 回包，避免重复开窗。
        bool awaiting_open = false;

        void set_result(int32_t mode, int32_t code)
        {
            last_mode = mode;
            last_code = code;
            ++result_seq;
        }
    };
}
