# 卸下装备自动回扩展背包原槽（2026-12-04 16:08）

> 用户质问"之前说的问题怎么还有没修改的"——翻账发现此项(BAG-7FIX标的"服务端依赖未实现")是错误归因导致的停摆。本轮查清并修复。真机未验。

## 错误归因纠正
- BAG-7FIX:20 原话"服务端无direct-equip/回槽action，客户端无法可靠区分穿上/卸下"——后半句被 UIBagWindow.cpp:937/940-943 证伪（客户端明确记录 pending_equip_*）。
- 真正障碍：①DEPOSIT被 StorageBag.accepts(StorageBag.java:303 case0=false 装备不进扩展背包)拦截 ②服务端无来源记录(Item.java:37-48无origin字段、BagWindowHandler WITHDRAW时刻丢弃来源)。

## 真根因验证（file:line）
- 卸下链路：UIEquipInventory.cpp:609/614→UnequipItemPacket→服务端 ItemMoveHandler:43-51→InventoryManipulator.unequip:721-807，装备恒落角色背包EQUIP(:769-770)。
- live DB实证：type=10 有5件装备(1002104/1002357×3/1002610)，用户场景成立（扩展背包kind0确有装备可双击穿）。

## 修复（服务端约30行，客户端零改动）
1) StorageBag.java:67 加静态 `UNEQUIP_RETURN` ConcurrentHashMap(item identityHashCode → charId/kind/slot)；:75 recordUnequipReturn()；:79 returnToBagOnUnequip()（load+lock+restore原槽+save+清映射）。内存态，重启丢失=已知边界。
2) BagWindowHandler.java:163 WITHDRAW成功且整件取出(wholeOut)时 recordUnequipReturn。
3) InventoryManipulator.java:41 import StorageBag；:771-790 unequip落位前查映射，命中则归还扩展背包+modifyInventory(REMOVE)清角色EQUIP视图+跳过eqpInv落位；未命中走原逻辑。
- 不放宽accepts(kind0)=false（会让AUTO误收全部装备，违背用户拍板的用途分类）。

## 编译打包
mvn compile EXITCODE=0，StorageBag.class/InventoryManipulator.class 16:08 新；package EXITCODE=0，jar 0f3b3ccafe6f2fe0（16:08）。**服务端重启由用户执行**。

## 真机未验/边界
- 内存映射：服务端重启/跨重启穿戴装备后卸下，来源丢失→回不到扩展背包（彻底解决需DB加origin字段，更大改动，未做）。
- type=10 5件装备能否真机双击穿戴、restore后UI同步需真机验证。
- 未git commit/未部署/未碰DB。
