# 怪物手册全链路查证总结（2026-12-01）

只读取证（客户端 UIMonsterBook 747行 + 服务端数据链 + Angel IDB 注释 + orange-wz 资源），**真机未点测**。用户7问逐条结论。

## 问1：是不是书一样分左右两页？
✅ 是。`UIMonsterBook.cpp:120 dimension=516x349`、`backgrnd 475x349` 书本底；左页=搜索+5×5卡片格(cardSlot)，右页=选中怪名/HP/MP+RightTab。资源节点 h:5-9 有 orange-wz 实测清单（backgrnd/cardSlot/infoPage/select/cover/fullMark/icon0..7/LeftTab0..8/RightTab0..3/BtClose/BtSearch/arrow*）。

## 问2：左侧一排标签的功能含义？（分类 or 功能切换）
✅ **是分类筛选**。`UIMonsterBook.h:120 NOTE_COUNT=9`（LeftTab 0..8）；`note_category_of`(cpp:211-223) = `card_suffix/1000` 钳到 0..8（对齐 Angel LoadCard@0x6848a6）；点选 `set_note`(cpp:501) → `apply_note_filter`(cpp:283-316) 按分类过滤卡片；`sync_note_indicators`(:237) 让"有卡的标签亮"（UpdateCheckList@0x867be6）。**不是功能切换，是 9 类怪物分类筛选**。

## 问3：手册中应有未收集和已收集怪物卡片显示？
⚠️ **只显示已收集，无未收集占位**。`draw`(cpp:551-573) 遍历 `cards`（=玩家持有，load_cards:225-234 从 MonsterBook.get_cards()），**没有全图鉴的未收集格子**。服务端下发也只有已收集卡（PacketCreator.addMonsterBookInfo:872-881 逐卡 cardid%10000+level）。原生 v83 手册是否显示未收集占位需真机/IDA 进一步确认——当前实现是"收集到什么显示什么"。

## 问4：收集满和未满是不是不同？
⚠️ **部分体现**。
- 单卡满级(level>=5)：画 fullMark 7×11 角标（cpp:571-572），服务端 addCard 上限5（MonsterBook.java:60-96）。
- 右页底 fullMark(cpp:585-586)：**无条件画**（不判断是否真收集满）——疑点，可能是"全套标记"占位。
- 服务端**无全图鉴完成概念**：grep completeBook/集满 无命中；只有数量阈值任务(MonsterBookCountRequirement:42-51) + 图鉴等级(MonsterBook.calculateLevel:98-113)。**没有收齐奖励/cover 收集解锁**（MonsterBookCoverHandler:32 只校验 238 前缀，不查是否已收集）。

## 问5：右侧标签是不是展示怪物信息？
⚠️ **是，但信息简略**。RightTab 4 页签（cpp:640-655）：
- tab0 基本情报：书级统计（手册等级/登记数/特殊/一般/书签，refresh_info:353-380）
- tab1 地图：显示 mob MonsterBook.img/map 的 **地图 id 数字**（cpp:407-416 get_integer，非地图名）
- tab2 掉落：显示 reward 的 **itemId 数字**（cpp:422-431 get_integer，非道具名）
- tab3 编号：显示卡片 id（cpp:433-435）
- 右页固定怪名 + `HP:???` / `MP:???`（cpp:389-395，本端无 Mob 数值源，注释称对齐原生）

## 问6：整体功能是不是没完全闭环？
**结论：主干闭环，但有明确缺口，非完全闭环。**

| 维度 | 分级 | 证据 |
|---|---|---|
| 数据下发 | B 基本闭环 | 集合/数量/等级/cover/增量回包齐全（PacketCreator:872-881/3209-3214/6691-6716） |
| 收包 | C+ 部分闭环 | 只有封面 0x39；加卡无独立 handler（走道具使用 Character.applyConsumeOnPickup:2096-2139 / UseItemHandler:111-117） |
| 落库 | B+ 闭环 | monsterbook upsert(MonsterBook.saveCards:180-202) + characters.monsterbookcover |
| 掉落/使用 | B- 闭环但被动 | 掉率加成+拾取自动/手动用卡→addCard；无 mobid→cardid 自动掉卡（全靠 drop_data） |
| 收集满 | D 缺口 | 无全图鉴完成/奖励/cover 收集解锁 |
| 客户端展示 | 部分闭环 | 卡片格只显示已收集；右tab信息是数字；HP/MP 恒??? |
| **搜索** | ❌ **空实现** | BtSearch case(cpp:605-612) 直接 return，注释称"原生无 search handler，本端不自创" |

## 问7：个别UI问题 + 带不带搜索？
- **搜索：按钮画了但点了没反应**（BtSearch 空实现）。IDA 取证注释(cpp:607-610)：Angel 具名方法无 Search handler、全库字符串无 MonsterBook 搜索 → 原生 v83 可能确实无搜索功能。高版本是否有搜索需另行取证。
- **UI疑点**：①右页底 fullMark 无条件画；②右tab地图/掉落显示数字非名字；③HP/MP 恒???；④卡片 icon 按 `i%8` 循环取占位图（cpp:560），非怪物实际图标。

## 防丢失判据
1. 服务端协议：monsterbook 下发只发 cardid%10000（低4位），客户端需补 2380000 前缀（cpp:689/713 已处理）。
2. 加卡上限 level=5，满级角标 fullMark；图鉴等级公式客户端本地复刻(refresh_info:364-371)与服务端 MonsterBook.calculateLevel 一致。
3. 封面 wire = 0 或 238xxxx（MonsterBookCoverHandler:32），客户端 C/右键已对齐。
4. 若补"未收集占位/搜索/全图鉴完成"，属新增功能（原生 v83 未必有），需用户拍板范围 + IDA 高版本取证，不臆造。

## 诚实边界
全部源码/SQL/资源静态证据，**未真机发包、未点测、未抓包**；服务端 sendPacket ≠ 客户端正确显示。原生 v83 是否有未收集占位/搜索，仅凭 Angel 具名方法 + 字符串取证（可能为未具名 handler），非 100% 定论。本轮只读取证，未改任何代码。
