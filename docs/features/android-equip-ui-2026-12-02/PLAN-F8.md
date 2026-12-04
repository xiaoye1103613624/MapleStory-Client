# PLAN-F8 — 移植 F8 独立 18 槽机器人装备窗（开发详细文档）

> 状态：**仅开发文档，本轮零业务代码修改**（用户拍板「先全量证据，出完整开发文档，再实现」）。
> 日期：2026-12-02。范围：客户端源码级重实现 `E:\project\MapleStory-Client` + 服务端 `E:\project\BeiDou-Server_s9`。
> 依据 skill `xiaoye-maple-story-dev` 阶段 2.5「开发详细文档先行 + 执行台账」；门禁 1/5/8/18/19 全部按只读证据执行。

---

## 0. 结论先行（顶层设计摘要）

| 关键裁决 | 结论 | 决定性证据（file:line） |
| --- | --- | --- |
| 18 槽是否要新增 BodyPart | **不需要**。18 槽的 bodypart 值全部命中本端已有 `EquipSlot::Id` 枚举；注意 MEMORY 不变量「枚举值==官方 BodyPart 绝对值」，禁止动 POCKET(33)/六戒(52,53)/AUX_WEAPON 等既有槽 | `EquipSlot.h:54-127`；`androidequip.cpp:265-274` |
| 协议能否照抄 guide 的 0x112/0x175 | **不能**。C→S 0x112 在 s9 Recv 表空闲，但 S→C 0x175 **已被 SET_ITEM_FINAL_DAMAGE 占用**（服务端 SendOpcode.java:406 + 客户端 PacketSwitch.cpp:447），下行必须改用新号 | `SendOpcode.java:405-408`；`PacketSwitch.cpp:444-451`；`RecvOpcode.java:200-276` |
| 资源是否齐全 | **全缺**。live `UIWindow.img` 顶层无 `Android` 节点、也无 `Equip/Android`；参考包 `E:\MXD\扩展改动\Bot UI\UIWindow.img` 有全套 345×295 资源。需按 §3.1 跨 key 流水线导入 | orange-wz probe（2026-12-02，详见 §3） |
| 独立窗还是改造现有侧栏 | **新建独立 UIElement `UIBotEquip`**（F8 独立窗 + 机器人背包 + 5 个 bot 选择），不动现有 7+1 侧栏 `UIAndroidEquip` | `UIAndroidEquip.h:22-96`（7+1 侧栏，与 Kaentake 独立窗是两套东西） |
| DB / DDL | **不需要**。bot 是真实 `Character`，装备走既有 `inventoryitems/inventoryequipment` 持久化路径 | GUIDE.md:654-659（§6 DB schema: None） |
| 真机验收 | **未做**。本文所有结论均为源码/配置/资源证据，无真机点测、无 live SHA 核对 | 用户 MEMORY 硬约束 + 本轮只读任务 |

---

## 1. 18 槽完整表 + 与本端 EquipSlot.h 对照

### 1.1 权威槽表（逐字取自 `E:\MXD\扩展改动\Bot UI\androidequip.cpp:264-274`）

坐标定义：`kSlots[]` 的 x/y 是**相对背景 `Android/backgrnd` 左上角的绝对像素**（cpp:259-262 注释），图标 footprint `kSlotSize=32`（cpp:282），图标绘制偏移 `kIconDX=-3` / `kIconBY=kSlotSize-1=31`（cpp:305-306）。背景 345×295（cpp:285-287，orange-wz 实测一致）。

| # | label | bodypart 值 | x | y | 32×32 井范围 (x..x+31, y..y+31) | 本端 EquipSlot::Id | 命中? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | Hat | 1 | 42 | 36 | 42..73, 36..67 | `HAT = 1` (`:57`) | ✅ |
| 1 | Medal | 49 | 4 | 68 | 4..35, 68..99 | `MEDAL = 49` (`:86`) | ✅ |
| 2 | Face | 2 | 42 | 70 | 42..73, 70..101 | `FACE = 2` (`:58`) | ✅ |
| 3 | Ring1 | 12 | 108 | 67 | 108..139, 67..98 | `RING1 = 12` (`:74`) | ✅ |
| 4 | Ring2 | 13 | 140 | 67 | 140..171, 67..98 | `RING2 = 13` (`:75`) | ✅ |
| 5 | Eye | 3 | 75 | 100 | 75..106, 100..131 | `EYEACC = 3` (`:59`) | ✅ |
| 6 | Ear | 4 | 108 | 100 | 108..139, 100..131 | `EARACC = 4` (`:60`) | ✅ |
| 7 | Cape | 9 | 9 | 134 | 9..40, 134..165 | `CAPE = 9` (`:65`) | ✅ |
| 8 | Pend | 17 | 75 | 136 | 75..106, 136..167 | `PENDANT1 = 17` (`:78`) | ✅ |
| 9 | Shld | 10 | 140 | 136 | 140..171, 136..167 | `SHIELD = 10` (`:66`)；`SUBWEAPON` 是同值别名 (`:72`) | ✅ |
| 10 | Top | 5 | 42 | 133 | 42..73, 133..164 | `TOP = 5` (`:61`) | ✅ |
| 11 | Wpn | 11 | 108 | 133 | 108..139, 133..164 | `WEAPON = 11` (`:73`) | ✅ |
| 12 | Glove | 8 | 9 | 169 | 9..40, 169..200 | `GLOVES = 8` (`:64`) | ✅ |
| 13 | Belt | 50 | 75 | 168 | 75..106, 168..199 | `BELT = 50` (`:87`) | ✅ |
| 14 | Ring3 | 15 | 108 | 166 | 108..139, 166..197 | `RING3 = 15` (`:76`) | ✅ |
| 15 | Ring4 | 16 | 140 | 166 | 140..171, 166..197 | `RING4 = 16` (`:77`) | ✅ |
| 16 | Pants | 6 | 42 | 163 | 42..73, 163..194 | `BOTTOM = 6` (`:62`) | ✅ |
| 17 | Shoes | 7 | 77 | 199 | 77..108, 199..230 | `SHOES = 7` (`:63`) | ✅ |

**18 槽 bodypart 集合** = `{1,49,2,12,13,3,4,9,17,10,5,11,8,50,15,16,6,7}`，全部 ∈ 官方 BodyPart，且全部在本端枚举已有。**零新增 BodyPart、零数值改动**。

### 1.2 MEMORY 不变量对齐（用户硬约束）

`EquipSlot.h:29-53` 的锁死不变量：**枚举值 == 官方 BodyPart 绝对值**（wire 负数取反后直接作 `EQUIPPED` 容器 key）。本移植全程只读该枚举：
- 禁改 `POCKET=33`（`:85`）、`RING5=52/RING6=53`（`:92-93`）、`SUBWEAPON=SHIELD`（`:72`）、`ANDROID1..7=1200..1206`（`:119-125`）。
- 18 槽中 Ring1/2/3/4 = 12/13/15/16，与六戒 sidecar 52/53 **不冲突**；Pend = 17（PENDANT1），与 PENDANT2=51 不冲突。
- 服务端 `EquipSlot.java:38-64` 的 `allowed[]` 已含 −12/−13/−15/−16/−17/−49/−50 等，`InventoryManipulator.equip` 走的 `canWearEquipment` 校验对 bot 同样有效（GUIDE.md:165-167 / :668-670）。**无需扩服务端槽表**。

### 1.3 现金装镜像约定

cpp `:393` `worn[2][128]` = `[0]normal/[1]cash`；cash 穿戴 raw position = `-(100+bp)`（cpp:519/764），normal = `-bp`。快照解析 `if (slotPos <= -100) { band=1; bp=-slotPos-100; } else { band=0; bp=-slotPos; }`（cpp:519）。本端 `EquipSlot::from_wire_bodypart`（`:138-141`）已做 cash −1xx 归一化，可直接复用语义。

---

## 2. 协议字节表 + s9 opcode 落点

### 2.1 权威 wire 定义（GUIDE.md:130-140 / cpp:386-387, 454-490, 503-540）

**C→S 首字节 action**：`0=OPEN 1=MOVE 2=LIST 3=GIVE 4=TAKE 5=SORT`（cpp:386；GUIDE.md:133）。

| action | 字段序列（首字节后） | 客户端发包函数（cpp:line） | 服务端读法（GUIDE.md:line） |
| --- | --- | --- | --- |
| OPEN=0 | `byte botIndex` | `SendBotReq_Open` (:454-458) | `p.readByte()` (:241/:249) |
| LIST=2 | 无 | `SendBotReq_List` (:459-463) | 无 (:243-247) |
| MOVE=1 | `byte botIndex, short type, short oldPos, short newPos, short count(=1)` | `SendBotReq_Move` (:464-470) | readShort×4 (:260-264) |
| GIVE=3 | `byte botIndex, short srcType, short srcPos, short dstPos(忽略,auto)` | `SendBotReq_Give` (:471-477) | readShort×3 (:267-272) |
| TAKE=4 | `byte botIndex, short srcType, short srcPos, short dstPlayerPos(忽略)` | `SendBotReq_Take` (:478-484) | readShort×3 (:274-279) |
| SORT=5 | `byte botIndex, short tab` | `SendBotReq_Sort` (:485-490) | readShort (:281-284) |

所有位置/类型/数量均为 **signed short**，负的穿戴位原样送达（GUIDE.md:142-145）。botIndex 1-based（GUIDE.md:146）。

**S→C 首字节 respType**：`0=RESP_LIST, 1=RESP_SNAPSHOT`（cpp:387）。

| respType | 字段序列 | 权威来源 |
| --- | --- | --- |
| LIST=0 | `byte botCount` | GUIDE.md:590-604；cpp:1556-1560 |
| SNAPSHOT=1 | `byte botIndex` → `byte wornCount` → wornCount×`{short rawPos(负=cash≤-100), GW_ItemSlot(addItemInfo zeroPosition=true)}` → `byte tabCount(=5)` → 5×`{byte tabId(1..5), byte itemCount, itemCount×{short pos, GW_ItemSlot}}` → `int meso` → `short qtyCount` → qtyCount×`{byte tabId, short slotPos, short quantity}` | GUIDE.md:503-529/531-588；cpp:508-540 |

客户端 `BotPacketReader` 与 `GW_ItemSlotBase::Decode @0x004E33F9` 共享 `CInPacket.m_uOffset`，item 块逐条内联解码（cpp:243-249, 428-443, 506-507）。meso/数量块在包尾，旧客户端 `CanRead` 守卫可选读（cpp:536-538；GUIDE.md:527-529）。

### 2.2 s9 opcode 段实占核对（**不照抄 guide**）

guide 的 0x112/0x175 是 Cosmic/LumenMS 的空闲判断（GUIDE.md:48-105）。**s9 本端已大规模自定义，必须重找落点**：

| 方向 | guide 值 | s9 实况（逐字核对） | 结论 |
| --- | --- | --- | --- |
| C→S | 0x112 | `RecvOpcode.java` 全文 grep `(0x112)` **无匹配**；0x115/0x116/0x11E/0x11D 被 WORLD_MAP/COLORING 占用 (`:211-213,:231`) | **0x112 空闲，可沿用**；但需与客户端 `OutPacket::Opcode` 同步登记 |
| S→C | 0x175 | `SendOpcode.java:406 SET_ITEM_FINAL_DAMAGE(0x175)`；客户端 `PacketSwitch.cpp:447 SET_ITEM_FINAL_DAMAGE = 0x175` 对应 | **冲突，禁用**。改选空闲号 |

**推荐 s9 落点（候选，需实现前868二次 grep 确权）**：
- C→S：`RecvOpcode.BOT_EQUIP(0x112)`（沿用 guide，实测空闲）→ 客户端 `OutPacket::Opcode::BOT_EQUIP = 0x112`（目前 `:280-405` 段无 0x112）。
- S→C：选 **0x179 之外**的双端空闲号。SendOpcode 已占 0x178 WORLD_MAP_PLAYERS / 0x179 WORLD_MAP_DROP_RESULT / 0x17A SET_SKILL_BONUS / 0x17B EQUIP_GROWTH_TIP / 0x17C WORLD_MAP_QUEST_MARKS（`:381-383,:408,:452`）；**0x17D/0x17E/0x17F 未见占用**，建议 `BOT_EQUIP_SNAPSHOT(0x17D)`；对应客户端 `PacketSwitch.cpp` 的 In opcode 枚举加 `BOT_EQUIP_SNAPSHOT = 0x17D`。
- 备选：走 0x37xx 私有段（如 `0x37A0`，需双端 grep 无匹配），与 BagWindow 0x3724/0x3725 同风格（`OutPacket.h:402` / `PacketSwitch.cpp:347`）。**本轮不拍死，实现前以双端 grep 结果为准**。

> ⚠️ 任何 opcode 属「公共协议/全局数值」——按 skill「开工前确认」与用户拍板流程，落点定稿后需 lead 在写代码前二次确认。

### 2.3 客户端发包/收包范式落点（可直接套用）

- 发包：`Net/Packets/BotEquipPackets.h`（新建），仿 `BagPackets.h:28-96` —— `class XxxPacket : public OutPacket`，静态工厂 `open/list/move/give/take/sort`，构造写 `write_byte(action)` + `write_byte(botIndex)`，变长字段 `write_short`。
- 收包：`Net/Handlers/BotEquipSync.h`（新建，inline 免改 vcxproj 的桥接部分），仿 `BagWindowSync.h:22-78` —— `BotEquipSnapshot` 结构 + `enqueue/pump/clear` mutex 队列；实际字节解析放 `WaveAShellHandlers.h/.cpp`（现有自定义 handler 聚集地，仿 `BagWindowHandler` @ `WaveAShellHandlers.cpp:3496`），enqueue 后主线程 `UIBotEquip::update` pump。
- 分发：`Net/PacketSwitch.cpp` 枚举加 `BOT_EQUIP_SNAPSHOT`（约 `:445` BEAUTY_RESULT 附近），`emplace<BOT_EQUIP_SNAPSHOT, BotEquipHandler>()`（约 `:919` 附近，仿 `emplace<BAG_WINDOW_SNAPSHOT, BagWindowHandler>()` @ `:798`）。

---

## 3. 资源清单 + 导入路径（orange-wz 实测）

### 3.1 probe 环境与方法（AGENTS.md 门禁 8/18）

- 本会话工具集无 `mcp__orange_wz__*` 前缀工具；改用 **HTTP 直连 orange-wz MCP**（`http://127.0.0.1:10012/mcp`，streamable-http），握手 `initialize` → 取 `Mcp-Session-Id` → `tools/call`。返回 v1.157.49，protocol 2025-03-26。**与主路径 MCP 等价，非回退 `.nx`**。
- key 规格（`tools/_gms_key_128.b64`，172 字符 base64，128B `WzAESConstant.DEFAULT_KEY`）：GMS IV `TSPHKw==`。192/高版本零 IV `AAAAAA==`（AGENTS.md §3；本轮未涉及 192 包）。
- 服务端 GBK 错误文本按原始字节留证（本轮 `query_nodes` 曾回 `缺少必要参数` 的 GBK 乱码，改用 `get_node_tree_json` 成功）。

### 3.2 参考包实测节点（`E:\MXD\扩展改动\Bot UI\UIWindow.img`，GMS key 加载成功 isError=false）

| 节点 | 类型 | 真像素 / 属性 | cpp 引用 |
| --- | --- | --- | --- |
| `Android/backgrnd` | CANVAS ARGB4444 | **345×295**，origin(0,0) | cpp:260/:286-287/:648/:1084 |
| `Android/slotWell` | CANVAS ARGB4444 | **32×32**，origin(0,0)，z=0 | cpp 未加载（井烤进背景，cpp:261-262） |
| `Android/activeIcon` | CANVAS ARGB4444 | **36×36**，origin(2,2) | cpp:649 |
| `Android/Tab0/0..4` | CANVAS ARGB4444 | 各 **34×18** | cpp:652-655 |
| `Android/Tab1/0..4` | CANVAS ARGB4444 | 各 **34×19** | cpp:653-655 |
| `Android/BtClose/{normal,pressed,disabled,mouseOver}/0` | LIST | 四态 | cpp:666-673 |
| `Android/BtSort/{同上}/0` | LIST | 四态 | cpp:670-673 |
| `Android/BtCoin/{normal,pressed,disabled,mouseOver}` | LIST | 四态（mouseOver 动画帧） | cpp:679-687 |
| `Android/ItemNo/0..9` | CANVAS ARGB4444 | 8×11（"1"=5×11） | cpp:674-678 |
| `Android/mesosLabel` | CANVAS ARGB4444 | **30×5**，origin(0,0) | cpp:688 |
| `Android/VScr/{enabled,disabled}` | LIST | 上下箭头；cpp 实际用 `UI/Basic.img/VScr4/*`（cpp:659-665） | — |
| `Android/Tab/{enabled,disabled}` | LIST | 旧式 Tab（cpp 未用） | — |

**槽位井结论**：参考包有**独立** `Android/slotWell` 32×32，但 cpp `LoadSprites()`（:647-689）**从不加载它**，`Draw()`（:1082-1084）只 blit 一张 `backgrnd`，并明确注释「the wells already painted into the art」（cpp:261-262）。→ **18 个井已烤进 345×295 背景**，`slotWell` 属原生遗留未用件；导入时**必须带 backgrnd**（否则无井），slotWell 可选带入备查。

### 3.3 live 端实测（`E:\MXD\BeiDou-Client-xy\Data\UI\UIWindow.img`，GMS key 加载成功）

- 顶层节点 depth1 枚举：`BtUIClose, BtUIClose2, Item, Equip, Stat, Skill, ToolTip, ...` 共 80+，**无 `Android`**（probe 2026-12-02）。
- `Equip` 子树含 `backgrnd/pet/FullBackgrnd/BtPet*/BtPetEquipShow/Hide/BtCashshop...`，**无 `Equip/Android`**。
- → **本端既无独立窗 `Android/*`，也无侧栏 `Equip/Android/*`**。UIAndroidEquip.cpp:30-33 用的 `UiAssetResolve::equip_native_root()["Android"]` 来自 `UIWindow4.img` 或其他 img（需实现时确认），与本窗不共用。

### 3.4 缺失清单与导入路径（**§3.1 跨 key 硬门禁**）

需导入到 live UI 根（`E:\MXD\BeiDou-Client-xy\Data\UI\UIWindow.img` 或独立 `AndroidEquip.img`）：
1. `Android/backgrnd`（345×295，必需）
2. `Android/Tab0/0..4`、`Android/Tab1/0..4`（10 张）
3. `Android/BtClose/*/0`、`Android/BtSort/*/0`（各 4 态）
4. `Android/BtCoin/{normal/.../mouseOver/%d}`（含 hover 帧）
5. `Android/ItemNo/0..9`
6. `Android/mesosLabel`（30×5）
7. `Android/activeIcon`、`Android/slotWell`（可选）
8. 滚动条：cpp 用 `UI/Basic.img/VScr4/*`（live 需确认 Basic.img 已有 VScr4；无则一并用参考包 `Android/VScr` 替代或补入）

**强制流水线**（AGENTS.md §3.1，禁止 `Copy-Item`/裸 `save_as` 回 loaded 根）：
```
load_files(参考包 E:/MXD/扩展改动/Bot UI/UIWindow.img, key=GMS 128B, exclusive:false)
  → get_node_tree_json/find_node 定位 Android/*
  → create_img_file / copy_paste_nodes 到 staging（不同路径）
  → save_as 到 staging（≠ loaded 根）
  → batch_convert_key(目标 GMS, verify:true)（独立输出目录；change_key 单独不得作为过门证据）
  → save_as 最终产物（异路径）→ unload_all
  → 关客户端 → 原子替换进 live → --resource-probe / 短启验收
```
> 参考包本身已是 GMS key（本轮加载成功），如目标 live 也是 GMS，则 `batch_convert_key` 产物应与源一致——但仍**必须显式走一遍 + 本端 probe/短启**，不得宣称"已入库可测"（StatusBar3 教训，AGENTS.md §3.1）。

---

## 4. 客户端实现落点（file:line）

### 4.1 决策：新建 `UIBotEquip`，不动 `UIAndroidEquip`

理由：现有 `UIAndroidEquip.{h,cpp}` 是 192 原生 7+1 侧栏（`:47-60` SLOTS=ANDROID1..7+HEART，跟随 `UIEquipInventory`），与 Kaentake F8 独立窗（18 通用装备槽 + 4×6 背包 + 5 bot 选择 + 协议快照）是两套独立功能。**改造会污染侧栏且无法一一映射**。

### 4.2 新建文件清单

| 文件 | 定位 | 内容 |
| --- | --- | --- |
| `IO/UITypes/UIBotEquip.h` | 新建 | `class UIBotEquip : public UIElement`（或 `UIDragElement<PosBOTEQUIP>` 若要标题栏拖拽）；`TYPE=UIElement::Type::BOTEQUIP`；`FOCUSED=false/TOGGLED=true`。成员：`selected_bot(1..5)`、`inv_tab(1..5)`、`inv_scroll(0..12)`、`std::array<int,18> worn_itemid`、`std::array<int,96> inv_itemid`、`std::array<Point<int16_t>,18> equip_cells`、`std::array<Point<int16_t>,24> inv_cells`（可见格）、botCount、meso、js `Texture bg/tab0[5]/tab1[5]/btClose[4]/btSort[4]/btCoin/.../digit[10]` |
| `IO/UITypes/UIBotEquip.cpp` | 新建 | 构造读资源（fallback：缺资源 `active=false`/`dimension=0`，仿 `UIAndroidEquip.cpp:36-42`）；`draw` blit 背景+图标（复用 `CItemInfo`→本端 `ItemData::get(id).get_icon(false)`，见 `UIAndroidEquip.cpp:135`）；`send_cursor/doubleclick/send_icon` 复用 `Icon::Type` 范式（见下） |
| `Net/Packets/BotEquipPackets.h` | 新建 | §2.3 发包工厂，仿 `BagPackets.h` |
| `Net/Handlers/BotEquipSync.h` | 新建 | §2.3 inline 桥接，仿 `BagWindowSync.h` |
| `Net/Handlers/WaveAShellHandlers.{h,cpp}` | 修改 | 新增 `BotEquipHandler`（解析 SNAPSHOT/LIST → enqueue），仿 `BagWindowHandler` @ cpp:3496 |
| `Net/PacketSwitch.cpp` | 修改 | 枚举加 `BOT_EQUIP_SNAPSHOT`（`:445` 附近）+ `emplace`（`:919` 附近） |
| `Net/OutPacket.h` | 修改 | `OutPacket::Opcode` 加 `BOT_EQUIP=0x112`（`:300` WORLD_MAP_PLAYERS 附近，确认无重号） |
| `IO/UIElement.h` | 修改 | `enum Type` 末尾（`:260+`）加 `BOTEQUIP`；**加枚举改变 EnumMap 尺寸 → 必须整工程 Rebuild**（同类注释 `:244/:247/:250`） |
| `IO/UI.cpp` | 修改 | 构造窗口列表 `types.emplace_back(UIElement::Type::BOTEQUIP)`（`:503` ANDROIDEQUIP 附近） |
| `MapleStory.vcxproj` | 修改 | `<ClCompile Include="IO\UIBotEquip.cpp" />`（`:448` UIAndroidEquip.cpp 旁）、`<ClInclude Include="IO\UIBotEquip.h" />`（`:889`）、`BotEquipPackets.h`/`BotEquipSync.h`（参照 `:934-935` Bag 项） |

### 4.3 复用范式逐项映射

| Kaentake cpp 机制 | 本端落点 | 证据 |
| --- | --- | --- |
| 背景整图 blit + 图标叠加 | `Texture::draw(DrawArgument(position, alpha))` + `ItemData::get(id).get_icon(false)` | `UIAndroidEquip.cpp:44-58,135` |
| 18 纸娃娃槽命中 | `Point 数组 + Rectangle.contains`（本端 `slot_by_position` @ `UIAndroidEquip.cpp:171-183`） | 同上 |
| 背包 4×6 网格 / 滚动 | `kInvCols=4/kInvVisRows=6/kInvTop=48/kColW=36/kInvRowH=34/kInvCap=96`（cpp:291-299）→ 24 可见格 + `m_nInvScroll` 0..12（`MaxScroll=24-6` cpp:726）；网格坐标 `InvRect` @ cpp:354-360 | 直接照搬常量 |
| 分类 Tab 0/1 | 5 个 `m_rcTabs`，`kTabStart=174/kTabPitch=32/kTabW=36`（cpp:975-979），选中态画最后（cpp:1156-1161） | 照搬坐标 |
| 拖拽装备/卸下 | 本端 `Icon::Type::drop_on_items/drop_on_equips`（`UIAndroidEquip.cpp:330-352` `AndroidIcon`）；装备 `EquipItemPacket(slot,eqslot)` / 卸下 `UnequipItemPacket(source,slot)` | **但 bot 装备走自定义 MOVE 协议**，不能调本端 `EquipItemPacket`（那是玩家自己的）。新 `BotEquipPacket::move` 发 `botIndex,1,oldPos,newPos`，由服务端 apply 到 bot |
| 玩家→bot / bot→玩家 | cpp `HandleExternalDrop`/`SendToPlayer`（:851-863/:905-916）→ 本端 `UIBotEquip::send_icon` 解析外部 drag 源；`GIVE`/`TAKE` 走新包；cash 装服务端双向拦截（GUIDE.md:346-350） | — |
| 排序按钮 | cpp `SendBotReq_Sort`（:485-490）→ 新 `BotEquipPacket::sort`；服务端 `sortAndMerge`（GUIDE.md:397-452） | — |
| 双击装备/卸下 | cpp `ActivateCell`（:808-817）→ 本端 `doubleclick` 内调 `move/give/take` | — |
| tooltip | 本端 `UI::get().show_equip(Tooltip::Parent::EQUIPINVENTORY, slot)`（`UIAndroidEquip.cpp:305-307`），但 bot 物品不在玩家 Inventory；SNAPSHOT 带完整 GW_ItemSlot，需在 `BotEquipSync` 侧重建轻量 itemId/数量用于 tooltip（本端无 `GW_ItemSlotBase` 可直接造，需评估复用 `ItemData`/`Tooltip` 的 path） | **实现前决策点**：tooltip 降级为「itemId + 名称」还是完整原生 tooltip |
| F8 入口 | cpp hook `CField::OnKey @0x00529968`（:545,1483-1494）；本端无该 hook 范式，改用 `UI::send_key` 分发（F8=VK_F8=0x77）在 `UI.cpp` 或 `UIKey` 处理，无则新增注意与现有键位不冲突（当前 `IO/` grep 无 VK_F8 占用） | — |

### 4.4 空态与资源缺失防线（skill 门禁「空态 vs 渲染 bug」）

- 资源缺 `Android/backgrnd` → 构造即 `active=false`（仿 `UIAndroidEquip.cpp:38-41`），不得画出空窗。
- botCount=0（服务端 LIST 回 0）→ 5 个 selector 全灰，仍绘制背景与空槽（可见空态）。
- SNAPSHOT 未到 → 18 槽 + 96 格全空图标，meso=0，不得崩溃。

---

## 5. 服务端实现落点（file:line）

| 文件 | 修改 | 定位与要点 |
| --- | --- | --- |
| `gms-server/src/main/java/org/gms/net/opcodes/RecvOpcode.java` | 末尾 `;` 前加 `BOT_EQUIP(0x112)` | `:275-276` BAG_WINDOW 后、`;` 前；0x112 实测空闲 |
| `.../SendOpcode.java` | 加 `BOT_EQUIP(<新号>)` | `:478-479` BAG_WINDOW 后；**不用 0x175**（被 SET_ITEM_FINAL_DAMAGE 占用 @ `:406`） |
| `.../net/PacketProcessor.java` | `registerHandler(RecvOpcode.BOT_EQUIP, new BotEquipHandler())` | `registerCommonHandlers()` `:138-155` 或对应版本注册块；仿 `:142-154` 自定义 handler 风格 |
| `.../net/server/channel/handlers/BotEquipHandler.java`（新建） | 全文照 GUIDE.md:196-453 改写包名/import 适配 s9（`org.gms.*`） | 6 action 分发；hostile input 守卫；cash 双向拦截；all-or-nothing checkSpace；add-then-remove；SORT 的 lockInventory try/finally |
| `.../tools/PacketCreator.java` | 加 `botEquipSnapshot(int, Character)` / `botEquipList(int)` | GUIDE.md:531-597；复用 `addItemInfo(p,item,true)`；**先确认 s9 `PacketCreator` 已有 `addItemInfo(OutPacket,Item,boolean)` 同签名**（若无，按 s9 实际序列化器调整，禁发明字段） |
| `.../client/inventory/manipulator/InventoryManipulator.java` | **不改**，仅复用 | `equip @:532` / `unequip @:721` / `move @:487` / `checkSpace @:295` / `addFromDrop @:178` / `removeFromSlot @:406` 全部已存在且签名与 GUIDE.md:456-482 一致 |
| `.../constants/inventory/EquipSlot.java` | **不改** | 18 槽 bodypart 的 allowed 已覆盖（`:21-66`） |
| `Character.getBotEquip` / DB | **无此方法、无 DDL** | bot 是 `BotManager` 里真实 `Character`，快照直接读 `bot.getInventory(EQUIPPED)`（GUIDE.md:542-543）；持久化走既有 character save（GUIDE.md:654-659）。**若实现中发现需新字段 → 停下来列 DDL 并请求授权，本轮不含** |

**服务端 API 适配风险**：GUIDE.md 是 Cosmic/HeavenMS 包结构（`client.Character`/`net.AbstractPacketHandler`），s9 是 `org.gms.*`；`BotManager.getInstance()/spawnedBotCount()/getOwnedBotCharacters()` 三个方法在 s9 **是否存在、签名是否一致需实现前 grep 确权**（GUIDE.md:35-44 声明的是 Cosmic 侧）。若 s9 无 recruitable-bot 系统，整个服务端方案需重做——**这是头号阻塞风险**（见 §7）。

---

## 6. 任务分解（有序含依赖）+ 验证门禁

### 6.1 任务台账（实现阶段逐项勾选，本轮全部 pending）

| # | 任务 | 依赖 | 闭环/预留 |
| --- | --- | --- | --- |
| T0 | 决策点确认：S→C 新 opcode 定号、tooltip 降级级别、s9 BotManager 是否存在 | 用户/lead | 闭环 |
| T1 | 服务端 opcode 双端确权（grep 0x112/新号全库无重号） | T0 | 闭环 |
| T2 | 服务端 `BotEquipHandler.java` + `PacketCreator` 两方法 + 注册 + 编译 | T1 | 闭环 |
| T3 | 资源导入（§3.4 流水线）+ 本端 `--resource-probe` | T1 | 闭环 |
| T4 | 客户端 `BotEquipPackets.h` / `BotEquipSync.h` / WaveAShellHandlers 解析 + PacketSwitch 注册 | T1 | 闭环 |
| T5 | 客户端 `UIBotEquip.{h,cpp}`（UIElement/Type/UI.cpp/vcxproj） | T3,T4 | 闭环 |
| T6 | F8 入口接入 + 空态/降级 | T5 | 闭环 |
| T7 | 两端构建 + 服务端重启 + resource probe + live SHA | T2-T6 | 闭环 |
| T8 | 真机点测（用户执行） | T7 | **未验/预留** |

### 6.2 验证门禁（**源码证据 ≠ 真机验收**）

1. **两端编译**：客户端整工程 Rebuild（加 `UIElement::Type::BOTEQUIP` 改 EnumMap 尺寸，必须全量不可增量）；服务端 `mvn -pl gms-server -am package -DskipTests`（或项目实际脚本）。
2. **服务端产物 mtime**：编译后核对 target jar/class 的 mtime > 源码 mtime；部署后再次核对 live 目录产物 mtime。
3. **重启**：服务端完整重启（opcode 枚举 + PacketProcessor 注册在启动期生效）。
4. **resource probe**：`--resource-probe` 确认 UI 根含 `Android/backgrnd` 345×295 且进程不 `0xc0000374`（AGENTS.md §3.1）。
5. **live SHA**：按用户 MEMORY「声明已部署前实时核对 live 产物 SHA」，登录器会回滚 exe，部署后实时 `sha256sum` 比对。
6. **真机未验声明**：本轮及文档阶段未做真机点测；OPEN/LIST/MOVE/GIVE/TAKE/SORT 六项真机用例（GUIDE.md:704-722）须由用户在实机逐项验证后才可称"闭环"。**未经真机不得声称"已验证/已完成"**。

---

## 7. 风险与回滚

| 风险 | 等级 | 证据/影响 | 缓解/回滚 |
| --- | --- | --- | --- |
| **s9 无 recruitable-bot 系统** | 高 | GUIDE.md 全篇依赖 `server.bots.BotManager`；s9 是否存在未确权 | T0 先 grep；无则服务端方案重做（或改接 s9 现有 bot/雇佣系统），不得硬套 |
| **0x175 下行冲突** | 高 | `SendOpcode.java:406` + `PacketSwitch.cpp:447` 已占 | 用新号（§2.2）；禁用 0x175 |
| **资源跨 key 坏包** | 高 | AGENTS.md §3.1 StatusBar3 教训：`0xc0000374` 堆损坏 | 强制 `batch_convert_key(verify:true)` + probe + 短启；坏包移走即恢复 |
| **EnumMap 尺寸变化** | 中 | `UIElement.h:244/247/250` 反复注明加 Type 必须整工程 Rebuild | T7 全量 Rebuild，禁增量 |
| **tooltip 不完整** | 中 | bot 物品不在玩家 Inventory，本端无现成 GW_ItemSlot 造物路径 | T0 决策降级；文档写清预留 |
| **现金装误转移** | 中 | GUIDE.md:346-350 双向拦截 | 服务端 `isCash` 守卫；真机用 cash 装验证 |
| **并发 dupe** | 中 | GUIDE.md:351-359 add-then-remove + checkSpace | 服务端照抄守卫；真机满包验证 |
| **回滚** | — | 客户端：移除 `UIBotEquip` 文件/vcxproj 项/UI Type/UI.cpp 项/F8 入口，资源从 live 移走；服务端：移除 opcode/handler/PacketCreator 方法/注册；均无 DB 变更，无需数据迁移 | 每步 git 原子提交，单点可 revert |

---

## 8. 证据来源清单（本轮实读，逐字）

1. `E:\MXD\扩展改动\Bot UI\androidequip.cpp` — 全 1582 行（revision f3abbfa1…）
2. `E:\MXD\扩展改动\Bot UI\ANDROIDEQUIP_SERVER_CHANGES_GUIDE.md` — 全 722 行（revision 2c502b15…）
3. `E:\project\MapleStory-Client\Character\Look\EquipSlot.h` — 全 156 行（revision 816d7ad6…）
4. `IO/UITypes/UIAndroidEquip.{h,cpp}`、`IO/UITypes/UIEquipInventory.h`、`IO/UIElement.h:235-264`、`IO/UI.cpp:490-514`
5. `Net/OutPacket.h`（`:280-439` opcode 段 + `:408-434` write 原语）、`Net/PacketSwitch.cpp`（`:330-489` 枚举 + `:798/:919` emplace）、`Net/Packets/BagPackets.h`、`Net/Handlers/BagWindowSync.h`
6. `E:\project\BeiDou-Server_s9\...\RecvOpcode.java`（全 293）、`SendOpcode.java`（全 495）、`PacketProcessor.java`（`:130-159` + register）、`EquipSlot.java`（全 154）、`InventoryManipulator.java`（方法行号见 §5）
7. orange-wz MCP probe（2026-12-02）：参考包 `Bot UI/UIWindow.img` 与 live `BeiDou-Client-xy/Data/UI/UIWindow.img` 节点树，key=GMS 128B `tools/_gms_key_128.b64`，IV=`TSPHKw==`；原始响应存 `_xy_test_temp/f8probe/`（临时产物，真机后可清）

**本文所有结论 = 源码/配置/资源证据；真机未验，live SHA 未核对（未部署）。**
