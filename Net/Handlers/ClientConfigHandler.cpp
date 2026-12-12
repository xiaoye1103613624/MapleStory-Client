////////////////////////////////////////////////////////////////////////////////
//  登录配置服务端下发 handler 实现（0x37A0 CLIENT_CONFIG）
////////////////////////////////////////////////////////////////////////////////
#include "ClientConfigHandler.h"

#include "../../Configuration.h"
#include "../../Util/Misc.h"

namespace ms
{
    void ClientConfigHandler::handle(InPacket& recv) const
    {
        // 最小包：version(1) + count(1) + 4×string(至少 2B len 各) + mode(1) = 11B。
        if (recv.available() < 2)
        {
            LOG(LOG_WARN, "[CLIENT_CONFIG] truncated (<2B), ignore");
            return;
        }

        const int8_t version = recv.read_byte();
        const int8_t count = recv.read_byte();
        if (version != 1)
        {
            LOG(LOG_WARN, "[CLIENT_CONFIG] unknown version=" << static_cast<int>(version) << ", ignore");
            while (recv.available())
                recv.skip_byte();
            return;
        }
        // 本版约定 count=5；少于 5 说明服务端发了旧/残包，整包丢弃，不半解析。
        if (count < 5)
        {
            LOG(LOG_WARN, "[CLIENT_CONFIG] count=" << static_cast<int>(count) << " < 5, ignore");
            while (recv.available())
                recv.skip_byte();
            return;
        }

        // 读前逐项校验：string 至少 2 字节（u16 len），mode 至少 1 字节。
        if (recv.available() < 2 + 2 + 2 + 2 + 1)
        {
            LOG(LOG_WARN, "[CLIENT_CONFIG] truncated strings, ignore");
            return;
        }
        const std::string joinlink = recv.read_string();
        const std::string website = recv.read_string();
        const std::string findid = recv.read_string();
        const std::string findpass = recv.read_string();
        const bool cashshop_window_mode = recv.read_byte() != 0;

        // 尾部兼容：多于本版字段的字节（未来扩展）静默跳过。
        while (recv.available())
            recv.skip_byte();

        Configuration::get().apply_server_config(joinlink, website, findid, findpass, cashshop_window_mode);
        LOG(LOG_INFO, "[CLIENT_CONFIG] applied: urls=" << joinlink << " | " << website
            << " | " << findid << " | " << findpass
            << " cashshop_window=" << (cashshop_window_mode ? 1 : 0));
    }
}
