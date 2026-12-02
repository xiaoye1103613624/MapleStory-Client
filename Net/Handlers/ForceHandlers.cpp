////////////////////////////////////////////////////////////////////////////////
//  神秘之力 / 奥术之力 S→C handler 实现
//
//  【字段对齐铁律】服务端写什么顺序，客户端就按什么顺序读。FORCE_INFO 原 4×int=16B，
//  2026-12-02 PLAN-ARCANE 扩为 6×int=24B（追加 unlockMask + levelGate）。
//  2026-12-02 PLAN-FULL-FORCE §4 追加装备级摘要（force-srv-proto 最终定稿）：
//    int32 slotCount N + N×{int32 slotBodypart,int32 itemId,int32 lv,int32 exp,int64 needMeso}
//    = 每条 24B，总长 28 + 24*N；needMeso 必须 read_long（1714 满级金币≈37亿超 int32）。
//  wire 约定详见 UIForceState.h 顶部注释。读之前先 recv.available() 校验，按剩余字节逐条守卫：
//   · <16B    → 半截旧包，丢弃；
//   · 16..23B → 旧 4 int，装备级摘要为空（零回归）；
//   · 24..27B → 6 int + 不足 4B 的 slotCount，摘要为空；
//   · >=28B   → 读 slotCount，逐条读满 24B 才收，半截条目丢弃；N 钳制在剩余字节内。
//  全程不 read 越界，避免 PacketError。
////////////////////////////////////////////////////////////////////////////////
#include "ForceHandlers.h"

#include "../../IO/UITypes/UIForceState.h"
#include "../../Util/Misc.h"

namespace ms
{
    void ForceInfoHandler::handle(InPacket& recv) const
    {
        // 【字段对齐铁律】按 available() 分支，先读前 6 int（新）或前 4 int（旧兼容）。
        size_t avail = recv.available();
        if (avail < 16)
        {
            LOG(LOG_WARN, "[FORCE] info truncated: available=" << avail << " < 16");
            return;
        }

        ForceInfo info;
        info.arcaneForce = recv.read_int();
        info.authenticForce = recv.read_int();
        info.arcaneLevel = recv.read_int();
        info.authenticLevel = recv.read_int();
        if (avail >= 24)
        {
            info.mysticUnlockMask = recv.read_int();
            info.mysticLevelGate = recv.read_int();
        }
        UIForceState::get().set_info(info);

        // 装备级摘要：旧 16/24B 包没有 slotCount，保持空集合。
        std::vector<ForceEquipInfo> equips;
        if (recv.available() >= static_cast<size_t>(4))
        {
            int32_t count = recv.read_int();
            // 每条 24B（4×int32 + 1×int64）；负 count 或超出剩余字节的 count 一律钳制，
            // 防越界/恶意包。
            if (count > 0)
            {
                constexpr size_t RECORD_BYTES = 24; // 4*4 + 8
                size_t remain = recv.available();
                size_t max_count = remain / RECORD_BYTES;
                size_t n = static_cast<size_t>(count);
                if (n > max_count)
                {
                    LOG(LOG_WARN, "[FORCE] equip summary count=" << count
                        << " clamped to " << max_count << " (remain=" << remain << ")");
                    n = max_count;
                }
                equips.reserve(n);
                for (size_t i = 0; i < n; ++i)
                {
                    // 循环内再逐条守卫，杜绝半截包 read 越界。
                    if (recv.available() < RECORD_BYTES)
                        break;
                    ForceEquipInfo e;
                    e.slotBodypart = recv.read_int();   // int32 slot
                    e.itemId = recv.read_int();         // int32
                    e.lv = recv.read_int();             // int32
                    e.exp = recv.read_int();            // int32
                    e.needMeso = recv.read_long();      // int64！1714 满级金币 > int32
                    equips.push_back(e);
                }
            }
        }
        UIForceState::get().set_equip_info(std::move(equips));
    }
}
