////////////////////////////////////////////////////////////////////////////////
//  FORCE_ACTION (C→S 0x3780 = 14208) — 神秘之力 / 奥术之力请求包
//
//  与服务端 force-srv-proto agent 约定（2026-12-02 最终定稿，全部 int32）：
//   mode=0  查询：仅 int mode（4B），服务端回 0x3781 FORCE_INFO
//   mode=1  ARC 金币升级：mode(4)+dst(4 slotBodypart)+itemId(4) = 12B
//          旧端只发 4B 时服务端按 available() 分流走原角色级 +10 兼容路径（零回归）
//   mode=2  AUT 金币升级：同 mode1，旧 4B 兼容角色级 +100
//   mode=3  查询神秘徽章解锁状态（回包含 unlockMask + levelGate），4B
//   mode=4..9 解锁槽 1..6（slot = mode-3，含 200 级二次校验），4B
//   mode=10 ARC 融合：mode(4)+src(4)+dst(4) = 12B
//   mode=11 ARC 喂符文：mode(4)+itemId(4)+count(4) = 12B
//   mode=12 AUT 融合：mode(4)+src(4)+dst(4) = 12B
//   mode=13 AUT 喂符文：mode(4)+itemId(4)+count(4) = 12B
//  与 S→C 0x3781（FORCE_INFO）分属 In/Out 两张表，不冲突。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../OutPacket.h"

#include <cstdint>

namespace ms
{
    class ForceActionPacket : public OutPacket
    {
    public:
        // mode=0 查询：服务端回 FORCE_INFO(0x3781)
        static ForceActionPacket query()
        {
            return ForceActionPacket(0);
        }

        // 旧式升级（仅 4B mode）：服务端兼容分支走角色级 +10/+100，保留给旧入口零回归。
        static ForceActionPacket upgradeArcane()
        {
            return ForceActionPacket(1);
        }

        static ForceActionPacket upgradeAuthentic()
        {
            return ForceActionPacket(2);
        }

        // mode=1 装备级 ARC 金币升级：dst=slotBodypart(-1600..-1605), itemId=符文ID
        static ForceActionPacket upgradeArcaneEquip(int32_t dst, int32_t itemId)
        {
            return ForceActionPacket(1, dst, itemId);
        }

        // mode=2 装备级 AUT 金币升级：dst=slotBodypart(-1700..-1703), itemId=符文ID
        static ForceActionPacket upgradeAuthenticEquip(int32_t dst, int32_t itemId)
        {
            return ForceActionPacket(2, dst, itemId);
        }

        // mode=3 查询神秘徽章解锁状态（回包含 unlockMask + levelGate）
        static ForceActionPacket queryMystic()
        {
            return ForceActionPacket(3);
        }

        // mode=4..9 解锁槽 slot(1..6)：服务端按 mode=slot+3 解析，含 200 级二次校验
        static ForceActionPacket unlockMysticSlot(int slot)
        {
            return ForceActionPacket(3 + slot);
        }

        // mode=10 ARC 融合：src/dst 均为 slotBodypart
        static ForceActionPacket fuseArcane(int32_t src, int32_t dst)
        {
            return ForceActionPacket(10, src, dst);
        }

        // mode=11 ARC 喂符文：itemId + count
        static ForceActionPacket feedArcane(int32_t itemId, int32_t count)
        {
            return ForceActionPacket(11, itemId, count);
        }

        // mode=12 AUT 融合：src/dst 均为 slotBodypart
        static ForceActionPacket fuseAuthentic(int32_t src, int32_t dst)
        {
            return ForceActionPacket(12, src, dst);
        }

        // mode=13 AUT 喂符文：itemId + count
        static ForceActionPacket feedAuthentic(int32_t itemId, int32_t count)
        {
            return ForceActionPacket(13, itemId, count);
        }

    private:
        // 仅 int mode（mode 0/1/2 旧式/3/4..9）
        explicit ForceActionPacket(int32_t mode)
            : OutPacket(OutPacket::Opcode::FORCE_ACTION)
        {
            write_int(mode);
        }

        // mode + 两个 int32 载荷（装备级升级 dst+itemId / 融合 src+dst / 喂符文 itemId+count）
        ForceActionPacket(int32_t mode, int32_t arg1, int32_t arg2)
            : OutPacket(OutPacket::Opcode::FORCE_ACTION)
        {
            write_int(mode);
            write_int(arg1);
            write_int(arg2);
        }
    };
}
