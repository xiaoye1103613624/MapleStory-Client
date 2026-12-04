# 本会话欠账清账（2026-12-04 16:34）

> 用户质问"之前说的问题怎么还有没修改的"。翻账找出4项用户全选补做，全部完成。真机未验。

## 已部署
- 客户端 SHA 3449c987ce0c82730f6bfbd7e7d1c8956a6a8af87d8004ffdf8abe19d4772acb，T+8s一致，备份_backup_debts_20261204_163418（含F9改动）。
- 服务端 jar e4a5c2a23359c77a（16:27打包，含卸下回槽+NPE1/2+VCore全部改动，class mtime全16:26，jar内VCoreService/StorageBag/InventoryManipulator.class + V1.11.43/44 SQL齐全）——**服务端重启由用户执行**。

## 四项欠账（用户全选）
1. **卸下装备自动回扩展背包原槽**（UNEQUIP-RETURN-FIX-20261204.md）：错误归因纠正——不是"客户端无法区分"(UIBagWindow.cpp:937/940-943证伪)，真障碍是DEPOSIT被accepts(kind0=false)拦截+服务端无来源记录。修=StorageBag加UNEQUIP_RETURN映射、WITHDRAW记来源、unequip归还原槽。服务端约30行，客户端零改。内存态边界：重启后映射丢失。
2. **核心+5真机可见**（VCore server案B）：纠正"VCore是stub"误判——s9 VCore完整且class全在。真断点①PlayerLoggedinHandler登录无VCoreService.load/listPacket②DB唯一核心skill1=400001000匹配不上玩家主动技+level=1。修=登录下发0x3771+ensureInitialCores动态按已学技能生成level=5核心(不硬编码)+V1.11.44 seed SQL(不建表)。
3. **1141501补H2**：282服务端XML有真节点但**客户端_Canvas无icon/hit资源**→按不臆造原则跳过(有确切证据)。SkillBook.cpp尾号集合保持不变。
4. **532火炮+F9**：532映射正确(282 VCore.img coreGroup/532存在)，真缺口=FIFTH_JOB_SKILLS无532键致六转入口不显示→hasFifthSkills加job532已学5341500特判；F9从空壳TreasureBox改toggle扩展背包(UIMiscShells.cpp:6393)。

## 真机未验/边界
- 客户端重登读新exe；服务端重启读NPE+卸下回槽+VCore jar。
- VCore核心+5是本端语义转接(客户端契约skill1=技能id/level=加成量)，非197原版vcoreid映射，已注明。
- 卸下回槽内存映射重启丢失；1141501因资源缺失未补；532火炮5/6转入口真机未验。
- seed SQL未执行(测试数据口径)；VCore saveAll先删后插原id=2会重建。
- 未git commit。live SHA实时核(本次3449c987)。
