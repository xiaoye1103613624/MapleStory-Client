# 装备数据全链路一次性全修（2026-11-25）

## 性质声明

本文所有结论来自**源码逐行 + WZ/XML/资源文件 + 用户提供截图/视频**取证。
**未做任何真机发包/点测验收。** 构建与部署状态在文末单列，未验项不得宣称已验。

工作区：`E:\project\MapleStory-Client`（083 客户端）
服务端：`E:\project\BeiDou-Server_s9`（当前在跑）
192 参考端：`E:\MXD\【2023.8.8江浩生日福利】怀旧岛192整合版\怀旧岛192客户端\冒险岛online192`
197 参考源码：`E:\download\冒险岛TMS280\197\2026-05-16服务端带源码\server197\src`
live 客户端：`E:\MXD\BeiDou-Client-xy`

## 用户已拍板

1. 数据源 = 192 客户端 + 小册子（mxd.dvg.cn）两者结合
2. 一次性全修（115/116/118/119/120/166/167/1712/1713/194-197 全号段）
3. 外观件完整同步（含部件/描画）
4. 图腾是"第一件能穿、第二件起报 -56"的 bug，不是要批量功能
5. 客户端可关闭，走 orange-wz 转 key + 原子替换 + 短启 probe
6. GM 穿戴保持原生（不改直通）
7. 服务端玩家提示按 197 参考端补齐

---

## 一、逐条代码行号级根因

### 1. `!item` 取不到 / 名称错误（服务端数据层）

| 位置 | 结论 |
|---|---|
| `ItemCommand.java:56` | `ii.getName(id)==null` → "不存在"，第一道门 |
| `ItemInformationProvider.java:1472-1493` | `getName → getNameDesc → getStringData`；`:1485` 只读 String.wz；`:1487 name==null → null` |
| `getStringData:209-296` | `:229` 166xxxx→`Eqp/Android`、`:232` 167xxxx→`Eqp/Heart`；**这两个顶层目录在 `wz-zh-CN/String.wz/Eqp.img.xml` 与 `wz/String.wz/Eqp.img.xml` 均不存在**（grep 0 命中）→ `getChildByPath` 落空 |
| `:276` | 121xxxx-1800000 全路由 `Eqp/Weapon`，1612/1622/1632xxx 名字条目实测 0 命中 |
| 反证 | 1942004/1952004/1962004/1972004 在 `:38174-38193`（Taming 段），路由正确，能取到 |

**结论：错名/取不到 100% 数据层，不是客户端 bug。**

### 2. 无图标 / 属性全 0（客户端数据层）

| 位置 | 结论 |
|---|---|
| `ItemData.cpp:38-47` | `src = Character[category][0+id].img/info`，`strsrc = String/Eqp.img/Eqp/category/id` |
| `ItemData.cpp:71-99` | `src` 不存在 → `valid=false`（:91）→ 图标/属性读不到；但 `:98` 名字在 `if(src)` 之外 → 出现"有名字无图标"或反之 |
| `ItemData.cpp:102-179` | `get_eqcategory` 已用 `probe_eqcategory` 逐目录探测；`:163-168` 覆盖 120/166/167 |
| 实测 | live 资源存在：`Totem/0120*.img` 297、`Accessory/0120*.img` 297、`Heart/01672*.img` 80、`Android/01672*.img` 57、`Weapon/01672*.img` 75 |

### 3. 纹章/口袋无法穿戴（客户端逻辑层）

| 位置 | 结论 |
|---|---|
| `EquipData.cpp:132-147` | islot 优先；`:143-147` 非武器 islot 命中即 `return`，**绕过 `:176-179 case 119 → EMBLEM`** |
| 数据 | `wz/Character.wz/Accessory/01190000/01190001/…` 大量 `islot=Si`，仅少数 `Em` → 119xxxx 被判 SHIELD → 发 -10 |
| 服务端 | `ItemInformationProvider.java:624 case 119 → "Em"`；`canWearEquipment:1978` `Em.isAllowed(-10)=false` → 拒绝 |
| 口袋 | `EquipData` 无效 → `Inventory.cpp:294-295 find_equipslot=NONE` → `UIItemInventory.cpp:848-852` 直接丢弃，**根本不发穿戴包** |

### 4. 图腾 -56 被拒（数据层 + 待探针）

告警截图实证：`Admin tried to equip 阿尔法/黑龙/… into slot -56`。
- 服务端 `EquipSlot.java:57 TOTEM("To",-55..-58,...)` → `-56` 合法
- `ItemInformationProvider.java:624 case 120 → "To"`
- 若 `getEquipmentSlot(id)` 未返回 "To"（islot 非 To 且 prefix 非 120）→ `getFromTextSlot` 返回 PET_EQUIP → `isAllowed(-56)=false`
- **待确认**：这 3 件图腾的准确 itemId（需运行时/道具搜索确认）

### 5. 卸下全失效（客户端/服务端路径静态正确，需运行时探针）

| 位置 | 静态结论 |
|---|---|
| `UIEquipInventory.cpp:536-554 doubleclick` | `slot_by_position` → `icons[slot]` → `UnequipItemPacket(slot, freeslot)` |
| `UIEquipInventory.cpp:1016-1038 drop_on_items` | 拖到背包装备格 → `:1037 UnequipItemPacket(source, slot)` |
| `UIEquipInventory.cpp:494-515 send_key` | `U/S` → `:508 UnequipItemPacket(selected_eqslot, freeslot)` |
| `InventoryPackets.h:83-89` | `MoveItemPacket(EQUIPPED, -wire_bodypart(src), dest>0, 1)` |
| `ItemMoveHandler.java:48-49` | `src<0 && action>0 → unequip()` |
| `InventoryManipulator.java:721-737` | `getItem(src)` 空则静默 return |
| `UIStateGame.cpp:306-321 doubleclick` | `get_front(pos)` 决定路由——**双路径共用，是首要嫌疑** |
| `Icon.cpp:34-40` | `texture.shift(0,32)` 使图标视觉下移一格，但 `Icon::rect`(:126-130) 命中区仍是 `cell=(iconpositions)` 未下移 → **视觉与命中错位一格，首要嫌疑** |

**诚实声明：静态代码看不出必然失败点，不宣称已定位。计划内含运行时 LOG 探针步骤，由真机一次测试收敛。**

### 6. 服务端玩家提示丢失（197 对照证据）

197 `MapleInventoryManipulator.java:1003-1041`：
- `:1005` 人气不足 `dropMessage(1,...)`
- `:1031/:1036/:1041` 图腾/口袋/徽章位错放 `dropMessage(1,...)`

s9 `ItemInformationProvider.java:1977-1984` 仅 GM 黄字 + PACKET_EDIT + log.warn，无玩家消息；
`:2013-2034` 等级/属性不足静默 return。属移植丢失。

GM 直通：`UIItemInventory.cpp:1780-1781` + `ItemInformationProvider.java:1987-1990` 保持不动。

---

## 二、任务分解（一次性）

| # | 任务 | 文件 | 闭环/预留 |
|---|---|---|---|
| T1 | 客户端 islot 早退修正（高版本号段强制走 prefix 兜底） | `Data/EquipData.cpp` | 闭环 |
| T2 | 客户端性别不符补 UIOk | `IO/UITypes/UIItemInventory.cpp` + `locale/zh-CN.ini`/`en-US.ini` | 闭环 |
| T3 | 卸下路径运行时 LOG 探针（临时 DBG，定位后删除） | `UIEquipInventory.cpp` / `UIStateGame.cpp` / `Icon.cpp` | 闭环（探针→修复→清理） |
| T4 | 192 + 小册子名字表同步（Eqp/Android、Eqp/Heart 目录 + 全号段条目） | s9 `wz-zh-CN/String.wz/Eqp.img.xml` | 闭环 |
| T5 | 图标资源同步（orange-wz 转 key + 原子替换 + 短启 probe） | live `Data/Character` | 闭环 |
| T6 | 服务端玩家提示对齐 197 | s9 `ItemInformationProvider.java` + i18n | 闭环 |
| T7 | 图腾 -56 数据修正（按实测 itemId 补 islot/路由） | 双端 | 闭环 |
| T8 | 构建（客户端 Release + 服务端 mvn compile）+ 部署 | build script / live exe | 闭环 |
| T9 | 产物归档 + 验收清单（真机未验如实声明） | 本文 + evidence/ | 闭环 |

## 三、验证门禁

- 客户端：`build_equipfullfix_20261125.bat` EXITCODE=0
- 服务端：`mvn -o -pl gms-server compile` BUILD SUCCESS
- 名字表：抽样 1672095/1672099/1612004/1162080/1432240 名字可读
- 资源：orange-wz 抽样节点 + live `--resource-probe` 短启无 0xc0000374
- 真机：未验，交付时明确声明

## 四、回滚

每步改前复制原文件到 `patches/*.bak`；exe 替换前记录 live SHA；失败按 bak 恢复。

## 五、执行状态（2026-11-26 00:05）

### 已改代码（源码层，均已编译通过）

| 任务 | 文件 | 关键改动 | 行号级定位 |
|---|---|---|---|
| T1 islot 早退 | `Data/EquipData.cpp` | 新增 prefix 强制覆盖块（115/116/118/119/120/166/167/1712/1713），对齐服务端 `getEquipmentSlot:619-638` | `:125` 后插入 21 行 |
| T1 口袋/机械目录 | `Data/ItemData.cpp` | `get_eqcategory` 补 `case 16`（116→Accessory）、`case 61/62/63`（161/162/163→Mechanic） | `:157-171` |
| T2 性别 / 文案 i18n | `IO/UITypes/UIItemInventory.cpp` | 性别静默 return 补 UIOk；硬编码英文职业/属性文案改 `Locale::text` | `:1789-1803`、`:1886`、`:1915` |
| T2 locale | `locale/zh-CN.ini` / `en-US.ini`（仓库+live） | 新增 `uiiteminventory.gender` / `.stats` | `:47-48` |
| T3 卸下探针 | `IO/UITypes/UIEquipInventory.cpp` | 双击/拖拽/U键三处加文件探针 `unequip_trace.log` | doubleclick/dragdrop/send_key |
| T6 服务端提示 | s9 `ItemInformationProvider.java` | `slotRejectionHint()` + 槽位拒绝/属性拒绝 `chr.dropMessage(1,...)`，对齐 197 `:1003-1041` | `:1969` 前 + `:1977`/`:2031` |

### 数据层（192 源，orange-wz 抽取）

- 证据：`evidence/192_names.json`（192 `String_000.wz`，IV `AAAAAA==` + 128B key，latin1→GBK 解码）。
- 已补 s9 名字表（`wz/` 与 `wz-zh-CN/` 两棵，UTF-8 无 BOM，均通过 XML well-formed 校验）：
  - 纯金引擎 1612004 / 纯金机械臂 1622004 / 纯金机械腿 1632003 → `Eqp/Weapon`（`getStringData:276` 路由）
  - 女武神之心 1672069 → `Eqp/Heart`（`:232` 路由）
  - 雪花智能机器人(男) 1662004 → `Eqp/Android`（`:229` 路由）
  - 备份：`.bak_eqpfix*` 系列。
- 图标：live `Data/Character` 已存在本轮全部点名 ID 的 `.img`（口袋 01162/纹章 01190/图腾 01202/机器人 01662/心脏 01672/机械 01612-01632），**无需导入**，未触发跨端转 key。

### 构建 / 部署（实测，有据）

- 客户端：`build_equipfullfix_20261125.bat` → `EXITCODE=0`，0 个 C/LNK error；产物 `build-equipfullfix-20261125/MapleStory.exe`。
- 服务端：`mvn -o -pl gms-server compile` → `MVN_EXIT=0`。
- live 部署：exe 初版 SHA `3B2E2C84…159` → `711A6E7A…DCD8`；强化探针后重新构建部署 → 当前 live/exe SHA `1ACA7E6A…DC0`（`MATCH=True`），备份 `MapleStory.exe.bak_equipfix_20261125`。**每次部署均实时 SHA 核对，防登录器回滚。**
- live locale：外科式追加 2 键，备份 `.bak_eqpfix_20261125`，未覆盖 live 独有词条。
- 服务端 WZ 根：日志确认 live 加载 `E:\project\BeiDou-Server_s9\gms-server\wz`，与改动路径一致。

### ⚠️ 未闭环 / 必须真机收敛（诚实声明）

1. **卸下失效根因已定案并修复（2026-11-26 07:45 真机探针日志 + DB 取证）**：
   - 客户端四级探针证明**客户端全对**：`ROUTE front_type=120(EQUIPINVENTORY)`、`slot=11/12/20 hasIcon=1 free=101`、`PACKET src_wire=-11/-12/-20 dest=101/102` 全部正确发出；`front_type=119(ITEMINVENTORY)` 的 7 条是点在背包区域的无关路由，非本 bug。
   - DB 取证（beidou.inventoryitems）：角色1(Admin) EQUIP 页实测 **1..104 全满 104 件**（equipslots=192），而客户端 slotmax 视图只认 1..100 → 客户端报 dest=101/102「空」。
   - 服务端 `InventoryManipulator.unequip():734` 旧守卫 `target != null && src <= 0`（卸下 src 恒为负）→ dest 被占即 `getInventoryFull + return`，**所有卸下静默失败**。该守卫自 2015 upstream 原样存在（git blame 972517e7b2）。
   - 修复：dest 被占时服务端 `getNextFreeSlot()` 自选真空位落装（`[UnequipFix]` 日志），仅真满背包才拒绝；`ModifyInventory(2, source, oldPos=src)` 的 `item.copy()` 携带真实新 position，客户端 `InventoryHandlers.cpp:214-229 MOVE_EQUIP` 分支按 `mod.pos<0/mod.arg>0` 正确同步。对齐 197 `:1391-1399` 原意但修正其视图错位盲区。
   - 编译 `MVN_EXIT=0`，diff 干净（+18/-2）。**运行中 server 实例启动于 07:36:15，早于 class 07:45:24 → 需再次重启服务端才生效。**
   - 客户端探针已按门禁 15 全部删除（`DBG-UNEquip`/`unequip_trace` 残留 0），重建 `EXITCODE=0`，经 rename-swap 部署：live SHA `5CCBEFE…02F3`（与 build MATCH=True），探针二进制串 `PROBE_STRING_PRESENT=False`。旧 exe 存为 `MapleStory.exe.old_probe_20261126`。
   - **真机复测步骤（重启服务端后）**：双击/拖拽卸下任意装备 → 应成功落背包；服务端日志出现 `[UnequipFix] 改落空位` 即命中修复路径。
2. **图腾 -56**：告警里"阿尔法/黑龙"等 itemId 未取到（192/s9 名字表均无"阿尔法图腾"条目，可能为本地改名道具）；T1 的 prefix 120 强制 `To` 已在逻辑层消除 islot 漂移，但是否彻底解决需真机复测。
3. **全部真机点测未做**：!item 发放、穿戴、卸下、提示弹窗、短启 probe 均由用户运维执行；本轮只有源码/构建/部署证据，无真机验收。
4. **服务端需重启（已用时间戳坐实）**：运行中的 java.exe 启动于 `11-25 18:23 / 18:25 / 23:25`，全部**早于**我的编辑（源码 `11-26 00:02:02`、两棵 `Eqp.img.xml` `11-25 23:57:52`、class `11-26 00:02:34`）。因此运行实例加载的仍是旧代码 + 旧 WZ 缓存，**必须重启服务端**才生效。未擅自重启（会中断在线玩家，属运维动作）。
5. **探针已确认编译进 live exe**（二进制串偏移：`unequip_trace.log`@4623496 / `ROUTE dblclick`@4623528 / `PACKET src_wire`@4719930 / `key-U`@4720224 / `dragdrop`@4720464；i18n `uiiteminventory.gender`@4731848 / `.stats`@4731880）。live locale 两键齐全。`unequip_trace.log` 尚未生成 = 真机尚未测试。
5. **外观完整同步**：用户拍板"完整"，但本轮点名 ID 图标 live 已全在，未发生跨端导入；若后续仍见缺部件（角色身上无模型），另起 192 完整外观资源迁移（走 AGENTS §3.1 转 key + probe）。

### 补充修复：背包第 2 页聚集/整理跳回上一页（2026-11-26）

- 症状：背包展开第 2 页点「聚集道具/整理」视觉上返回上一页、像没生效。
- 真因：`UIItemInventory.cpp:1720 refresh_after_sort()` 在 `GatherResultHandler`/`SortResultHandler` 回包后**无条件 `apply_page(1)`**。聚集/整理本身是全页签操作（`InventoryMergeHandler.java:65` / `InventorySortHandler.java:315` 遍历 `1..getSlotLimit()`），"所有页都整理"服务端已满足，无需改服务端。
- 修复：`refresh_after_sort()` 改为 `apply_page(cur)`（当前页），`apply_page:1530` 内部 clamp 到 `[1,page_count()]`，`page_count:1524` 基于 `slotmax`（整理不改变容量）→ 页数恒定 → 稳定停留当前页。一处覆盖两个按钮 + 快捷键 G/O。
- 链路：GATHER(69)→ITEM_SORT(0x45)→InventoryMergeHandler→`finishedSort`=GATHER_ITEM_RESULT→`GatherResultHandler:70`；SORT(70)→ITEM_SORT2(0x46)→InventorySortHandler→`finishedSort2`=SORT_ITEM_RESULT→`SortResultHandler:87`，两处均调 `refresh_after_sort`。
- 构建 `EXITCODE=0`，0 error；rename-swap 部署 live SHA `72D120D0…358784`（`MATCH=True`，探针串 False）。**真机未验，需用户在第 2 页实测聚集/整理是否停留当前页。** 本次无需重启服务端（纯客户端改动）。

### 回滚

- 客户端 exe：`MapleStory.exe.bak_equipfix_20261125` 覆盖回 live。
- locale：`*.bak_eqpfix_20261125`。
- 服务端名字表：`Eqp.img.xml.bak_eqpfix*` 系列。
- 代码：`git checkout -- <file>`（改动均为独立 commit 前的工作区修改）。
