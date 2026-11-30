# 现金宠物（5000000+）逻辑审计与修复 — 2026-11-30

> 用户问"宠物现金道具相关逻辑有问题嘛"。端到端只读审计结论：**有问题**，含 2 处由我上轮 cash-layer 改动直接引入的回归（已修）、3 处高优先级既有缺口（部分修、部分预留）。
> 全部为源码 + orange-wz live 资源静态证据，**未真机点测/抓包**。
> live exe SHA `38a0681772582fbd05c75147d067692891fe6f060fffcb8704eb6e2b11c6335e`（10:27 部署 T+8s 一致），备份 `_backup_cashpet_20261130_102724\`。

## P0 — 我上轮 cash-layer 引入的回归（已修）
1. `UIEquipInventory.cpp:472-474` update_slot 的 `cash_slot=slot+100` 对 POCKET(33) 读 key=133（现金 2 号宠拾取袋，PetBodyPart.h:42-43），串进角色口袋槽。
   修：POCKET 跳过现金层。
2. `Player.cpp:330-337` change_equip 的 `slot+100` 同样把 133 宠装塞进角色外观容器。
   修：排除宠物 BP 范围 21..48（含 POCKET=33）+ 133。

## P1 — 既有缺口
3. **跟随主人速度位值错（已修）**：`PetLook.h:96 PET_OWNER_SPEED` 旧值 0x04，注释冒充 MinMS——实际 MinMS `Pet.h:12` 与 s9 `Pet.java:58` 均为 **0x01** → `follows_owner_speed()` 恒 false。已改 0x04→0x01。
   - 剩余预留：`ItemParser.cpp:62 skip(18)` 丢掉背包宠 attribute、`Char::add_pet` 的 attr 参数无人传 → 即使位值对，OWNER_SPEED 仍无数据源。需扩 Pet 结构 + add_pet 签名一路传，风险/工作量较大，本轮不做。
4. **3 个现金宠物 c2s 死包 + SoftKey 全空（预留）**：`PetChatPacket`/`PetAutoPotPacket`/`PetExcludeItemsPacket`（PetPackets.h:73/119/135）零 dispatch；`UIMiscShells.cpp:6437-6453` 宠物 SoftKey R/N/C/T/E/P 全空壳；`UsePetNameTagPacket` 零调用、`PetNameChangeHandler` 读 tag 后 (void) 丢弃。
   - 这些是现金宠物改名/聊天/自动补血/排除物品交互。此前审计已判"无文本输入 UI，禁止想象接线"，本轮维持预留。
5. **宠物装备现金镜像层缺失（已修）**：
   - `EquipPetItemPacket`（InventoryPackets.h:96-102）加 `bool cash=false` → 发 `-(bodypart + (cash?100:0))`；调用点 `UIEquipInventory.cpp:659-661` 用 `ItemData::is_cashitem()` 传值。
   - `pet_equipped_itemid`（:1065-1071）改为优先现金镜像（cash_mirror=bp+100），现金覆盖普通。
   - `update_pet_slot`（:1082-1086）补 `set_cash` 角标。

## P2（未做，低优先）
- hungry 动画死代码（PetLook 有加载/绘制但 `set_hungry` 无调用；live 资源 hungry 存在）。
- 改名名牌标志丢弃（`MapObjectHandlers.cpp:1256` (void)tag）。
- 宠物 `info/price` 节点缺失（不影响商城列表价，走服务端 row.price）。

## 已澄清无 bug 的区域（orange-wz live 实查）
- ItemData.cpp case 5 的 500xxxx 路由（上轮已修）正确：5000000/5000001/5000020 的 icon/iconRaw/cash=1/name/desc 齐备；背包/商城角标正常。
- SpawnPet 字段序（MapObjectHandlers.cpp:488-518）与服务端 addPetInfo 逐字段对齐；uid 8→4 收窄是有意设计（s9 CashIdGenerator 产 int32）。

## 改动文件
Character/Player.cpp、Character/Look/PetLook.h、IO/UITypes/UIEquipInventory.cpp、Net/Packets/InventoryPackets.h。
构建 EXITCODE=0，产物 SHA `38a06817…`，10:27 部署 T+8s 一致。

## 验收（用户真机）
1. 角色口袋槽不再显示现金宠拾取袋；角色外观不再被宠装污染。
2. 现金宠装与普通宠装同 BP 可共存（现金覆盖、带角标）。
3. 跟随主人速度（若有 OWNER_SPEED 宠）：位值已对，但数据源预留——若该功能仍不动属已知预留。
4. 现金宠物改名/聊天/自动补血：仍不可用（预留，需文本输入 UI）。
