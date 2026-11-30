# 宠物技能 / 自动药水 / 宠物拾取 — 2026-11-30

> 用户问这三项。端到端只读审计 + 一项（宠物拾取）完整实现。全部源码证据，**未真机点测**。

## 1. 宠物技能 —— 原生独有、两端都没实现（维持不碰）
- 客户端 `PetPackets.h` 9 个包无宠物技能包；全仓 grep `PetSkill`=0；`PetCommandHandler`（MapObjectHandlers.cpp:1267-1282）只把 mode 当 stance。
- 服务端 `RecvOpcode/SendOpcode` 无 PET_SKILL opcode，`PacketProcessor:249-267` 无注册；`PacketCreator.java:654` 写死 `writeShort(0) // PetSkill`。
- 原生 Angel `CPet::GetUpgradePetSkill @0x705db3` + `AutoSpeakingByEvent`（&0x100）当前端整族缺（pet-summon-angel-calibration README:125 B08 ❌）。
- **判定**：需两端扩协议的高版本原生功能，超出安全范围，维持预留。

## 2. 自动药水 —— 现代链通、旧链死包（维持现状）
- **现代链（服务端驱动，源码全通）**：`SetHpMpAlertPacket`（MiscOutPackets.h:70-79）→ 服务端 `SetHpMpAlertHandler` → `PetAutopotProcessor.java:83-214` → `AUTO_HP_POT/MP_POT`(336/337) → 客户端 PlayerHandlers.cpp:466-492 绑定。UI 在 UIOptionMenu.cpp:1442-1457 + UIKeyConfig.cpp:1003-1030。受服务端 config `use_server_auto_pot`（默认 false）门控。
- **旧链 PetAutoPotPacket(171) 死包**：PetPackets.h:117-131 有定义但零 dispatch；SoftKey P 分支空壳（UIMiscShells.cpp:6450-6452）。服务端 PetAutoPotHandler 已注册（PacketProcessor:266），缺口纯在客户端输入 UI。维持预留（无输入 UI，不造假接线）。

## 3. 宠物拾取 —— 完整实现（本轮）
审计发现 `try_pet_loot()` 是死代码（Stage.cpp:472 注释掉），且缺 PetEquipState 装备门——盲目启用会 100ms 刷 PET_LOOT 被服务端静默丢弃（这是上批故意关的原因）。
- **服务端判定极简**（Character.java:5629-5643）：只看宠物装备 slot 有无装备（`getItem(slot)!=null`），不查道具 flag。
- s9 宠物装备槽（ItemConstants.java:373-380）：ItemPouch pet0/1/2 = -122/-133/-141，MesoMagnet = -123/-134/-142（下行取反即 EQUIPPED key 122/133/141、123/134/142）。
- **实现**（Stage.cpp try_pet_loot）：
  - 每个 PetLook[i] 有 itemid+uid（=已召唤）且装了 ItemPouch 或 MesoMagnet（固定 key 表）才发 PET_LOOT——只发有效包，不刷。
  - 100ms 节流（pet_loot_cd_），`Stage.cpp:472` 解除注释启用。
  - drop 类型（金币/物品）+ 距离 + 排除列表的精确裁决全部交服务端 PetLootHandler.java:52-96（已完整）。
  - 手动 Z 拾取仍恒发 PICKUP_ITEM(202)，与本函数互不干扰。
- 未做（超出"辅助门"范围）：MinMS 的 PetEquipState 全套（pickup_radius 半径/金币物品分流/owner-party 过滤/drop 类型预判）——服务端已权威裁决，客户端无需重复；若真机发现拾取行为不符再按 MinMS:1011-1077 补。
- 过时文档：`pet-summon-angel-calibration README:103/216` 和 `native-pet-restore` 把 PET_LOOT 标"销案"引用 Stage.cpp:491（现为无关代码），已失效——真实 dispatch 在本函数。

## 部署状态
- 构建 EXITCODE=0，产物 SHA `928cc64413289a532e307c8bb7405a63bc4eb8dccfc10d427e35d06fa43f4f6e`，11:05 部署 T+8s 一致；备份 `_backup_petloot_20261130_110543\`。未真机点测。

## 验收（用户真机）
1. 给宠物装上 ItemPouch/MesoMagnet，召唤后走过掉落物 → 宠物自动捡起。
2. 未装拾取袋的宠物不刷包、不影响手动 Z 拾取。
3. 宠物技能/旧自动药水：维持不可用（已知预留）。
