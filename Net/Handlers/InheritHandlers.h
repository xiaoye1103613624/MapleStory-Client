////////////////////////////////////////////////////////////////////////////////
//  装备继承 S→C handler（0x3798 INHERIT_RESULT）
//
//  2026-11-26 协议契约（服务端代理同步实现）：
//   int mode + int code —— mode0=开窗校验回应(code0 可开窗)，
//   mode1=执行结果(code 0成功/1无卷轴/2无源/3无目标/4错误)。
//   字段读取顺序严格按服务端 write 顺序，不发明字段。
//////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../PacketHandler.h"

namespace ms
{
    class InheritResultHandler : public PacketHandler
    {
    public:
        void handle(InPacket& recv) const override;
    };
}
