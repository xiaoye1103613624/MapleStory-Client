# 现金装备穿戴/对比修复 — 2026-11-30

> 用户反馈：现金戒指双击"消失一个"、其他戒指没反应、鞋子时装穿不上、现金与普通互相装备对比。
> 结论：**用户判断正确**。我上轮（commit 961aab85）只改了发包让现金装发 `-(BP+100)`，
> 却没搬 MinMS 的"现金层"实现——半迁移导致现金装穿到镜像位后，客户端存储/显示/选槽全按普通 key 处理。
> live exe SHA `16df5852bd696e4500fc8fbe6ce1a0f91ca83377e11f70c228cb67e842af89e3`（09:55 部署 T+8s 一致），
> 备份 `_backup_cashlayer_20261130_095542\`。**未真机点测**，需用户验收。

## 真因（源码铁证，subagent 端到端）
- 发包正确：`InventoryPackets.h:77-79` 现金发 `-(wire_bodypart+100)`；s9 `EquipSlot.isAllowed(cash && slot==allow-100)` 明确放行镜像位（-112/-107/-152 等）；s9 与 S10 一致。**协议层无冲突**。
- 客户端缺现金层（P0）：下行现金装按绝对值存入 EQUIPPED key=112/107/152，但三处只读普通 key：
  - `UIEquipInventory.cpp:468-485 update_slot` 只查 BP → 现金装不显示（"消失"）。
  - `Player.cpp:326-332 change_equip` 只查 BP → 外观不覆盖/被移除。
  - `Inventory.cpp:290-331 find_equipslot` 用 `has_equipped(BP)` → 现金位被当空位（"再双击没反应/继续找位"）。
- MinMS 对照有完整四件套：`to_cash_equipped`/`has_layer_equipped`/`visual_from_equipped`/`update_slot` 优先 cash_pos；当前客户端全缺（grep 0）。
- P1（未坐实）：若具体道具 `EquipData::is_cash()`=false → 发普通槽顶替（"恶魔戒指消失一个"=旧戒被顶回背包）。需具体 itemid + orange-wz 查 info/cash 才能确认。
- 排除：戒指槽数值无冲突（12/13/15/16/52/53 唯一）、RING5/6 图标坐标非 (0,0)、用户新增槽位（-52/-53/-33/-51）三端自洽，非症状来源。

## 改动（一次性，4 处）
1. `Inventory.cpp find_equipslot`：加 `taken(slot)` = `has_equipped(slot + (is_cash?100:0))`，11 处 `has_equipped` 全改分层判断 → 现金装选现金位，不抢普通位。
2. `UIEquipInventory.cpp update_slot`：优先查 cash key=100+BP，有现金装显示现金装（带角标），否则普通装。
3. `Player.cpp change_equip`：普通位变动时若同 BP 有现金装，外观保持/显示现金装（现金覆盖普通）。
4. `EquipTooltip.cpp` 装备对比大类型门控（两处）：对比槽 key = `eqslot + (is_cash?100:0)` → 现金只与现金比、普通只与普通比（原生/MinMS 行为，现金不交叉对比）。

## 未做/边界
- 卸下路径 `UIEquipInventory::drop/remove` 的分层（MinMS 卸下优先 cash_pos）——本次只做了"穿/显示/对比/选槽"，若卸下现金装异常需再补。
- 具体现金装 `info/cash` 未坐实（用户未给 itemid）；若某件仍穿不上，请给 itemid 定点查。
- 原生/MinMS 仅 4 戒，用户加的 RING5/6/POCKET/PENDANT2 属 s9 扩展，三端一致，不影响。

## 验收（用户真机）
1. 恶魔戒指/其他现金戒指双击后正常穿上、显示在对应槽（不再消失/无反应）。
2. 现金鞋时装能穿上。
3. 普通装与现金装同 BP 共存（现金覆盖外观、装备窗显示现金带角标）。
4. 悬浮现金装只与已穿现金装对比、不与普通装比；普通装同理。
