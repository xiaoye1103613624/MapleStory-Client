////////////////////////////////////////////////////////////////////////////////
//  登录配置服务端下发 S→C handler（0x37A0 CLIENT_CONFIG）
//
//  2026-12-10 协议契约（与 BeiDou-Server_s9 PacketCreator.getClientConfig 对齐）：
//    byte  version            // =1
//    byte  count              // =5（4 URL string + 1 cashshop bool），handler 按 count 读
//    string joinlink / website / findid / findpass   // u16 len + bytes
//    byte  cashshop_window_mode                      // 1=窗口内商城 / 0=原生商城
//
//  字段读取顺序严格按服务端 write 顺序，不发明字段；读前用 recv.available() 校验，
//  尾部多余字节 skip 掉（兼容后续扩展）。解析结果写入 Configuration 内存覆盖表，
//  不落盘；重启客户端后若服务端未重发则回退源码内置常量。
////////////////////////////////////////////////////////////////////////////////
#pragma once

#include "../PacketHandler.h"

namespace ms
{
    class ClientConfigHandler : public PacketHandler
    {
    public:
        void handle(InPacket& recv) const override;
    };
}
