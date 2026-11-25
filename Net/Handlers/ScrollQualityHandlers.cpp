////////////////////////////////////////////////////////////////////////////////
//  强化卷品质 S→C handler 实现
//
//  【字段对齐铁律】服务端写什么顺序，客户端就按什么顺序读；每读一个字段前先用
//  recv.available() 校验剩余字节，不足整条直接 return，避免 4B/8B 混读错位。
//  string 读取按 2 字节长度头（read_short）+ read_padded_string(n) 处理，
//  与 FamiliarHandlers.cpp 同口径；values 数组按 int32 逐条读。
////////////////////////////////////////////////////////////////////////////////
#include "ScrollQualityHandlers.h"

#include "../../IO/UITypes/ScrollQualityState.h"
#include "../../Util/Misc.h"

namespace ms
{
    namespace
    {
        // 单条目在 name 与 values[] 之外的固定字节：
        // index(1) + 长度头(2) + successRate(4) + need(4) + mask(4) + valuesCount(4) = 19B
        constexpr size_t SQ_ENTRY_FIXED = 19;

        // 读一条 0x3795 记录，字段严格按约定顺序；任一处越界返回 false 由调用方中止整包。
        bool read_entry(InPacket& recv, ScrollEntry& out)
        {
            if (recv.available() < SQ_ENTRY_FIXED)
                return false;

            out.index = static_cast<uint8_t>(recv.read_byte());
            const size_t name_len = static_cast<size_t>(recv.read_short());
            // name 内容 + successRate/need/mask/valuesCount 必须仍在包内。
            if (recv.available() < name_len + (SQ_ENTRY_FIXED - 1 - 2))
                return false;
            out.name = recv.read_padded_string(static_cast<uint16_t>(name_len));

            out.successRate = recv.read_int();
            out.need = recv.read_int();
            out.mask = recv.read_int();
            const int32_t values_count = recv.read_int();
            // valuesCount 合法性 + 数组字节必须在包内，防异常包越界。
            if (values_count < 0 || values_count > 100)
                return false;
            if (recv.available() < static_cast<size_t>(values_count) * sizeof(int32_t))
                return false;

            out.values.clear();
            out.values.reserve(static_cast<size_t>(values_count));
            for (int32_t i = 0; i < values_count; ++i)
                out.values.push_back(recv.read_int());
            return true;
        }
    }

    void ScrollQualityListHandler::handle(InPacket& recv) const
    {
        if (recv.available() < 4)
            return;

        const int32_t count = recv.read_int();
        if (count < 0 || count > 100)
        {
            LOG(LOG_WARN, "[SQ] list count invalid=" << count);
            return;
        }

        std::vector<ScrollEntry> rows;
        rows.reserve(static_cast<size_t>(count));
        for (int32_t i = 0; i < count; ++i)
        {
            ScrollEntry e;
            if (!read_entry(recv, e))
            {
                LOG(LOG_WARN, "[SQ] list truncated at " << i << "/" << count);
                return;
            }
            rows.push_back(std::move(e));
        }

        ScrollQualityState::get().set_list(std::move(rows));
        LOG(LOG_DEBUG, "[DBG-SQ] list count=" << count);
    }

    void ScrollQualityResultHandler::handle(InPacket& recv) const
    {
        if (recv.available() < 12)
            return;

        const int32_t mode = recv.read_int();
        const int32_t code = recv.read_int();
        const int32_t equip_slot = recv.read_int();

        ScrollQualityState::get().set_result(mode, code, equip_slot);
        LOG(LOG_DEBUG, "[DBG-SQ] result mode=" << mode << " code=" << code
            << " equipSlot=" << equip_slot);
    }
}
