# 收纳背包 StorageBag 稀疏定长存储改造开发文档（SPARSE-STORAGE-PLAN）

> 版本：2026-12-04 · 性质：**READ-ONLY 取证 + 详细设计文档**（本轮零产品文件修改，唯一新增本文档）
> 上游依据：`EIGHT-ISSUES-AUDIT-20261204.md` §① 空槽顺延根因
> 双端仓库：客户端 `E:\project\MapleStory-Client` / 服务端 `E:\project\BeiDou-Server_s9`
> **真机未验声明：本文所有结论均为源码/Wire/DB schema 静态取证，未经真机发包验收。任何"可交付"判断须以真机双端日志 + 快照回包证据为准。**

---

## §0 执行摘要（顶层设计结论）

用户拍板：把 StorageBag 从"紧凑 list（slot=下标，无 null 洞）"改为"稀疏定长存储"，真支持"拖到任意空槽就放那个空槽"。

取证后的**核心结论（三条，全部有行号证据）**：

| 结论 | 证据 | 影响 |
| --- | --- | --- |
| ① 病根在数据结构，不在 wire、不在 DB | `StorageBag.java:110-111` 紧凑 list；`:235` `Math.min(slot, size)` 钳位 | 必须稀疏化内存结构 + 改掉所有"全局重排 position"逻辑 |
| ② S→C 快照 wire **已带 slot 字段**，方案②现状即成立，wire 层零改动 | `PacketCreator.java:651` `writeShort(item.getPosition())`；客户端 `WaveAShellHandlers.cpp:3520` `item.slot = recv.read_short()` | 无需发定长 itemId=0 占位；空缺 slot 天然表达为"该槽无 item" |
| ③ DB `inventoryitems.position` 无唯一约束，ItemFactory 原样读写 position，**DB 层零改动** | `V1.0.17__create_inventory.sql:42` 仅 DEFAULT 0、主键是 inventoryitemid；`ItemFactory.java:333` 读 / `:379` 写 | 老数据 position 0..n 紧凑 → 稀疏化后天然兼容（视为"前 n 槽连续占用"） |

**因此改造收敛为两处实质变更 + 一处语义明确**：
1. 服务端 `StorageBag` 内存结构稀疏化 + 逐方法去掉"重排/钳位"（§2、§6.1）；
2. 客户端 `rebuild_icons` 由"filtered 连续映射"改为"按 `item.slot` 定位网格"（§4、§6.2）；
3. 明确 SORT / MERGE 在稀疏语义下的"是否紧凑化"决策（§7，需用户拍板，见 §11）。

---

## §1 现状假设表：每个方法对"紧凑 list 下标 = slot"的依赖（逐 file:line）

仓库：`E:/project/BeiDou-Server_s9/gms-server/src/main/java/org/gms/server/StorageBag.java`（全文 398 行已通读）。

| 行号 | 方法 | 紧凑假设（原文要点） | 稀疏化后必须如何改 |
| --- | --- | --- | --- |
| 110-111 | 字段 `List<Item> items` | 注释"下标 == position 连续"，`new ArrayList<>()` | 改为按 slot 索引的稀疏容器（`TreeMap<Integer,Item>` 或定长数组），见 §2 |
| 152-180 | `load()` | `bag.items.clear(); bag.items.addAll(loaded)`（:173-174）——loaded 按 DB 查询顺序，**忽略 DB 里的 position**，重建为 0..n 连续 | 按 DB `position` 填入稀疏容器；position 即 slot，不再重新编号；脏数据（重复/越界/负）防御 |
| 183-196 | `save()` | `for (Item item : items)` 全表 DELETE+INSERT；position 由内存 item 携带 | 遍历稀疏容器 values；position 已在 item 上，逻辑不变（需保证遍历稳定） |
| 200 | `getItems()` | 返回紧凑 `List` | 返回 `Collection<Item>`（按 slot 有序）；快照/handler 的 `.size()` 调用点不变 |
| 202 | `isAtLimit()` | `items.size() >= slotLimit` | 改为 `slots.size() >= slotLimit`（占用槽数，非数组长度） |
| 204-207 | `getItem(slot)` | `(slot>=0 && slot<size) ? items.get(slot) : null` | 改为 `slots.get(slot)`；slot 可跳跃，空槽返回 null |
| 209-222 | `store(item)` | `item.setPosition((short) items.size()); items.add(item)`（:219-220）——永远追加末尾 | 找 `0..slotLimit-1` 第一个空 slot，`setPosition(thatSlot)`，`slots.put(thatSlot,item)` |
| 224-241 | `storeAt(item, slot)` | **`int insertAt = Math.min(slot, items.size()); items.add(insertAt,item)`（:235-236）+ 全表重排（:237-239）** ——这才是"拖到第10格落到末尾"的直接真凶 | 校验 slot 空且 `<slotLimit` → 直接 `slots.put(slot,item); setPosition(slot)`；**删掉 min 钳位与全表重排**；占用槽拒绝或按 MOVE 语义处理（见 §11） |
| 243-261 | `restore(slot,item)` | `Math.min(slot,size)` + 插入顺移 + 全表重排（:254-258） | 直接放回原 slot（若被占，找最近空槽或拒绝）；不重排其他槽 |
| 263-274 | `takeOut(slot)` | `items.remove(slot)` + 从 slot 起全表重排（:268-272） | `slots.remove(slot)`；**不重排**，该槽变空洞 |
| 276-286 | `move(from,to)` | remove(from)+add(to)+全表重排（:281-285），且 `to>=size` 直接 return（:278） | 两槽 item 交换/移动；**to 为空槽也可落**；只动这两槽，不动其他 slot |
| 288-310 | `sort()` | 全表按 itemId 排序 + 重排 0..n（:301-308） | 语义需重定义：推荐"收集非空 item 排序后紧凑落 0..n-1"（整理=填洞）或"仅在占用槽间交换"（保留空洞）——**待拍板，见 §11** |
| 312-334 | `merge()` | 合并后 `items.remove(item)` + 全表重排（:328-333） | 被合并的槽变空洞；是否紧凑化待拍板（同上） |
| 342-350 | `expand()` | 只改 `slotLimit` + 持久化 | **不变**（稀疏结构对"上限变大"天然友好，新槽初始为空） |
| 365-380 | `accepts()` | 按 itemId 号段分类 | **不变** |
| 388-397 | `kindToInventoryType()` | kind→InventoryType 路由 | **不变** |
| 74-98 | `recordUnequipReturn` / `returnToBagOnUnequip` | 记录/消费 `(charId,kind,slot)`，靠 `restore(slot)` 归位（:83-97） | 依赖修复后的 `restore`：原 slot 必须空才放回；服务端重启映射丢失属已知边界（:65） |

---

## §2 稀疏化数据结构设计

### 2.1 推荐方案：`TreeMap<Integer, Item> slots`（key = 真实 slot）

```java
/** key=slot(真实网格序号)，value=Item；稀疏，空洞即未放入 key。按 key 有序遍历利于快照。 */
private final TreeMap<Integer, Item> slots = new TreeMap<>();
```

选择理由（数据驱动，非拍脑袋）：
- slot 上限来自 `GameConfig inventory_slot_limit`（`BagWindowHandler.java:319-320`，缺省 96，可配置更高）→ **定长数组有越界风险**，TreeMap 无长度上限；
- 快照需要"按 slot 有序"下发，TreeMap 天然有序，省一次排序；
- `getItem(slot)`/`put(slot,item)`/`remove(slot)` 均 O(log n)，n≤96，性能可忽略；
- `slots.size()` = 占用槽数，直接喂 `isAtLimit()` 与 handler 容量判断。

备选方案：定长数组 `Item[] slots`（长度=硬上限常量，如 128），O(1) 索引，但需防御配置上限 > 数组长度；如选此方案须加 `slot < slots.length` 断言并按配置动态扩容。

### 2.2 不变量（Invariants，实现时逐条守住）

1. `slots.get(k).getPosition() == k`（item 自带 position 与 map key 恒一致）；
2. `slots.size() <= slotLimit`；
3. 所有 key `k ∈ [0, slotLimit)`；
4. `load()` 后不变量 1/2/3 必须成立，否则视为脏数据并修复（见 §5.2）；
5. 除 SORT/MERGE 明确紧凑化外，任何操作不得改变未涉及 slot 的 position（"谁痛苦谁改变"，杜绝顺移副作用）。

---

## §3 快照 wire 设计：方案对比与结论（**零改动**）

### 3.1 现状 wire（服务端 `PacketCreator.java:644-658` / 客户端 `WaveAShellHandlers.cpp:3495-3531`）

```
byte respType(=1) + byte bagKind + short slotLimit + short count
  + count × [ short slot + int itemId + short quantity + byte cash ]
  + byte atCapacity          // 包尾可选，客户端 available()>=1 才读(:3528)
```
逐字段落点（两端逐字节对齐，已取证）：

| 字段 | 服务端写入 | 客户端读取 | 长度 |
| --- | --- | --- | --- |
| respType | `PacketCreator.java:646` | `WaveAShellHandlers.cpp:3504` | 1 |
| bagKind | `:647` | `:3509` | 1 |
| slotLimit | `:648` | `:3510` | 2 |
| count | `:649`（= items.size()） | `:3511` | 2 |
| slot | `:651`（`item.getPosition()`） | `:3520`（`item.slot`） | 2/项 |
| itemId | `:652` | `:3521` | 4/项 |
| quantity | `:653` | `:3522` | 2/项 |
| cash | `:654` | `:3523` | 1/项 |
| atCapacity | `:656` | `:3528-3529` | 1 |

### 3.2 方案对比（用户要求"选改动小的"）

| 方案 | 描述 | 改动量 | 结论 |
| --- | --- | --- | --- |
| ① 定长 slotLimit 项，itemId=0 表空 | count 恒=slotLimit，每项都发，槽空则 itemId=0 | 服务端循环改、客户端要加"itemId=0=空"分支、`count` 语义变、旧包兼容要判 | ❌ 不选：改动大且破坏旧包零回归 |
| ② 只发非空 item + 它们的真实 slot（**现状即是**） | 空缺 slot 不出现在 count 项里，客户端按 `item.slot` 放网格 | **零 wire 改动** | ✅ 选：现状已实现，稀疏化后只需服务端"按 slot 遍历非空 item" |

### 3.3 结论与唯一改动点

**wire 字节格式零改动。** 唯一动作：
- `PacketCreator.bagWindowSnapshot` 入参 items 由稀疏容器按 slot 升序导出（TreeMap.values() 天然有序），`count` 仍为非空 item 数；
- 空缺 slot 不发送任何项 → 客户端 `snap.items` 里没有该 slot 的条目 → 客户端重建时该网格位为空（见 §4）。

> 关键洞察：审计①说"数据结构无法表达留空"——那是指**服务端内存**；**wire 层其实早就能表达**（slot 字段一直在传）。所以这是"服务端把稀疏压成紧凑 + 客户端按紧凑顺序渲染"造成的双层信息丢失，修复要点是让两端尊重已有的 slot 字段。

---

## §4 客户端改造（网格定位与拖放）

仓库：`E:/project/MapleStory-Client`。相关文件：
- `Net/Handlers/BagWindowSync.h`（`BagSlotItem.slot` 已在 :24）
- `Net/Handlers/WaveAShellHandlers.cpp`（解析 :3495-3531）
- `Net/Packets/BagPackets.h`（C→S wire :37-93）
- `IO/UITypes/UIBagWindow.h`（网格常量 :69-79、icons :231）
- `IO/UITypes/UIBagWindow.cpp`（核心）

### 4.1 现状：连续映射（病根之一）

- `rebuild_icons()` `UIBagWindow.cpp:376-381`：`icons[i] = filtered[page*VISIBLE+i]`，即**可见格 i ↔ filtered 第 i 项**，完全忽略 `it->slot`。
- `draw()` `:449-492`：`icons[i]` 画在网格 i（col=i%COLS,row=i/COLS）。
- `slot_at()` `:687-698`：光标 → 可见格 s（row*COLS+col）。
- 后果：网格位置与真实 slot 解耦；拖到第 10 格时 `send_icon` `:758-765` 只能用"filtered[idx]->slot（占用）或 dst_idx（空槽序号）"凑出目标，空槽 mapping 与真实 slot 不一致 → 服务端 storeAt 再钳位 → 落到末尾。

### 4.2 推荐改法：网格可见格 ↔ 真实 slot 硬映射（分页偏移）

保留现有 5×5=25 可见格（`UIBagWindow.h:72-74` VISIBLE=25）与分页机制，定义：

```
可见格 s（0..24）  ⇔  真实 slot = page * VISIBLE + s
```

改造点：

1. **`rebuild_icons()`（`:357-413`）**：
   - 过滤仍可做（搜索），但**图标放置按 `it.slot` 而非 filtered 顺序**：
     ```cpp
     for (const auto& it : items[kind]) {
         if (!name_matches(it.itemId, search)) continue;
         int cell = it.slot - page * VISIBLE;      // 真实 slot → 本页可见格
         if (cell < 0 || cell >= VISIBLE) continue; // 不在本页
         // quantity/cash 显示逻辑保持 :383-410 不变
         icons[cell] = std::make_unique<Icon>(
             std::make_unique<BagItemIcon>(kind, it.slot, it.itemId, it.quantity), tex, display_count);
     }
     ```
   - 空洞自然产生：`icons[cell]` 保持 nullptr，draw `:479` 跳过 → 视觉留空。
   - 分页总数：按 `slotLimit`（最大占用槽+1）计算页数，而非 `filtered.size()`（`:369-370`）→ 空槽也占页，才能"拖到任意空槽"。

2. **`draw()`（`:433-502`）**：**无需改**——它已按 `icons[i]` 画在可见格 i；只要 rebuild 把 item 放进了 `icons[i.slot-page*25]`，视觉即与真实 slot 对齐。`:459` 的 `unlocked = (i < slot_limit)` 需改为按本页真实 slot 判断解锁（避免第 2 页 slot≥25 被误判为锁定）：`unlocked = (page*VISIBLE+i < slot_limit)`。

3. **`slot_at()`（`:687-698`）**：**无需改**——返回可见格 s；上层统一 `+ page*VISIBLE` 得真实 slot。

4. **`send_icon()`（`:704-815`）**：
   - 同窗 MOVE 分支（`:728-745`）：`to_slot = page*VISIBLE + s`（不再是 `filtered[idx]->slot`）；空槽也可落。
   - DEPOSIT 分支（`:747-791`）：`target_bag_slot = page*VISIBLE + s`（`:758-765` 整段 filtered 映射删除），C→S wire `BagPackets.deposit` 第 5 参已支持（`BagPackets.h:47-59`），**wire 零改动**。
   - 拖出方向（`drop_on_stage` `:350-355`、`withdraw`）用 `it.slot`，不受影响。

5. **`doubleclick`（`:961-1000`）/ `rightclick`（`:1002-1020`）/ `show_slot_tooltip`（`:821-833`）**：
   - 现状用 `filtered[page*VISIBLE+s]` 取 item；改为"由 `s` 算真实 slot，再在 `items[kind]` 里按 slot 找 item"（或维护 `icons[s]`→slot 反查表）：
     ```cpp
     int16_t real = page*VISIBLE + s;
     const BagSlotItem* it = find_by_slot(items[kind], real);  // 新增小工具，O(n), n<=96
     if (!it) return;   // 空槽双击/右键无动作
     ```

### 4.3 搜索过滤与分页的边界（必须明示）

- 搜索后"按真实 slot 放回网格"会导致图标位置跳跃（例如只搜中 slot 0/5/10，它们仍显示在 0/5/10，中间留空）——这是稀疏语义的正确表现，不是 bug。
- 若产品要求"搜索结果紧凑排列"，则须维护两套映射（显示紧凑位 ↔ 真实 slot），拖放目标用真实 slot、显示用紧凑位；**这会让"拖到任意空槽"的视觉落点与真实落点再次解耦，不推荐**。推荐保持 §4.2 的硬映射。

---

## §5 DB 持久化与兼容（结论：DB 层零改动）

### 5.1 取证结论

| 项 | 证据 | 结论 |
| --- | --- | --- |
| `inventoryitems.position` 约束 | `V1.0.17__create_inventory.sql:34-53`，`:42` `position INT NOT NULL DEFAULT '0'`、`:49` 主键=`inventoryitemid` | **无唯一约束**，稀疏 position（0,5,10）可共存，无需改表 |
| 读 | `ItemFactory.java:305-345`，非装备 `:333` `new Item(..., (byte) rs.getInt("position"), ...)`；装备 `loadEquipFromResultSet`（`:127` 同款读 position） | 原样读 position → 稀疏值直接进 Item |
| 写 | `ItemFactory.java:347-409`，`:379` `psItem.setInt(6, item.getPosition())` | 原样写 position → 稀疏值直接落库 |
| 全表替换 | `:360` DELETE + `:369-386` INSERT，按 `type/characterid` 清 | 每次 save 整包重写，稀疏数组/Map 全量落库，天然一致 |
| 独立上限表 | `storage_bag_slot.sql:13-18`（PK=characterid+kind），`StorageBagSlotDAO` UPSERT | 与槽位内容无关，不变 |

**DB 零 DDL、零迁移脚本。** 稀疏化是纯内存/协议行为变化，position 列早就能装稀疏值。

### 5.2 老数据迁移兼容（关键：`load()` 必须做脏数据防御）

`load()` 必须做脏数据防御**）

老数据 position 为紧凑 0..n（`StorageBag.java` 旧实现生成），稀疏化后：
- 直接采纳 → 视为"前 n 槽连续占用"，用户看到道具仍在 0..n，无感知；
- 新版本的空洞槽（如只有 0/5/10）→ 采纳后正确显示留空。

`load()` 新增校验（`StorageBag.java:152-180` 改造）：
1. `position < 0` 或 `position >= max(loaded.size(), slotLimit)`：视为脏数据，按"顺序重排到最小空槽"兜底（保留道具，不丢）；
2. 两个 item 同 position：后者顺延到下一个空槽；
3. 修复后 `setPosition` 与 map key 对齐，再 `save()`（可选，或等下次操作落库）。

> 边界提醒：装备（`loadEquipFromResultSet`）的 position 同样可能被旧代码重排过，校验逻辑对装备与非装备一视同仁（都读 position）。已有"穿戴件 position=-1 被 scanCandidates 排除"的口径（`EIGHT-ISSUES-AUDIT:10`）在扩展背包内不适用——扩展背包内都是正槽。

---

## §6 逐方法改造清单（可直接排期的原子任务）

### 6.1 服务端 `StorageBag.java`

| # | 位置 | 动作 | 验收 |
| --- | --- | --- | --- |
| S1 | `:110-111` | `List<Item>` → `TreeMap<Integer,Item> slots` | 编译过 |
| S2 | `:152-180` `load()` | 按 DB position 填 slots + §5.2 脏数据防御；不重排 | 单测：position=0,5,10 三件 load 后 slot 不变 |
| S3 | `:183-196` `save()` | 遍历 `slots.values()` | 单测：save 后 DB position 集合 = {0,5,10} |
| S4 | `:200-207` `getItems()/isAtLimit()/getItem()` | 返回 values / size() / `slots.get(slot)` | 单测：getItem(5) 命中、getItem(4) 为 null |
| S5 | `:209-222` `store()` | 找 firstFreeSlot 落位 | 单测：空袋 store→slot0；slot0 占用后 store→slot1 |
| S6 | `:224-241` `storeAt()` | **删 min 钳位/全表重排**；空槽直落、返回 true；占用槽见 §11 | 单测：size=3 时 storeAt(item,9) → 落 slot9，其余不变 |
| S7 | `:243-261` `restore()` | 原槽直放；占用则见 §11 | 单测：takeOut(5) 后 restore(5) 回 slot5 |
| S8 | `:263-274` `takeOut()` | remove 后不重排 | 单测：取走 slot5 后 slot10 的 item 仍在 slot10 |
| S9 | `:276-286` `move()` | 两槽交换/移动，to 可为空槽；不动其他 | 单测：move(0,9) 后 slot0 空、slot9 有 item，slot5 不变 |
| S10 | `:288-310` `sort()` | 按 §11 决策实现 | 单测覆盖空洞 |
| S11 | `:312-334` `merge()` | 按 §11 决策实现 | 单测覆盖空洞 |
| S12 | `:342-397` expand/accepts/kindTo | 不变 | 回归原有用例 |

### 6.2 服务端 `BagWindowHandler.java`（`.../net/server/channel/handlers/`）

| # | 位置 | 动作 |
| --- | --- | --- |
| H1 | `:241`、`:286` | `bag.getItems().size()` 改 `bag.size()`（新接口，占用槽数） |
| H2 | `:254-256` DEPOSIT | storeAt 现已真落指定空槽，逻辑不变；确认 targetBagSlot=-1 走 `store()` 顺延 |
| H3 | `:83-105` splitFromBag | 依赖 `getItem/takeOut`，稀疏后按 slot 取；逻辑不变 |
| H4 | `:161-201` WITHDRAW / `:194` restore | 回滚 restore 现在能回原槽；确认整件/拆栈两条路径 |
| H5 | `:353-358` save+snapshot | 不变（save 遍历 values，snapshot 按 slot 有序） |

### 6.3 服务端 `PacketCreator.java`

| # | 位置 | 动作 |
| --- | --- | --- |
| P1 | `:644-658` bagWindowSnapshot | wire 零改动；确认传入 items 已按 slot 有序（TreeMap.values()） |

### 6.4 客户端

| # | 文件:行 | 动作 |
| --- | --- | --- |
| C1 | `UIBagWindow.cpp:357-413` rebuild_icons | 按 §4.2 改为 `icons[it.slot-page*25]` 定位 + 分页按 slotLimit |
| C2 | `UIBagWindow.cpp:459` draw 解锁判断 | `unlocked = (page*VISIBLE+i < slot_limit)` |
| C3 | `UIBagWindow.cpp:728-745` MOVE | `to_slot = page*VISIBLE+s` |
| C4 | `UIBagWindow.cpp:747-791` DEPOSIT | `target_bag_slot = page*VISIBLE+s`，删 filtered 映射 |
| C5 | `UIBagWindow.cpp:821-833/961-1000/1002-1020` | 加 `find_by_slot`，双击/右键/tooltip 按真实 slot 找 item |
| C6 | `BagWindowSync.h` / `WaveAShellHandlers.cpp` | wire 解析零改动（slot 字段已在 :24/:3520） |
| C7 | `BagPackets.h` | C→S wire 零改动（deposit 第5参 :57 已支持） |

---

## §7 影响面清单（sort / merge / AUTO / withdraw / deposit / doubleclick / rightclick）

| 操作 | 稀疏化前 | 稀疏化后语义 | 受影响代码 |
| --- | --- | --- | --- |
| DEPOSIT（拖入） | 客户端算 dst_idx，服务端 storeAt 钳到末尾 | 客户端传真实 `target_bag_slot`，服务端空槽直落 | `UIBagWindow.cpp:747-791`、`BagWindowHandler.java:234-263`、`StorageBag.storeAt:230` |
| MOVE（同窗换位） | filtered 顺序映射，to≥size 拒绝 | 按真实 slot 交换，to 为空槽可落 | `UIBagWindow.cpp:728-745`、`StorageBag.move:277` |
| WITHDRAW（取出/双击/右键/丢地图） | 按 slot 取 + 全表顺移 | 按 slot 取 + 留洞，不重排 | `UIBagWindow.cpp:986/:1016/:352`、`StorageBag.takeOut:264`、`BagWindowHandler.java:161-201` |
| AUTO（自动收集） | `bag.store()` 追加末尾，检查 `size()>=limit` | `store()` 找 firstFreeSlot；容量判断用占用数 | `BagWindowHandler.java:278-309`、`StorageBag.store:213` |
| SORT（整理） | 全表按 itemId 重排 0..n | **决策点**：紧凑化（填洞）vs 保洞交换，见 §11 | `StorageBag.sort:295`、`BagWindowHandler.java:310-315` |
| MERGE（合并） | 合并后全表重排 | 被合并槽变空洞，是否紧凑化见 §11 | `StorageBag.merge:313`、`BagWindowHandler.java:266-269` |
| EXPAND（扩容） | 上限+5，元素不变 | 不变；新槽初始为空 | `StorageBag.expand:342`、`BagWindowHandler.java:316-347` |
| 快照显示 | filtered 紧凑渲染 | 按 slot 定位网格，空槽留白 | `PacketCreator.java:644`、`UIBagWindow.cpp:357-413` |
| unequip 归还 | restore 原槽（实为顺移插入） | restore 真回原槽 | `StorageBag.java:83-98`、`:250` |

---

## §8 任务分解（WBS，按依赖排序）

```
W1 服务端数据结构稀疏化
  ├─ W1.1 StorageBag 字段 List→TreeMap，定义不变量          (S1)
  ├─ W1.2 load 按 position 填充 + 脏数据防御                (S2, §5.2)
  ├─ W1.3 save 遍历 values                                  (S3)
  └─ W1.4 单测：稀疏 load/save/getItem/takeOut 往返          (S4/S8)
W2 服务端操作语义改造
  ├─ W2.1 store/storeAt/restore 空槽直落，去钳位/重排        (S5/S6/S7)
  ├─ W2.2 move 两槽交换、to 可空                            (S9)
  ├─ W2.3 sort/merge 按 §11 决策实现                        (S10/S11)
  └─ W2.4 handler 容量判断统一走 size()                     (H1)
W3 客户端网格映射改造
  ├─ W3.1 rebuild_icons 按 slot 定位 + 分页按 slotLimit     (C1/C2)
  ├─ W3.2 send_icon MOVE/DEPOSIT 目标按 page*25+s          (C3/C4)
  └─ W3.3 doubleclick/rightclick/tooltip 按 slot 找 item    (C5)
W4 联调与真机验收（见 §9）
```

依赖关系：W1 → W2 → W3 → W4；wire/DB 无改动（W0=确认零改动，不排期）。

---

## §9 验证门禁（每道门要有证据，空口不算）

| 门禁 | 验证手段 | 通过标准 |
| --- | --- | --- |
| G1 编译 | 服务端 `mvn -pl gms-server -am test-compile`；客户端 VS 全量 build | exit 0 |
| G2 单测 | 针对 §6.1 每条 S 项写 JUnit（新增测试类，不动产品逻辑） | 全部 green，尤其 S6（size=3落slot9）、S8（取5后10不变） |
| G3 wire 不变 | diff `PacketCreator.bagWindowSnapshot` 字节序列（改造前后各发一次抓包对比） | 字节完全一致（仅 items 内容变） |
| G4 DB 兼容 | 造老数据 position=0..2 → load→save；再造稀疏 position=0,5,10 → load→save | 两轮均不丢件、position 集合符合预期 |
| G5 真机发包（**唯一终裁**） | 真机拖卷轴到空槽 9 → 双端日志：C→S `targetBagSlot=9`、S→C 快照含 `slot=9`；客户端显示在格9 | 日志+截图齐全；缺一则**不得宣称完成** |
| G6 回归 | 原 8 项审计场景（尤其"空槽顺延""移入数量不符""同窗移动跑角色背包"）逐项真机复测 | 无回归，或明确记录新行为差异 |

> 门禁 G1-G4 是"可离线自证"的候选完成证据；G5/G6 是用户对结果的终裁。**在 G5 之前，状态只能是"候选完成 + 证据链 + 剩余风险"，不得写"已修复/已验收"。**

---

## §10 风险与回滚

| 风险 | 等级 | 缓解 / 回滚 |
| --- | --- | --- |
| `load()` 脏数据防御写错导致丢件 | P0 | 防御逻辑先备份 loaded 再修改；单测覆盖重复/越界 position；回滚=恢复旧 load（git revert 单文件） |
| `storeAt` 占用槽行为改变（原插后面→新拒绝） | P1 | §11 拍板后固化；真机复测"拖到占用格" |
| SORT/MERGE 语义变化（是否填洞） | P1 | §11 拍板；若选紧凑化需提示用户"整理会填满空洞" |
| 客户端分页：slotLimit 可达 96 > VISIBLE 25，空槽跨页拖拽 | P1 | W3.1 分页按 slotLimit；真机测扩容到 ≥30 后翻页拖空槽 |
| 搜索过滤 + 稀疏网格视觉跳跃 | P2 | §4.3 明示为预期表现；如用户不接受则启用双映射（不推荐） |
| 服务端 handler 某处漏改 `getItems().size()` | P1 | G5 真机容量边界测（放满再拖）覆盖 |
| 双端版本错配（客户端已改/服务端未改） | P1 | 回滚顺序：先服务端回滚（稀疏→紧凑），客户端后回滚；或双端同步发版 |

**回滚策略**：wire 与 DB 零改动 → 回滚只需 `git revert` 两类产品文件（StorageBag.java / BagWindowHandler.java / UIBagWindow.cpp），不涉及数据库迁移，回滚成本低。建议改造前对这 3 个文件打 tag 或备份。

---

## §11 待用户拍板的开放决策点（不拍板则按推荐值实现并在交付里标注）

| # | 决策点 | 选项 A（推荐） | 选项 B | 影响 |
| --- | --- | --- | --- | --- |
| D1 | `storeAt` 目标槽已占用 | 拒绝存入（提示"该槽已有道具"），不破坏被占道具 | 按 MOVE 语义交换/插空 | 用户体验 vs 数据安全的取舍 |
| D2 | SORT 对空洞 | **紧凑化**：非空 item 按 itemId 重排到 0..n-1，填掉所有洞（"整理"符合直觉） | 仅在占用槽间交换，保留空洞位置 | 紧凑化会改变 item 的 slot（影响 unequip 归还记忆） |
| D3 | MERGE 对空洞 | 被合并槽留空（不紧凑化），最小改动 | 紧凑化，填满洞 | 留空更贴近"稀疏"语义 |
| D4 | 搜索过滤下的稀疏网格 | 按真实 slot 定位，过滤后图标在原位留空（§4.2） | 显示紧凑排列 + 双映射 | 推荐 A；B 会让视觉落点与真实落点脱节 |

**默认执行口径**：D1=A、D2=A、D3=A、D4=A；若用户另有拍板，按拍板值改 §6/§7 对应任务并在 G5 真机复测。

---

## §12 参考证据索引（全部本轮实读）

| 主题 | 文件:行 |
| --- | --- |
| 空槽顺延根因 | `docs/.../EIGHT-ISSUES-AUDIT-20261204.md:6` |
| StorageBag 紧凑 list 与钳位 | `BeiDou-Server_s9/.../StorageBag.java:110-111, :224-241` |
| 快照 wire | `.../PacketCreator.java:644-658`；`MapleStory-Client/Net/Handlers/WaveAShellHandlers.cpp:3495-3531` |
| C→S wire（含 targetBagSlot） | `MapleStory-Client/Net/Packets/BagPackets.h:37-93` |
| 客户端连续映射 | `MapleStory-Client/IO/UITypes/UIBagWindow.cpp:376-381` |
| 客户端网格常量 | `MapleStory-Client/IO/UITypes/UIBagWindow.h:69-79` |
| 客户端 slot_at / draw / send_icon / double/right | `UIBagWindow.cpp:687-698 / :433-502 / :704-815 / :961-1020` |
| handler 全分支 | `BeiDou-Server_s9/.../BagWindowHandler.java:126-365` |
| DB position 列无唯一约束 | `.../db/migration/V1.0.17__create_inventory.sql:34-53` |
| ItemFactory 读写 position | `.../ItemFactory.java:333 / :379` |
| 独立上限表 | `.../db/extensions/storage_bag_slot.sql:13-18` |

---

**文档状态**：设计完成（候选方案，未实现）。**真机未验**——所有"可交付"表述以 §9 门禁 G5/G6 的真机证据为唯一终裁。
