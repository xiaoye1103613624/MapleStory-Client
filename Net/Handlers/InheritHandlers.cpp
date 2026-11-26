////////////////////////////////////////////////////////////////////////////////
//  装备继承 S→C handler 实现（0x3798 INHERIT_RESULT）
//
//  【字段对齐铁律】服务端写什么顺序，客户端就按什么顺序读；读之前先用
//  recv.available() 校验剩余字节（int mode + int code = 8B），不足整包直接
//  return，避免 4B 越界。严格按 2026-11-26 协议契约，不发明任何字段。
//
//  界面反馈：
//   · mode=0（开窗校验）：code=0 才 emplace<UIInheritance>(scrollSlot)；
//     非 0 不弹窗，仅记 WARN（契约只定义了 code0 语义，其它码不臆造文案）。
//   · mode=1（执行结果）：code 0..4 走 UIOk 提示（成功/无卷轴/无源/无目标/错误）。
//     成功后服务端另发 modifyInventory(true) 重建物品（客户端已有 handler），
//     此处不重复处理物品数据。
//////////////////////////////////////////////////////////////////////////////
#include "InheritHandlers.h"

#include "../../IO/UI.h"
#include "../../IO/UITypes/UIInheritance.h"
#include "../../IO/UITypes/InheritState.h"
#include "../../IO/UITypes/UINotice.h"
#include "../../Util/Misc.h"

namespace ms
{
    namespace
    {
        // mode1 结果码文案（2026-11-26 契约）：0成功/1无卷轴/2无源/3无目标/4错误。
        // 中文客户端 UI 文案为 UTF-8 源字面量（与 UIScrollQuality/CashShop 同口径）。
        const char* result_text(int32_t code)
        {
            switch (code)
            {
                case 0: return u8"继承成功，源装备已消耗";
                case 1: return u8"继承失败：没有传承卷轴";
                case 2: return u8"继承失败：没有源装备";
                case 3: return u8"继承失败：没有目标装备";
                case 4: return u8"继承失败：服务端错误";
                default: return u8"继承失败：未知结果";
            }
        }
    }

    void InheritResultHandler::handle(InPacket& recv) const
    {
        // int mode + int code = 8B；不足则整包丢弃。
        if (recv.available() < 8)
        {
            LOG(LOG_WARN, "[INHERIT] result truncated (<8B)");
            return;
        }

        const int32_t mode = recv.read_int();
        const int32_t code = recv.read_int();
        InheritState::get().set_result(mode, code);
        LOG(LOG_DEBUG, "[DBG-INHERIT] result mode=" << mode << " code=" << code);

        if (mode == 0)
        {
            // 开窗校验：code=0 才允许开窗，scrollSlot 取自双击时缓存。
            if (code != 0)
            {
                LOG(LOG_WARN, "[INHERIT] open rejected code=" << code);
                return;
            }
            int32_t scroll_slot = InheritState::get().pending_scroll_slot;
            if (scroll_slot <= 0)
            {
                LOG(LOG_WARN, "[INHERIT] open ack but no pending scrollSlot");
                return;
            }
            UI::get().remove(UIElement::Type::INHERITANCE);
            UI::get().emplace<UIInheritance>(scroll_slot);
            LOG(LOG_DEBUG, "[DBG-INHERIT] open ui scrollSlot=" << scroll_slot);
            return;
        }

        if (mode == 1)
        {
            // 执行结果：UIOk 提示；成功文案与服务端 197 语义一致（源装备消失）。
            UI::get().emplace<UIOk>(result_text(code), [](bool) {});
            return;
        }

        // 未定义 mode：记 WARN，不弹窗、不想象字段。
        LOG(LOG_WARN, "[INHERIT] unknown mode=" << mode << " code=" << code);
    }
}
