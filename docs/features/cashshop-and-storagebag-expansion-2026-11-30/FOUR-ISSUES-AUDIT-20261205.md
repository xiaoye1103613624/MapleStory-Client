# 扩展背包4项第三轮审计（2026-12-05 16:00）

> 用户4项：①扩展→角色指定空槽顺延 ②同道具未达上限不叠加 ③两背包同类道具移动应交换空间 ④卡片显示通用图标非iconRaw。默认当前端验收。三路审计（两路有结论）。真机未验。

## 版本核对
- live SHA 9ff8eaf6（≠我部署4763ee7b，并发覆盖常态）；服务端jar 39191a28（≠我打包b34c2f4）。不甩锅，直接查源码逻辑。
- WITHDRAW目标槽字段其实齐全：BagPackets.h:40-48 withdraw第4参target_inv_slot + 服务端case1:204-207读targetInvSlot + placeInInventory:117-133。不是"没加字段"，是逻辑缺陷。

## ① 指定空槽顺延真根因（服务端单点）
- placeInInventory:121 先addFromDrop(落位)；InventoryManipulator.addFromDropInternal:210-227 对可堆叠同类先扫已有槽合并、:220 item.position改成已有栈位置；:125 目标空return true保留addFromDrop结果 → 道具留在已有栈/firstFree，不到用户点名空槽。
- 即便进:128 move，sSlot已是合并后槽，误移另一格。
- **修复**：不走"先落再move"；加InventoryManipulator.addFromDrop指定槽重载（可堆叠同类合并跳过targetInvSlot、剩余量inv.addItemAt(item,targetInvSlot)）。wire已支持第4参，无需新协议。

## ②③ 同道具不叠加 + 两背包交换（共用根因：storeAt占用拒绝）
- StorageBag.storeAt:278-280 slots.containsKey(slot)直接return false（D1=A设计），无同类合并、无交换；DEPOSIT case2:297-299→失败→:305 addFromDrop回滚="什么都没发生"。store(:254-265)也无同类合并。
- **修复**：
  - ②同类合并：storeAt遇existing同itemId、非Equip/非rechargeable、quantity+<=slotMax → 合并return true（slotMax由handler传入或StorageBag按itemId查）。
  - ③异类/满栈交换：handler case2在storeAt前检测目标占用——同类未满→合并；否则swap：toStore落袋该槽、被占B从袋取出addFromDrop回角色背包A原槽，skip回滚。纯服务端内部实现，复用action2三参，无需新wire。
  - 影响面小：storeAt唯一调用点case2:298；事务性在共享锁内已原子。

## ④ 卡片iconRaw（客户端一行）
- UIBagWindow.cpp:415 `ItemData::get(it.itemId).get_icon(it.cash)`——cash=false卡片→get_icon(false)=通用卡icon。
- 全仓统一口径 ItemData.cpp:331-338 get_display_icon(id)：prefix228/229/238走raw=true。原生背包UIItemInventory.cpp:657已用get_display_icon（行号校准：混合编码，真实657非717/638）。
- iconRaw资源：orange-wz实测live Data/Item/Consume/0238.img/<id>/info/iconRaw 是真CANVAS PNG(27×27 ARGB4444带怪物图)。
- **修复**：UIBagWindow.cpp:415改 `ItemData::get_display_icon(it.itemId)`（方案①，与全仓20+处统一；现金道具图标会连带变化但符合项目口径）。tooltip(:830-839→ItemTooltip.cpp:67已get_display_icon)、拖拽图标复用同实例无需改。

## 待实现
两路：服务端①②③（placeInInventory指定槽+storeAt合并/swap）、客户端④（一行）。两端编译部署核SHA。真机未验。
