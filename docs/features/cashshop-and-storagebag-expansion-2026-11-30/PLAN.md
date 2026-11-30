# 窗口商城 P0 全修 + 收纳背包扩展 — 完整 Plan（2026-11-30）

> 用户两大任务，4 项决策已拍板：
> ①商城文档 100% 核查完、当前实现 FAIL → 全修；
> ②收纳背包服务端+客户端全做；③5 个 tab=装备/消耗/设置/其他/特殊；④独立额外储物空间。
> 本文件是 Plan，**尚未实现**。全部为源码/资源/DB 证据，未真机点测。

## A. 窗口商城 P0 全修（客户端，先行）

参考包 `E:\MXD\扩展改动\cashshop-window` 已 100% 解析（README/INTEGRATION/cashshopwnd.cpp/.h/4 Java/catalog.tsv/tools×3/resource 全读，无 TODO）。
当前 `IO/UITypes/UIWindowCashShop.{h,cpp}` 与参考的源码级差异（subagent cashshop-doc-audit 报告）：

### A1 P0 功能阻断 —— 分类 tab 按钮从未创建（必修）
- 现状：`BT_INDEX0/BT_CAT0` 只在 `button_pressed`（cpp:740-749）处理，但构造函数（cpp:109-110/170-186）**从未创建这些按钮** → 玩家无法点击切换分类。
- 修法：在构造函数创建 `BT_INDEX0..N`（一级 tab）与 `BT_CAT0..M`（二级 chip）按钮，坐标按参考 `cashshopwnd.cpp:638-660`（一级 tab y=25 h=17 x0=8 pitch=134 w=132；二级带 y=45 h=23）。
- 同步修 `apply_index`（cpp:222-248）传递 name：`CashShopWindowIndexRow`（Sync.h:31-36）加 `std::string name`，`WaveAShellHandlers.cpp` resp5 解析补读 name → chips 显示真实分类名而非 `T2/[0]`。
- 参考协议 0..5 字节级已一致（Packets.h:26-34 / WaveAShell:5268-5421），只补 name 字段解析（注意与 S10 服务端 taxonomy 字段对齐，避免错位）。

### A2 P0 布局对齐参考底板（必修）
| 元素 | 当前 | 参考 | 落点 |
|---|---|---|---|
| 网格起点 | x=12,y=90 (h:101-102) | x=12,y=98 | UIWindowCashShop.h:102 |
| 预览原点 | x=566,y=90 (h:110-111) | x=562 | :110 |
| 购物车原点 | x=566,y=322 (h:108-109) | x=569 | :108 |
| Buy 按钮 | x=570/656,y=440 (cpp:109-110) | x=583/665,y=469 | cpp:109-110 |
| 关闭钮 | Basic close x=736,y=4 (cpp:113-115) | 12x12 x=738,y=14 | cpp:113-115 |
| 搜索框 | 252x16 @280,56 (cpp:146-147) | 254x15 @296,73 | cpp:146-147 |
| 焦点灯 | x=738 (cpp:532) | x=630 size7 | cpp:532 |
| 滚动条 | Slider DEFAULT_SILVER x=530 (cpp:133-135) | VScr4 15px x=538 | cpp:133-135 |

### A3 P1 半实现（本轮一并）
- taxonomy/expand 有协议无 UI 触发：`CashShopWindowClickCategoryPacket` 全仓无调用 → 在二级 chip 点击时发；expand slots 按钮按需补。
- catalog 上限守卫：客户端 apply_catalog（cpp:250-273）补 2048 chunk 防御。
- 字体/【】/角标：参考用 Dotum12 + 烘焙标签；本端 A11B/A11M + 【名】+角标属本地化增强，**保留不改**（不牺牲中文支持）。

## B. 收纳背包扩展（服务端 + 客户端）

### B0 需求定义（用户确认）
- 独立额外储物空间（不是主背包扩展页）。
- 5 个 tab = 装备(EQUIP)/消耗(USE)/设置(SETUP)/其他(ETC)/特殊(CASH)，与主背包 `tab_type_at`（UIItemInventory.cpp:135-149）一致；放入校验按这 5 类道具类型（`InventoryType::by_item_id`）。
- 不用原扩展的 tab 文字图片；用主背包 tab plate（`Item["New"]["Tab0"/"Tab1"]`，UIItemInventory.cpp:258-292）+ i18n `Locale::text` 文字。
- 底部搜索：UTF-8 中英文模糊子串匹配（`ItemData::get_name()`，Data/ItemData.h:51）。
- 槽位上限与主背包配置一致：主背包 slotmax 来自服务端登录包（`CharacterParser.cpp:38-55` → `Inventory::set_slotmax`，Inventory.cpp:111/247）；收纳背包快照需带 slotLimit 字段，或用同一个 slotmax 值。

### B1 服务端（BeiDou-Server_s9）—— 必须先做（否则客户端死窗口）
参考实现两套：原始 per-account(0x113/0x176，0x176在s9已被 SET_ITEM_SKILL_BONUS 占用)，Repair per-character(0x3724/0x3725，s9 空闲)。**采用 Repair 协议 0x3724/0x3725**，但存储桶改为 5 类（对应用户 5 tab）。
- 新增 `org.gms.net.opcodes.RecvOpcode.BAG_WINDOW(0x3724)` / `SendOpcode.BAG_WINDOW(0x3725)`（RecvOpcode.java:211-264 / SendOpcode.java:381-457 追加，确认空闲）。
- 新增 handler `org.gms.net.server.channel.handlers.BagWindowHandler`（参考 StorageBag_Repair/server/.../BagWindowHandler.java:50-101，移植 package/API：AbstractPacketHandler/OutPacket/org.gms.character.Character）。
- 新增 `org.gms.server.StorageInventory`（5 类存储桶；参考 OreStorage.java + StorageInventory.java；per-character keyed by characterid，存 stock inventoryitems，新 type 10-14 对应 5 类 —— 或复用 type 并按 tab 区分）。
- ItemFactory.java:49 DUEY(9) 后追加 5 个 type（10-14，account=false per-character）；**注意 s9 DB 已有 type 10/11 孤立数据（只读 DBX 实证），必须兼容读取，不执行 Repair SQL 的 DELETE**。
- Character.java 加 get{Ore,...}Storage()/bagAccepts()/load/save 钩子（参考 Repair Character.java 锚点 :305-314/:8435/:8878-8883/:10289-10303/:13978-13999，按 s9 结构适配）。
- PacketCreator 加 `bagWindowSnapshot(bagKind, storage, slotLimit)`（参考 Repair PacketCreator.java:483-501，末尾追加 short slotLimit 满足需求 d）。
- DB：复用现有 auto*Storage 列 + type 10-14 rows，**不新建 orestorages**；按 5 类调整（必要时加一列/一 type）。
- 放入校验：handler DEPOSIT 时按 `InventoryType::by_item_id(itemId)` 判断类别 == bagKind，不符拒绝（用户"只是校验放入的道具"）。
- **交付方式**：服务端只改源码+文档（延续用户既定模式），用户自行编译重启；本 Plan 不碰运行中 jar。

### B2 客户端（E:\project\MapleStory-Client）
- 新 `Net/Packets/BagPackets.h`：OutPacket::Opcode BAG_WINDOW=0x3724，action 0 OPEN/1 WITHDRAW/2 DEPOSIT/3 MERGE/4 SET_AUTO/5 MOVE（参考 Repair client/storagebag.cpp:487-518）。
- 新 `Net/Handlers/BagWindowHandler.{h,cpp}`：解析 S→C 0x3725 快照（byte resp + byte bagKind + short slotLimit + short count + count×[short slot + addItemInfo(zeroPosition)] + count×short qty），用 `ItemParser::parse_item` 同款解码（Net/Handlers/Helpers/ItemParser.cpp:224-243）。
- `Net/PacketSwitch.cpp` 加 opcode 枚举（:335-346 附近）+ emplace（:780-782 附近）；OpcodeName switch 补名。
- 新 `IO/UITypes/UIBagWindow.{h,cpp}`：
  - 207×248 窗口（参考 Repair:364-365），5 tab plate（复用 `Item["New"]["Tab0"/"Tab1"]`，UIItemInventory.cpp:271-291），文字用 `Locale::text("storagebag.tab.*")` 覆盖（不用 Bag/tabOre 等烘焙图）。
  - 5×5 可见格 + 滚动（200 总格按 slotLimit），cell31/pitch36x34（参考 Repair:358-383）。
  - 底部 `Textfield`（IO/Components/Textfield.h:39-40）模糊搜索：UTF-8 casefold + trim + 子串匹配 `ItemData::get(itemid).get_name()`（中英文），item-id 兜底；结果数显示。
  - 每格数量用 `Charset(nl::nx::UI["Basic.img"]["ItemNo"])`（Icon.cpp:106-110）。
  - 顶部/底部显示 `N / M`（当前数/槽位上限，M=快照 slotLimit，与主背包 slotmax 同源）。
  - 拖入/双击/右键取出（参考 Repair wiring + handler action），sort/merge 按钮。
- 入口：UIItemInventory 加 BAG 按钮（UIElement.h 新增 Type 需全量 rebuild，注意 :231-233 警告）或侧栏入口；F9 键（KeyAction 加 BAG 或复用）。
- i18n：locale/zh-CN.ini + en-US.ini 加 `storagebag.tab.equip/use/setup/etc/cash`、`storagebag.search.hint`、`storagebag.count`、`storagebag.title`。
- 新 UIElement::Type 会导致 EnumMap 尺寸变化 → 全量 Rebuild（用户规范）。

### B3 关键风险
- 服务端 s9 无现成收纳实现，移植量大（Character 多处钩子 + DB 兼容），且需用户编译重启服务端。
- DB 已有 type 10/11 孤立数据（characterid=1，qty>999），必须兼容，不能清空。
- 不使用任何参考 `0x00XXXXXX` 硬编码地址（Detours 版专属，本端无效）。
- 资源尽量复用 stock（Tab plate/Basic.img/ItemNo），避免新 WZ 导入与 AGENTS.md §3.1 key 转换。
- 测试门禁：客户端隔离 Rebuild EXITCODE=0；服务端 mvn compile；真机由用户点测（拖入/取出/搜索/5类校验）。

## 执行顺序
1. A（商城 P0 全修）——纯客户端、参考明确、风险低，先做。
2. B1（服务端移植）——交付源码+文档，用户编译重启。
3. B2（客户端 UIBagWindow）——依赖 B1 协议定义，最后做。
4. 统一构建/部署（客户端）/说明（服务端）/归档。
