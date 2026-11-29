# 197 TMS280 原生实现审计：魔女森林 / 突破石 vs s9 移植

- 性质：**只读调研**。除本报告外未修改任何文件。
- 执行时间：2026-11-25（Asia/Shanghai）。
- 197 源码根：`E:/download/冒险岛TMS280/197/2026-05-16服务端带源码/server197/src`（共 952 个文件，其中 915 个 `.java`）。
- s9 当前实现根：`E:/project/BeiDou-Server_s9/gms-server/src/main/java/org/gms`。
- 证据口径：所有结论均带 `file:行号` 或全库 grep/字节级扫描 0 命中证据；未做真机抓包/点测，凡涉及运行期语义均标注为「源码静态推断」。

---

## 0. 版本确认

| 项 | 证据 |
|---|---|
| 197 版本常量 | `constants/ServerConstants.java:38` — `public static final short MapleVersion = 197;` |
| 197 登录握手校验 | `handling/login/handler/MapLoginHandler.java:24-26` — `mapleVersion != 197` 直接拒绝 |
| 其他 197 分支 | `client/MapleCharacter.java:10878`、`handling/channel/handler/NPCHandler.java:181,201,409`、`handling/opcode/RecvPacketOpcode.java:649` |
| 附加常量 | `constants/ServerConstants.java:41-42` — `maxLimitbreakVersion = 2`、`maxLimitbreak = 2000000000` |

**结论：源码确为 MapleVersion=197，与任务前提一致。**

---

## 1. 全库关键词 grep 结果（任务第 1 条）

### 1.1 方法说明（重要，防漏检）

`ops_grep` 报告 30 个文件因 `invalid-encoding` 被跳过（197 源码混有 GBK/UTF-8）。为得到可信的「0 命中」结论，另用 Python 对 **全部 952 个文件**做**字节级**扫描，同时匹配 UTF-8 与 GBK 两种中文编码的字节序列（只读，无写入）。扫描脚本未落盘（内联 `python -c`）。

### 1.2 识别性关键词命中清单

| 关键词 | 197 全库命中数 | 证据 |
|---|---|---|
| `WitchForest` | **0** | 字节级全库扫描 952/952 文件，0 命中 |
| `WitchWorld` | **0** | 同上 |
| `ForestOfWitch` | **0** | 同上 |
| `WitchForestUI` | **0** | 同上 |
| `CN_50100` | **0** | 同上 |
| `UIWindowCN` | **0** | 同上 |
| `Limitbreakthrough` / `LimitBreakthrough` | **0** | 同上 |
| `BreakthroughStone` | **0** | 同上 |
| `0x3719` / `0x371B` / `0x371F` | **0** | 同上；`handling/opcode/RecvPacketOpcode.java`、`SendPacketOpcode.java` 全文无任何 `0x37xx` 十六进制 opcode |
| 文件名含 `UIWindow` / `50100` / `CN_` / `forest` | **0** | 全树路径扫描 0 命中（唯一含 witch 的路径是 `icon/switch.png` 的 "sw**itch**" 误命中） |
| 中文 `魔女`（UTF-8 与 GBK 字节均查） | 3 | 均为无关剧情/道具文案，见下 |
| 中文 `突破石`（UTF-8 与 GBK 字节均查） | 2 | 均为装备伤害上限突破相关提示，见下 |
| `BM_WITCHFORES_MEGA` | 1 | `handling/opcode/BroadcastMsgType.java:37` — 仅枚举声明，**全库无任何引用** |

### 1.3 唯一相关枚举常量的「死代码」验证

- `handling/opcode/BroadcastMsgType.java:37` — `BM_WITCHFORES_MEGA(60);`
- 全库 `BroadcastMsgType.BM_*` 的实际使用点共 16 处，全部集中在 `tools/packet/MessengerPacket.java:235,248,264,274,283,293,302,312,323,333,344,355,366,377,388,395`，对应的常量是 `BM_TRIPLE_MEGAPHONE`、`BM_ITEM_MEGAPHONE`、`BM_UTILDLGEX`、`BM_LOTTERYITEMSPEAKER`、`BM_PICKUP_MEGAPHONE`、`BM_GACHAPON_MEGA`、`BM_SPEAKERCHANNEL`、`BM_MEGAPHONE`、`BM_SPEAKERBRIDGE`、`BM_SPEAKERWORLD_GUILDSKILL`、`BM_CAKE_MEGA`、`BM_PIE_MEGA`、`BM_HEART_MEGA`、`BM_WHITEBONE_MEGA`、`BM_NOTICEWITHOUTPREFIX`、`BM_NOTICE` —— **没有一处使用 `BM_WITCHFORES_MEGA`**。
- 即：197 只有一个未被使用的广播类型枚举残留，不存在魔女森林的 handler、packet 或动画逻辑。

### 1.4 「witch / forest」精确 token 命中（排除 switch 误命中）

字节级 `switch` 排除后的精确命中共 7 条，全部无关：

| file:line | 内容 | 判定 |
|---|---|---|
| `constants/BattleConstants.java:236` | `case Witch:` | 口袋妖怪（BattleConstants）宠物类型 |
| `constants/BattleConstants.java:521` | `Witch(PokemonItem.Ice_Pick, ...)` | 同上 |
| `handling/channel/handler/InventoryHandler.java:1771` | `getEventManager("PQ_PoisonForest")` | 毒森林 PQ 活动 |
| `handling/world/party/PartySearchType.java:10` | `ElinForest(40, 200, 1005, false)` | 精灵森林组队搜索 |
| `scripting/map/MapScriptMethods.java:1091` | `"The forest of fairies ..."` | 地图提示文案 |
| `scripting/map/MapScriptMethods.java:1568` | `"temaD/enter/teraForest"` | 地图特效路径 |
| `handling/opcode/BroadcastMsgType.java:37` | `BM_WITCHFORES_MEGA(60)` | 死枚举，见 §1.3 |

### 1.5 中文命中逐条

| file:line | 内容（原文为 UTF-8 中文） | 判定 |
|---|---|---|
| `handling/channel/handler/UseCashItemHandler.java:897` | 「…魔女猫咪召唤袋子来获得。」 | 点券道具「魔女猫咪召唤袋子」文案，与魔女森林 UI 无关 |
| `handling/channel/handler/UseCashItemHandler.java:2112` | 「…魔女猫咪召唤袋子来获得.」 | 同上 |
| `server/maps/MapleMapFactory.java:1039` | 「被束缚在冰里的魔女睁开了眼睛。」 | 怪物刷新提示文案 |
| `handling/channel/handler/InventoryHandler.java:1632` | 「如果要领取突破石，请确保消耗栏至少有1个空位！」 | **装备伤害上限突破石**（见 §3.3），非角色破功值道具 |
| `server/MapleItemInformationProvider.java:2600` | 「你已经使用过突破极限+极限突破石活动突破极限效果了。无法再次使用。」 | 同上 |

---

## 2. 魔女森林 handler：197 不存在（任务第 5 条前置结论）

**结论：197 无原生魔女森林实现。** 证据：

1. §1.2 全库 952 文件字节级扫描：`WitchForest`、`WitchWorld`、`ForestOfWitch`、`WitchForestUI`、`CN_50100`、`UIWindowCN`、`0x3719`、`0x371B`、`0x371F` 全部 **0 命中**。
2. 没有 `WitchForestHandler` / `WitchConfigManager` 类，也没有对应 opcode 注册（197 opcode 表 `handling/opcode/RecvPacketOpcode.java` / `SendPacketOpcode.java` 无 `0x37xx`）。
3. 唯一残留 `BM_WITCHFORES_MEGA(60)` 为未引用枚举常量（`BroadcastMsgType.java:37` vs `MessengerPacket.java:235-395` 的实际使用清单）。
4. 因此任务第 2 条（「若找到魔女森林 handler，逐字段列出协议」）**无对象可列**：不存在 C→S/S→C opcode、请求结构（action/drawType）、回包结构（奖励/评级/倒计时/广播）、抽奖规则或奖励表来源可供提取。任何声称「197 原生魔女森林用 X opcode / Y 字段」的说法都无源码依据。
5. 与仓库已有 192 侧证据一致：`notes/ida-192.md:70,73,76` 记录 192 客户端二进制对 `CN_50100`/`WitchForest`/`魔女` 等 0 命中；`notes/wz-deps.md:7,58-91` 只证明 **WZ 资源节点存在**（`UIWindowCN.img/CN_50100` 28 子节点、`CN_Limitbreakthrough` 7 子节点）。即该功能在 192 侧也只有资源、无静态逻辑证据；197 侧连资源路径名都不存在。

---

## 3. 197 的「突破」机制（任务第 3 条）：武器伤害上限突破，不是角色破功值

197 有两套互相独立的「突破」系统，均**不是** s9 移植的角色破功值（player damage / limitBreak 值）：

### 3.1 系统 A：武器伤害上限突破卷轴（26140xx，装备字段 `limitBreak` / `addLimitPoint`）

| 规则维度 | 197 原生实现（file:line） |
|---|---|
| 触发道具判定 | `constants/ItemConstants.java:1089-1091` — `isLimitBreakScroll(itemId)` = `itemId / 100 == 26140`；`:1078-1087` — `isAddLimitBreakScroll` 仅 `2614082` |
| 使用前置 | `handling/channel/handler/ItemScrollHandler.java:181-203` — 必须武器（182）；附加型需 `getAddLimitNum() < 1`（186-191）与账号 `502739/limit` 未用（192-197）；普通型检查上限（199-203） |
| 消耗道具 | 卷轴本身 `26140xx`（`ItemScrollHandler.java:89-96` 从 USE/CASH 栏取 scroll，成功后扣卷） |
| **成功率来源** | `server/MapleItemInformationProvider.java:2495` `succe = getScrollSuccess(scrollId)` → WZ `info/success`；`:2496` 手艺加成 `trait(craft).getLevel()/10`（仅 2040/2047 段）；`:2497-2500` 幸运卷轴 +10 并消耗；`:2501` `success = succe + craft + lucksKey`；`:2546-2548` GM 强制 100% |
| 成功判定 | `MapleItemInformationProvider.java:2557` `Randomizer.nextInt(100) <= success`（注意 `<=`，含等于） |
| **增量字段来源** | `MapleItemInformationProvider.java:3774-3778` `getScrollLimitBreak(itemId)` = `getItemProperty(itemId, "info/incALB", 0)` → **WZ `info/incALB`**；`:2561` `totalLimitBreak += getScrollLimitBreak(scrollId)` |
| 上限 | `configs/ServerConfig.java:205-206` `channel.player.limitbreak` 默认 `5000000`；`MapleItemInformationProvider.java:2565-2568` 超上限则拒绝；`ItemConstants.java:1093-1096` `getLimitBreakSurplus` = `CHANNEL_PLAYER_LIMITBREAK - ii.getLimitBreak(itemId)`（基础值来自 WZ `info/limitBreak`，`MapleItemInformationProvider.java:3747-3748` 默认 999999L） |
| 写入角色/装备 | `MapleItemInformationProvider.java:2573` `equip.setLimitBreak(totalLimitBreak + equip.getLimitBreak())`；附加型 `:2593` `limitPoint = parseLong(chr.getOneAccountInfo(502739, "point"))`、`:2609-2617` 成功后写 `502739/limit=1,limitPoint,limitName` 且 `equip.setAddLimitInfo("point:2")`、`setAddLimitPoint(limitPoint)`、`setAddLimitNum(1)` |
| 效果（回包） | `MapleItemInformationProvider.java:2575` / `:2618` `InventoryPacket.LimitBreakEffect(chrId, Result, scrollId, scroll.getPosition(), success, equip.getLimitBreak()/getAddLimitPoint(), Result ? totalLimitBreak/limitPoint : 0L, equip)`；`tools/packet/InventoryPacket.java:957-968` 写 `SendPacketOpcode.LIMITBREAK_EFFECT` |
| opcode | `handling/opcode/SendPacketOpcode.java:87` — `LIMITBREAK_EFFECT(834)`（十进制 834 = 0x0342，非 0x371x） |
| 字段载体 | `client/inventory/Equip.java:68,70` `limitBreak` / `addLimitPoint`；`:1813-1834` getter/setter；`tools/packet/PacketHelper.java:933,935` `writeLong` 两个字段 |
| 持久化 | `client/inventory/ItemLoader.java:111-113,404-406,537-539,785-787` — DB 列 `limitBreak`、`addLimitPoint` |
| 与角色属性关系 | `client/PlayerStats.java:8093-8109` `getLimitBreak(chr)`：基础 999999L，`ii.getLimitBreak(weapon) + weapon.getLimitBreak() + weapon.getAddLimitPoint()`，副武器取较大值；用于伤害封顶 `client/PlayerSkillHandler.java:4011-4021,4068`、`server/life/MapleMonster.java:1935-1937`、`server/maps/pvp/MaplePvp.java:106` |
| 附加型文案 | `server/MapleItemInformationProvider.java:2600` 「突破极限+极限突破石活动…无法再次使用」 |

### 3.2 系统 B：突破能量（账号排行，LOAD_GAME_INFO 子协议）

| 维度 | 197 原生实现 |
|---|---|
| 入口 | `handling/channel/handler/PlayerHandler.java:4582-4612` — `resetSkillMode` 的 `case 40` / `case 41` |
| 请求结构 | `PlayerHandler.java:4586-4587` `mode = readInt()`、`itemNum = readInt()`；`:4609-4610` case 41 读 `mode`、`value2` |
| 消耗道具 | `PlayerHandler.java:4588` 道具 `4036845`；`:4592` `limitEnergy += itemNum * 100000L`；`:4596` `removeItem(4036845, itemNum)` |
| 档位推进 | `PlayerHandler.java:4597-4603` `solt = limitEnergy / 50000000L`，写账号 `501977/open`（上限 17） |
| 回包 | `PlayerHandler.java:4589,4605` `useLimitbreakRespond(...)` |
| opcode 封装 | `tools/MaplePacketCreator.java:6765-6773` — `LOAD_GAME_INFO` + 固定 `3F 7D 24 B3` + `writeShort(25)` + ascii + long；`handling/opcode/SendPacketOpcode.java:142` — `LOAD_GAME_INFO(493)` |
| 其他子协议 | `MaplePacketCreator.java:6680-6699` 子码 22（`loadLimitbreakInfo`：int 501977、502739、maxLimitbreak、maxNum、两个 reversed long 时间）；`:6702-6723` 子码 23（排行）；`:6745-6762` 子码 24（更新响应） |
| 初始化 | `handling/channel/handler/InterServerHandler.java:519` `loadLimitbreakInfo(2000000000, 2)` |
| 脚本侧 | `scripting/AbstractPlayerInteraction.java:2846-2880`（`changeLimitBreak` / `WeaponLimitBreak`）、`:4965-4966`、`:5346`（`limitbreakRank`） |

### 3.3 「197 突破石」与「192 突破石（破功值）」是否同一机制？

**不是同一机制，证据如下：**

| 比较项 | 197 系统 A | s9 移植（对应 192 `CN_Limitbreakthrough`） |
|---|---|---|
| 作用对象 | 装备（武器）`Equip.limitBreak` / `addLimitPoint`（`Equip.java:68,70`） | 角色 `player.getDamage()` / `gainLimitBreak()`（`net/server/handlers/BreakthroughStoneHandler.java:48-51`） |
| 消耗道具 | 卷轴 `26140xx`（`ItemConstants.java:1089-1091`）；附加型 `2614082` | DB 配置的 `BreakthroughTierDO.itemId`（`BreakthroughStoneHandler.java:37-46`） |
| 成功率 | WZ `info/success` + 手艺 + 幸运卷（`MapleItemInformationProvider.java:2495-2501`） | DB 表 `breakthrough_tier.success_rate`，`nextInt(100) < rate`（`BreakthroughStoneHandler.java:49`） |
| 增量 | WZ `info/incALB`（`:3774-3778`）/ 账号点 `502739/point`（`:2593`） | DB 表 `breakthrough_tier.delta`（`BreakthroughStoneHandler.java:50`） |
| 上限 | `ServerConfig.CHANNEL_PLAYER_LIMITBREAK`（`ServerConfig.java:205-206`） | s9 `gainLimitBreak()` 内部 clamp（handler 注释 :51） |
| opcode | `LIMITBREAK_EFFECT(834)`（`SendPacketOpcode.java:87`） | `BREAKTHROUGH_STONE_SNAPSHOT(0x371C)`（`SendOpcode.java:391`） |

197 的「突破石」文案（`InventoryHandler.java:1632`）指**武器伤害上限突破石**（卷轴类）；而 192 的 `CN_Limitbreakthrough` UI（`notes/wz-deps.md:32-57`）对应的是角色「破功值/突破值」提升。两者名称相近、机制不同。197 系统 B（突破能量）则是账号级排行榜养成，与两者都不同。

---

## 4. s9 移植实现逐条对照（任务第 4 条）

### 4.1 s9 现状（先核实用户列出的文件）

| 用户描述路径 | 实际存在路径（核实结果） |
|---|---|
| `server/witch/WitchConfigManager.java` | ✅ `org/gms/server/witch/WitchConfigManager.java`（234 行） |
| `server/handlers/WitchForestHandler.java` | ⚠ 实际在 `org/gms/net/server/handlers/WitchForestHandler.java`（126 行） |
| `server/handlers/BreakthroughStoneHandler.java` | ⚠ 实际在 `org/gms/net/server/handlers/BreakthroughStoneHandler.java`（73 行） |
| `server/WitchForestRewards.java`（已删） | ✅ 不存在（glob 0 命中），与描述一致 |
| `server/BreakthroughStoneConfig.java`（已删） | ✅ 不存在（glob 0 命中），与描述一致 |

opcode 定义与注册：
- `net/opcodes/RecvOpcode.java:221` — `WITCH_FOREST_ACTION(0x3719)`
- `net/opcodes/RecvOpcode.java:222` — `BREAKTHROUGH_STONE_ACTION(0x371B)`
- `net/opcodes/SendOpcode.java:390` — `WITCH_FOREST_SNAPSHOT(0x371A)`
- `net/opcodes/SendOpcode.java:391` — `BREAKTHROUGH_STONE_SNAPSHOT(0x371C)`
- `net/opcodes/SendOpcode.java:396` — `WITCH_FOREST_BROADCAST(0x371F)`
- `net/PacketProcessor.java:151-152` — 两个 handler 注册

### 4.2 逐条差异表

| # | 对照维度 | s9 移植 | 197 原生 | 判定 |
|---|---|---|---|---|
| 1 | 魔女森林 C→S opcode | `0x3719`（`RecvOpcode.java:221`） | 无（0 命中，§1.2） | **无法对照**；197 无原生，0x3719 不是「197 原生值」 |
| 2 | 魔女森林 S→C 快照 | `0x371A`（`SendOpcode.java:390`） | 无 | 同上 |
| 3 | 魔女森林广播 | `0x371F`（`SendOpcode.java:396`），`WitchForestHandler.java:79-86` 高评级 `g>=1` 走 `worldServer.broadcastPacket` | 无；唯一残留 `BM_WITCHFORES_MEGA(60)` 是未使用枚举（`BroadcastMsgType.java:37`） | **不一致/无法对照**；197 无任何广播实现，`BM_WITCHFORES_MEGA` 不能作为协议依据 |
| 4 | 突破石 C→S opcode | `0x371B`（`RecvOpcode.java:222`） | 无该 opcode；相关只有 `LOAD_GAME_INFO(493)` 子码 22-25 与 `LIMITBREAK_EFFECT(834)`（`SendPacketOpcode.java:142,87`） | **不一致** |
| 5 | 突破石 S→C 快照 | `0x371C`（`SendOpcode.java:391`） | 无 | 不一致 |
| 6 | 魔女森林请求结构 | `[byte action(0=OPEN,1=DRAW)][byte drawType 0..3]`（`WitchForestHandler.java:27,35-41`） | 无 | 无来源可核；与 192 资源 `button:50/50X10/100/100X10`（`notes/wz-deps.md:58-91`）语义相容但**无协议证据** |
| 7 | 突破石请求结构 | `[byte action(0=OPEN,1=USE)][int itemId]`（`BreakthroughStoneHandler.java:25,32-36`） | 197 case 40 为 `[int mode][int itemNum]`（`PlayerHandler.java:4586-4587`） | **字段结构不一致**（即使忽略 opcode） |
| 8 | 抽奖消耗 | 点券 NX，`cost(highPool)` 从 DB `cost50/cost100`（`WitchConfigManager.java:112-118`，`WitchForestHandler.java:49-63`） | 无魔女森林；197 点券道具走 `UseCashItemHandler.java` 通用路径 | 无原生可对照 |
| 9 | 抽奖奖励表来源 | DB 三表 `witch_reward` / `breakthrough_tier` / `witch_activity_config`（`WitchConfigManager.java:4-9,63-100`） | 无魔女森林；197 卷轴增量来自 WZ `info/incALB`（`MapleItemInformationProvider.java:3774-3778`） | **规则来源不一致**（DB vs WZ；且对象不同） |
| 10 | 突破成功率来源 | DB `success_rate`（`BreakthroughStoneHandler.java:49`） | WZ `info/success` + 手艺 + 幸运（`MapleItemInformationProvider.java:2495-2501`） | **不一致** |
| 11 | 突破增量来源 | DB `delta`（`BreakthroughStoneHandler.java:50`） | WZ `info/incALB` 或账号点 `502739/point`（`MapleItemInformationProvider.java:3774-3778,2593`） | **不一致** |
| 12 | 突破作用对象 | 角色 `player.getDamage()` / `gainLimitBreak()`（`BreakthroughStoneHandler.java:48-51`） | 装备 `Equip.setLimitBreak(...)` / `setAddLimitPoint(...)`（`MapleItemInformationProvider.java:2573,2615`） | **机制不同**（角色破功值 vs 武器伤害上限） |
| 13 | 倒计时语义 | `secondsUntilEnd()` 发到 snapshot（`WitchForestHandler.java:103-111`） | 197 无魔女森林倒计时；仅 `MaplePacketCreator.java:6697-6698` 突破能量的时间字段 | 无原生可对照 |
| 14 | 广播/动画语义 | 评级 `g>=1` 全服广播（`WitchForestHandler.java:79-86`）；`g>=4` 置 special（:77） | 197 无对应动画/广播 handler | 无原生可对照 |
| 15 | 评级字段 | DB `WitchRewardDO.grade`（`WitchForestHandler.java:75-77`） | 197 无；192 资源侧 `CN_50100/Grade` 5 帧、`Type` 5 帧（`notes/wz-hidden-features.md:25-28`） | 仅资源层可对照，协议层无证据 |

### 4.3 关于「0x3719/0x371A/0x371B/0x371C/0x371F 是否与 197 原生一致」的直接回答

**否，且问题本身不成立：**

1. 197 opcode 表（`handling/opcode/RecvPacketOpcode.java`、`SendPacketOpcode.java`）**全文无任何 `0x37xx` 字面量**（字节级扫描 0 命中）。
2. 197 与「突破」相关的 opcode 是十进制 `LOAD_GAME_INFO(493)` = 0x01ED、`LIMITBREAK_EFFECT(834)` = 0x0342（`SendPacketOpcode.java:142,87`），魔女森林 opcode 根本不存在。
3. 因此 s9 的 0x3719 / 0x371A / 0x371B / 0x371C / 0x371F 是**移植侧自定义值**，不可能与「197 原生」一致；也不能借 197 源码证明其正确性。
4. 192 侧同样无协议证据：`notes/ida-192.md:70,73,76` 二进制 0 命中、`:111,122` 明确「无法从二进制取证 opcode/包结构，需运行期抓包」。**这些 opcode 的权威性只能来自 192 服务端/客户端运行期抓包，当前源码审计无法确认也无法否定其是否匹配真实 192 协议。**

### 4.4 对移植方案的可用性结论

- 若验收标准是「与 197 台服原生一致」：**无法满足**，因为 197 既无魔女森林，也无对应的角色破功值突破石 UI/协议；唯一沾边的 `BM_WITCHFORES_MEGA` 是死枚举。
- 若验收标准是「192 国服资源 + 自建逻辑自洽」：s9 当前 DB 驱动实现是自洽的（`WitchConfigManager.java:21-24,47-104` 严格 DB 语义），但**协议号与字段结构属于自定义假设**，需在报告中如实标注「未经 192 运行期抓包验证」。
- 197 的卷轴突破逻辑（`MapleItemInformationProvider.java:2493-2619`）可作为「装备伤害上限突破」的参考实现，但**不能作为角色破功值突破石的对照**。

---

## 5. 总表：任务逐条完成度

| 任务条 | 完成情况 | 核心证据 |
|---|---|---|
| 1 全库 grep + 文件行号 | ✅ | §1.2 全库 952 文件字节级扫描（含 GBK 字节），命中清单逐项列出 |
| 2 魔女森林 handler 字段提取 | ✅（对象不存在） | §2：0 命中，无 handler 可提取 |
| 3 突破石 handler 规则 | ✅ | §3.1/§3.2：WZ `info/success`、`info/incALB`、账号 `502739/point`、上限配置，逐行证据 |
| 4 s9 逐条差异 + opcode 核实 | ✅ | §4.2 15 行差异表；§4.3 明确回答 opcode 不一致且无原生可对照 |
| 5 「197 无原生魔女森林」结论 + 机制区分 | ✅ | §1.2/§2 0 命中证据；§3.3 197 装备突破 vs 192 角色破功值对照表 |

---

## 6. 证据边界声明

- 本报告全部结论来自**静态源码/字节级扫描**与仓库内既有的 WZ/IDA 调研笔记（`notes/wz-deps.md`、`notes/ida-192.md`、`notes/wz-hidden-features.md`）。
- **未做真机发包、抓包、点测**；未验证任何 opcode 在真实客户端上的效果。
- 197 源码中存在 30 个 GBK 编码文件导致 `ops_grep` 跳过，已用字节级扫描（UTF-8 + GBK 双编码模式）覆盖全部 952 文件，0 命中结论不受编码问题影响。
- 除本报告外，未修改任何源码、配置或 WZ 文件。
