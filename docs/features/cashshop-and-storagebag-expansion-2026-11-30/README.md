# 窗口商城 P0 全修 + 收纳背包扩展 — 完整交付（2026-11-30）

> 用户两大任务，6 项决策已拍板。全部源码/DB 证据；客户端已构建部署、服务端已编译；**未真机点测**（服务端需用户自行编译重启）。
> 客户端 live SHA `eee57ff8a2d96d6ff33454c18bfad76f4a0c887f338726ea330945a2a58e4230`（12:27 部署 T+8s 一致），备份 `_backup_bagwindow_20261130_122757\`。

## A. 窗口商城 P0 全修 ✅
参考包 `E:\MXD\扩展改动\cashshop-window` 100% 解析（无 TODO）。当前实现差异已修：
- **P0**：分类 tab 按钮从未创建 → `apply_index` 动态建一级 tab 命中区、`rebuild_cat_buttons()` 建二级分类命中区、`button_pressed` 加 BT_CAT0 分支；taxonomy 回填 name。
- 布局对齐参考：网格 y 90→98、预览 x 566→562、cart x 566→569、Buy 按钮 y440→469/x583/665、搜索框 254×15@296,73。
- 背景：A 部分先期已部署 `70b6302a…`，本轮合并入最终 `eee57ff8…`。

## B. 收纳背包扩展 ✅（低风险架构，两端全做）
用户决策：独立额外储物空间，5 tab=装备/消耗/设置/其他/特殊（与主背包一致）、i18n、中英文模糊搜索、槽位上限与主背包配置一致；服务端+客户端全做；采用低风险架构（不动 Character.load/save 主链）。

### B1 服务端（BeiDou-Server_s9，源码已交付，需用户编译重启）
不动 Character 主链；复用 `ItemFactory` 的 loadItems/saveItems 序列化（装备属性不丢）。新增/修改：
- `ItemFactory.java:49-50`：加 `BAG_EQUIP/USE/SETUP/ETC/CASH(10..14, account=false → per-character)`。
- `StorageBag.java`（新）：5 类存储，load/save/store/takeOut/move/merge，`accepts(kind,itemId)` 按 `InventoryType` 大类型校验；DB 用 inventoryitems type 10-14（兼容已有 type10/11 孤立数据，不清空）。
- `BagWindowHandler.java`（新）：BAG_WINDOW C→S(0x3724)，action 0 OPEN/1 WITHDRAW/2 DEPOSIT/3 MERGE/4 MOVE；DEPOSIT 按大类型校验 + 容量判断 + 失败回滚；每次操作回整包快照。
- `PacketCreator.bagWindowSnapshot(bagKind, slotLimit, items)`（新 public）：简化 wire `byte resp(1)+byte kind+short slotLimit+short count+count×[short slot+int itemId+short qty+byte cash]`。
- `RecvOpcode.BAG_WINDOW(0x3724)` / `SendOpcode.BAG_WINDOW(0x3725)`、`PacketProcessor` 注册。
- **验证**：`mvn -pl gms-server -am compile -DskipTests` EXITCODE=0；新 class（StorageBag/BagWindowHandler）+ BAG_* 枚举 + PacketCreator 均已确认编译产出。运行中的 jar **未动**，需用户 `mvn package` + 重启服务端。
- DB：只读确认 `beidou_s9` 已有 auto*Storage 四列 + type10/11 孤立行（20 条，characterid=1）；未执行任何 DDL/DML（skill 门禁 17）；收纳道具直接写 inventoryitems type10-14，无需建表。

### B2 客户端（E:\project\MapleStory-Client，已构建部署）
- 协议：`Net/OutPacket.h BAG_WINDOW_ACTION=14116`；`Net/Packets/BagPackets.h`（open/withdraw/deposit/merge/move）；`Net/Handlers/BagWindowSync.h`（header-only 队列）；`WaveAShellHandlers` 加 `BagWindowHandler` + cpp 解析 0x3725；`PacketSwitch` 加 `BAG_WINDOW_SNAPSHOT=0x3725` + emplace。
- UI：`IO/UITypes/UIBagWindow.{h,cpp}`（新）：207×248、5 tab（复用 `Item["New"]["Tab0"/"Tab1"]` plate + `Locale::text` i18n 文字，不用参考扩展烘焙 tab 图）、5×5 可见格 + 翻页、底部 `Textfield` 中英文模糊子串搜索（`ItemData::get_name()` + ASCII fold，中文子串）、每格数量用 `Icon::set_count`（ItemNo）、`N/M` 上限来自快照 slotLimit（与背包 slotmax 同源）、sort/merge/close/翻页按钮、双击取出。
- 入口：UIItemInventory 加 `BT_BAG` 按钮（原生 BtBag 贴图优先，AreaButton+"BAG"兜底），点击 emplace UIBagWindow。
- i18n：zh-CN.ini/en-US.ini 加 `storagebag.tab.equip/use/setup/etc/cash`、`storagebag.count`、`storagebag.search.hint`，已同步 live locale。
- 构建：隔离 Rebuild EXITCODE=0（全量 Rebuild 因新增 UIElement::Type/Pos 改变 EnumMap 尺寸）；产物 `eee57ff8…` 部署 T+8s 一致。

### 已知边界/预留（如实声明）
- **未真机点测**：客户端布局/交互、服务端存取/校验/搜索均需用户开客户端 + 编译重启服务端后验收（拖入/取出/5类校验/中英搜索/N-M 上限）。
- 服务端采用简化快照（只传 itemId/qty/cash，不传完整装备属性）；tooltip 走本地 EquipData，若需显示收纳装备的完整潜能/星力等动态属性需后续扩快照。
- 从 EQUIP 分类（装备栏负槽）拖入暂不支持（DEPOSIT 只接受普通背包正槽）；自动拾取钩子（auto*Storage）暂未接（低风险架构刻意不碰 Character 拾取链）。
- UI 背景用兜底（ColorBox/候选 backgrnd），未使用参考扩展的烘焙背景图（用户要求不用其 tab 文字图，背景同理未导入，避免 WZ 跨 key 风险）。
- 参考扩展的 0x00XXXXXX 硬编码地址（Detours 专属）全部未用。

## 验证门禁
- 客户端：隔离 Rebuild EXITCODE=0；live SHA T+8s 一致；locale 5 键已同步。
- 服务端：mvn compile EXITCODE=0；新类/枚举/方法 class 产出确认。
- 未做：真机点测、抓包、服务端 jar 打包/重启（用户执行）。

## 2026-12-01 功能扩展决策（用户拍板）
- 入口按钮：非自绘，try_maple_btn 加载 Bag.img/Bag/BtOreBag 四态真贴图（UIItemInventory.cpp:333/345）。
- AUTO 按钮：按当前激活标签自动把角色背包对应类型道具移入扩展背包同标签；执行一次后置灰，重开UI恢复（类似角色背包按类型整理）。
- 自动整理：补 SORT/MERGE 按钮派发（原为死按钮）。
- 槽位上限语义：**独立每类，默认 5 格（一排5格），每次扩一排(+5)**；与主背包 slotLimit 解耦（原 BagWindowHandler.java:46 继承主背包——废弃此口径）。
- 扩充按钮：弹窗"是否扩展背包？1000点券5格槽位"，确认扣1000点券+扩5格+DB持久化；达上限后置灰。用户已授权 DML(INSERT/UPDATE)。
- 数据一致性：P0 并发实例覆盖（StorageBag.load() 每次new独立锁）必须修——按 charId+kind 共享锁；WITHDRAW 失败放回用 restore(slot,item) 不漂移槽位；存入取出保留全部前置校验。

## 回滚
- 客户端备份 `_backup_bagwindow_20261130_122757\`（含 exe + zh-CN/en-US.ini）；商城阶段备份 `_backup_cashshop_20261130_114840\`。
- 服务端源码改动集中在 6 文件 + 2 新类，未动运行 jar；如需回滚按 git diff 还原。
