////////////////////////////////////////////////////////////////////////////////
//  UIForceState — 神秘之力 / 奥术之力 S→C 数据的单例落地
//               （供 handler 写入、UI 读取）
//
//  字段严格按服务端 impl-force / force-srv-proto agent 约定：
//   · FORCE_INFO 0x3781（原 4×int，2026-12-02 PLAN-ARCANE 扩为 6×int）：
//       int arcaneForce + int authenticForce + int arcaneLevel + int authenticLevel
//       + int mysticUnlockMask + int mysticLevelGate
//   · 2026-12-02 PLAN-FULL-FORCE §4 追加「装备级摘要」（最终 wire 见下，服务端 owner 定稿）。
//   · 兼容：旧服务端只写 4 int（16B）或 6 int（24B），handler 按 available() 分支读，
//     装备级摘要缺席时保持空集合，UI 走「无符文」提示，不崩旧解析。
//
//  【装备级摘要 wire 字节约定（force-srv-proto agent 最终定稿，2026-12-02）】
//   偏移 0..23 : 原 6×int32（arcaneForce/authenticForce/arcaneLevel/authenticLevel/
//                mysticUnlockMask/mysticLevelGate），与旧版完全一致，零回归。
//   偏移 24    : int32 slotCount = N（随后条目数；N<=0 表示无装备符文）。
//   偏移 28..  : N 条定长记录，每条 24B：
//                 int32 slotBodypart — 装备槽 wire bodypart（ARC -1600..-1605 / AUT -1700..-1703）
//                 int32 itemId       — 符文道具 ID（1712xxx / 1713xxx / 1714xxx）
//                 int32 lv           — 符文等级（ARC<=20 / AUT<=11）
//                 int32 exp          — 当前 EXP
//                 int64 needMeso     — 升下一级所需金币【int64！】
//   总长 = 28 + 24*N 字节。needMeso 用 int64 的原因（证据驱动，PLAN 附录C :557/:573）：
//     tms282MesoCost 返回 long；1714000 满级附近 growth≈1100 ×(3980000-600000)≈37亿，
//     超 int32 上限 21.47亿会溢出成负数，故必须 qword（read_long）读，低高 4B 不可拆错。
//   前 4 字段全 int32（服务端 owner 明确不写 short）。handler 逐条 available() 守卫：
//   不足整 24B 的半截条目丢弃，不 read 越界。
//
//  收包线程只写这些 POD + seq，UI 从主线程读取；粒度与 UIFamiliarState /
//  UIAuctionState 同口径：Force 信息不是高速流，最坏读到上一帧快照，
//  均摊延迟低于 1 帧，故不引入额外队列/互斥。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include <cstdint>
#include <utility>
#include <vector>

namespace ms
{
    // 一条 0x3781 快照的角色级字段：顺序与服务端写出顺序一一对应（前 6 int）。
    struct ForceInfo
    {
        int32_t arcaneForce = 0;      // 神秘之力
        int32_t authenticForce = 0;   // 奥术之力
        int32_t arcaneLevel = 0;      // 神秘之力等级
        int32_t authenticLevel = 0;   // 奥术之力等级
        // 2026-12-02 PLAN-ARCANE 新增（旧服务端缺席时保持默认）
        int32_t mysticUnlockMask = 0;          // 6 槽解锁位掩码 bit0..5
        int32_t mysticLevelGate = 200;         // 门槛等级快照（默认 200）
    };

    // 一条装备级符文摘要（0x3781 追加段，24B）：字段顺序 = 服务端写出顺序。
    struct ForceEquipInfo
    {
        int32_t slotBodypart = 0;   // 装备槽 wire bodypart（ARC -1600..-1605 / AUT -1700..-1703）
        int32_t itemId = 0;        // 符文道具 ID（1712xxx / 1713xxx / 1714xxx）
        int32_t lv = 0;            // 符文当前等级
        int32_t exp = 0;           // 符文当前 EXP
        int64_t needMeso = 0;      // 升下一级所需金币（int64，防 1714 满级溢出）
    };

    class UIForceState
    {
    public:
        // 单个进程内唯一实例；函数内静态跨 translation unit 只生成一份
        // （C++11 线程安全）。
        static UIForceState& get()
        {
            static UIForceState instance;
            return instance;
        }

        // 0x3781 前 6 int 完整覆盖：handler 解析完旧字段后一次性提交；
        // seq 递增供 UI 的 draw 比对重建文本行。
        void set_info(const ForceInfo& info)
        {
            data = info;
            ++seq;
        }

        // 0x3781 追加段装备级摘要：整包解析成功后一次性覆盖；空向量表示无符文/旧包。
        // 与 set_info 共用同一 seq，确保 UI 一次重建角色级 + 装备级文本。
        void set_equip_info(std::vector<ForceEquipInfo> equips)
        {
            equip_data = std::move(equips);
            ++seq;
        }

        ForceInfo data;
        std::vector<ForceEquipInfo> equip_data;   // 装备级符文摘要（按服务端下发顺序）
        uint32_t seq = 0;
    };
}
