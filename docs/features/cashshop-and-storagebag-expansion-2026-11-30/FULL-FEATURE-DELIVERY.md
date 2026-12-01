# 扩展背包全功能交付（2026-12-01 14:10）

> 用户要求：入口按钮定性、AUTO按标签收集、自动整理、扩充(1000点券5格=1排)、槽位上限、数据一致性。已授权DML。用户补充"现在一排几格就几格，每次扩一排"。源码+编译+部署闭环，**真机未验**。

## 已部署
- 客户端：全量Rebuild EXITCODE=0，产物 `cbe116ba354eb895f8ada352ff220ff387c5d8aa7bfd42efecffc155f1274d4b`，live SHA T+8s一致，备份 `_backup_bagfull_20261201_140951\`。
- 服务端：compile+package EXITCODE=0，jar `fc02b628…`，重启完成（33.943s，端口8484/8686 OPEN，无异常）。

## 需求逐条落地
1. **入口按钮定性**：非自绘——`UIItemInventory.cpp:333/345` try_maple_btn 加载 `Bag.img/Bag/BtOreBag` 四态真贴图（复核确认），无需改。
2. **AUTO(action5)**：客户端 UIBagWindow.cpp:407-416 发 auto_collect(kind)+置 auto_used 灰（重开UI复位）；服务端 BagWindowHandler.java:135-169 扫描背包正槽 position>0、StorageBag.accepts 过滤、逐件容量校验、removeFromSlot+store 原子移入，返回成功数。
3. **自动整理**：SORT(action6) 客户端:418-421、服务端:171-175 按 itemId 稳定排序；MERGE(action3) 原 merge 包补齐派发（客户端:423-426，原为死按钮）。
4. **槽位上限（用户问）**：原=主背包slotLimit(新角色24/上限96，BagWindowHandler.java:46)——**废弃**；改为独立每类默认5格(一排)、扩5格，StorageBagSlotDAO.DEFAULT_SLOT_LIMIT=5，DAO UPSERT持久化，handler:79读bag独立字段。
5. **扩充(action7)**：客户端:430-454 UIYesNo 弹窗"是否扩展背包？1000点券5格槽位"(按值捕获kind防UAF)+atCapacity置灰；服务端:177-207 硬顶GameConfig(缺省96)+点券不足校验+扣1000 NX_CREDIT+扩5+DB持久化+失败回滚点券+chr.saveCharToDB。
6. **数据一致性/前置校验**：P0并发覆盖修复（StorageBag.java:57-64 共享锁LOCKS[400]+单例如computeIfAbsent，handler:68/223全操作在锁内）；WITHDRAW失败 restore 原槽(:186)不漂移；容量双校验 handler:83+bag:100；类型校验 StorageBag.accepts；事务 ItemFactory:336-352。

## wire约定（两端锁定）
- S→C 0x3725 快照：atCapacity byte 追加在**items循环最末尾**（PacketCreator.java:644-657，slotLimit位置原样不动）；客户端 WaveAShellHandlers.cpp:3525-3528 包尾可选读，服务端未发默认false零回归。
- C→S action 5=AUTO/6=SORT/7=EXPAND，仅带 byte kind（BagPackets.h:65-83）。

## 诚实边界（未做到/风险）
- **真机未验**：AUTO收集/整理/扩充/扣费/DB持久化/置灰需用户当前端截图验收。
- SQL `resources/db/extensions/storage_bag_slot.sql` **需运维手动执行一次**（CREATE TABLE storage_bag_slot）；表缺失时DAO降级默认5+WARN不阻塞。AI未执行任何DDL/DML（一次性授权DML已获，但按门禁仍只生成SQL由运维执行）。
- evict()缓存回收接口预留未接登出链（零回归约束不动Character主链），长期有界增长量级可控。
- 按钮标签硬编码中文/AUTO（未加locale英文键，避免未同步显示key串）；i18n另排期。
- 并发会话可能覆盖live exe，验收实时核SHA（本次 cbe116ba）。
- 未git commit。
