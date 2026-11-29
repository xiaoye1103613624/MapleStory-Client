# 高版本「伤害突破上限 / 破功值 / 武器突破上限」对照分析（197 服务端 + 192 客户端 + 当前 083）

> 日期：2026-11-25。性质：**只读解析报告**，未改任何业务代码、未连数据库、未启动服务。
> 用户问题：高版本伤害突破上限是什么逻辑？武器上的「突破上限」属性如何参与？对照 197 服务端与 192 客户端，当前 083 版本应如何调整？
> 证据来源：v197 源码 `E:/download/冒险岛TMS280/197/2026-05-16服务端带源码/server197/src`（`ServerConstants.java:38 MapleVersion=197`）；
> s9 服务端 `E:/project/BeiDou-Server_s9`；当前客户端 `E:/project/MapleStory-Client`；`damage-calc-cap-parity-2026-11` 既有取证。
> **边界**：截图来自高版本参考端，只用于语义理解，**不作为当前端验收证据**。192 客户端 MapleStory.exe 加壳，静态 IDB 无游戏主体代码（见 `ui006-cn-port-2026-11/notes/ida-192.md`），192 客户端逻辑以仓库内已移植实现 + s9 协议为准。

---

## 0. 一句话结论

**197 的「突破上限」是「武器上的数值属性」，不是开关**：单段伤害上限 = `max(WZ武器基础值 info/limitBreak + 武器突破卷累计 Equip.limitBreak + 极限突破石一次性加成 Equip.addLimitPoint 的武器汇总值, 技能专属上限) + incMaxDamage`；普通攻击基线封顶 2×10^11。伤害校验在服务端 `DamageParse` 做「超过即封号」；**197 根本不把上限作为 0x3730 下发给客户端**（那是 BeiDou 自研的那套）。

**192/BeiDou 系是另一套简化实现**：上限是**角色级「破功值 limitBreak」**（创角默认 199999、上限 2.1e9），服务端 `0x3730` 下发一个 long 给客户端，客户端把伤害 clamp 到 `min(配置 cap, 破功值, 2^53)`。**武器「突破上限」属性在这套里不参与**。

**当前 083 端现状**：已经实现了 BeiDou/192 的「破功值 → 全局 clamp」链路（`Damage.h:56-66`、`Mob.cpp:1179-1184`、`CommonHandlers.cpp:58-78`），但**没有武器级突破属性**；`equip` 包尾也没有 `limitBreak` 字段（`ItemParser.cpp:119-173` 只有 p1..3/bp1..3/spark/soul/star/bp3/potState/addState）。

---

## 1. 197 服务端：高版本伤害突破上限的确切逻辑

### 1.1 版本与常量
- `constants/ServerConstants.java:38` `MapleVersion = 197`；`:41-42` `maxLimitbreakVersion=2`、`maxLimitbreak=2000000000`（**展示/账号上限**）。
- `client/PlayerSkillHandler.java:4010` `final long maxDamage = 200000000000L;`（**实际普通攻击单段封顶基线 2e11**）。
- `configs/ServerConfig.java:205-206` `channel.player.limitbreak` 默认 5,000,000（**单件装备突破点数服级上限**）。

### 1.2 武器突破属性 = Equip 上的 long 数值字段
`client/inventory/Equip.java:68-71`：
```java
private long limitBreak;        // 突破攻击上限卷累计
private String addLimitInfo;    // "<点数>:2"
private long addLimitPoint;     // 极限突破石一次性加成
private int addLimitNum;        // 0/1 防重复标记
```
DB 持久化在 `ItemLoader.java:111,113,404,406,537,539,785,787`（列名同名）。
**不是位标记 / flag / enum**，是实打实的加法数值。

### 1.3 单段伤害上限公式（核心）
`client/PlayerStats.java:8093-8110`：
```java
public long getLimitBreak(final MapleCharacter chra) {
    long limitBreak = 999999L;
    final Equip weapon = equipped.getItem((short)(-11));   // 主武器
    if (weapon != null) {
        final long deflimitBreak = ii.getLimitBreak(weapon.getItemId()); // WZ info/limitBreak，默认 999999
        limitBreak = deflimitBreak + weapon.getLimitBreak() + weapon.getAddLimitPoint();
        final Equip subweapon = equipped.getItem((short)(-10));          // 副手
        if (subweapon != null && ItemConstants.isWeapon(subweapon.getItemId())) {
            final long subWeaponLB = ii.getLimitBreak(subweapon.id) + subweapon.getLimitBreak() + subweapon.getAddLimitPoint();
            if (subWeaponLB > limitBreak) limitBreak = subWeaponLB;      // 主副手取大
        }
    }
    return limitBreak;
}
```
WZ 字段来源 `server/MapleItemInformationProvider.java:3747-3748`：`getItemProperty(itemId, "info/limitBreak", 999999L)`；白名单 `constants/GameConstants.java:3142` 含 `"limitBreak"`。

`client/PlayerSkillHandler.java:4009-4068`：
```java
final long maxDamage = 200000000000L;
final long limitBreak = player.getStat().getLimitBreak(player);
if (skillId == 0) return Math.max(limitBreak, maxDamage);           // 普攻
...
return Math.max(limitBreak, skillMaxDamage) + incMaxDamage;        // 技能
```
技能专属上限例外：`:4037` 99999999L、`:4045` 2e9、`:4064` 2e15；`:4025` 2e9。

### 1.4 服务端在哪里落地这个上限
- **伤害校验（异常封号）**：`handling/channel/handler/DamageParse.java:157` 取 `maxDamagePerHit`；`:183` `Math.min(eachd, maxDamagePerHit)`；`:185-188` `eachd > maxDamagePerHit` → `AutobanManager.autoban`。多处同类调用 `:447/:664/:861`、`SummonHandler.java:318`。
- **DOT 伤害 clamp**：`server/life/MapleMonster.java:1935-1938` `if (toDamage > limitBreak) toDamage = limitBreak;`
- **PVP**：`server/maps/pvp/MaplePvp.java:106` `MAX_PVP_DAMAGE = (int)(getLimitBreak()/100.0)`。
- **关键点**：197 **服务端自己做 clamp/校验**，不依赖客户端自报后信任；这与 s9「采信客户端上报伤害、只做上限校验」不同。

### 1.5 突破石 / 突破卷如何写入武器突破值
- 分派 `MapleItemInformationProvider.java:1724-1728`：`isLimitBreakScroll(26140xx)` → `scrollAddLimitBreak`（2614082 极限突破石）或 `scrollLimitBreak`（普通突破卷）。
- 突破攻击上限卷 `:2493-2577`：成功累计 `getScrollLimitBreak`(WZ `info/incALB`, `:3774-3778`)，`:2565` 超 `CHANNEL_PLAYER_LIMITBREAK` 拒绝，`:2569` 仅武器可用，`:2573` `equip.setLimitBreak(...)`。
- 极限突破石 2614082 `:2579-2620`：消耗账号突破能量（账号信息 key 502739 的 `point`），`:2614-2616` 写 `addLimitInfo/addLimitPoint/addLimitNum`，每角色一次。
- 突破能量（俗称破功值）来源：`handling/channel/handler/PlayerHandler.java:4585-4606` case 40 消耗道具 4036845 每个 +100000 能量；脚本 `特殊/limitbreak_2_0.js:24,36-39` 用能量换 2614082。

### 1.6 197 的发包（与 192/BeiDou 完全不同）
- 登录同步上限：`handling/channel/handler/InterServerHandler.java:519` `player.send(MaplePacketCreator.loadLimitbreakInfo(2000000000, 2))`。
  `tools/MaplePacketCreator.java:6680-6699`：opcode `LOAD_GAME_INFO(493)` → 固定 4B `3F 7D 24 B3` → `writeShort(22)` → `loadDateInfo`：writeInt(501977)/writeInt(502739)/writeInt(maxLimitbreak)/writeInt(maxNum)/两个 reversed long（时间）。
- 装备同步：`tools/packet/PacketHelper.java:933-936` 在 addItemInfo 里 `writeLong(equip.limitBreak) + writeMapleAsciiString(addLimitInfo) + writeLong(addLimitPoint) + writeInt(addLimitNum)`。
- 突破结果特效：`tools/packet/InventoryPacket.java:957-969`，opcode `LIMITBREAK_EFFECT(834)`：`int chrId, byte success, int itemId, int slot, int pos, int chance*10, long TotalLimitBreak, long LimitBreak, Item`。
- 能量响应：`MaplePacketCreator.java:6765-6772` `useLimitbreakRespond(String,long)`（LOAD_GAME_INFO 子命令 25）。
- **197 没有 `0x3730` / `0x371B` / `0x371C`**（搜索全部 952 java 未命中）；这些是 BeiDou 自研协议。

---

## 2. 192 / BeiDou 系：角色级「破功值」逻辑（当前端正在用的这套）

### 2.1 服务端（s9，运行端）
- `org/gms/client/Character.java:275-283`：`DEFAULT_LIMIT_BREAK=199999L`、`MAX_LIMIT_BREAK=2_100_000_000L`、`private long limitBreak`；`:2808-2810` `getDamage()` 是 `limitBreak` 的脚本别名。
- `:2797-2805` `setLimitBreak` clamp 到 [0, 2.1e9] 并 `syncLimitBreak()`；`:2822-2826` `sendPacket(PacketCreator.limitBreakSync(limitBreak))`。
- DB：`dao/entity/CharactersDO.java:208-210`；装载 `Character.java:6989-6992`（空值回退 199999）。
- 下发时机：`net/server/channel/handlers/PlayerLoggedinHandler.java:271-274`（登录）；`setLimitBreak` 调用后即时（突破石成功）。**换装 / 升级未下发**（搜索确认）。
- opcode / 负载：`net/opcodes/SendOpcode.java:363` `LIMIT_BREAK_SYNC(0x3730)`；`util/PacketCreator.java:4465-4469` `writeLong(limitBreak)` **仅 1 个 long**。
- 突破石协议（s9 独有）：`RecvOpcode.java:222` `BREAKTHROUGH_STONE_ACTION(0x371B)`、`SendOpcode.java:391` `BREAKTHROUGH_STONE_SNAPSHOT(0x371C)`；
  `net/server/handlers/BreakthroughStoneHandler.java:27-60`（DB 档位 `xy_breakthrough_tier`，`WitchConfigManager.find`，成功 `gainLimitBreak(delta)`）；
  `PacketCreator.java:450-470` 状态/结果包（状态=byte0+long lb+int count；结果=byte1+byte success+long before+long after+int itemId+int remaining）。
- 伤害 cap：`org/gms/config/DamageLinesConfig.java:24-63` `EXACT_INT_CAP=2^53`、`clampDamage`，**与 limitBreak 无关**；反外挂 `AbstractDealDamageHandler.java:1044-1104` 也不引用 limitBreak。

### 2.2 客户端（当前 083 已移植的 192 逻辑）
- 收包：`Net/Handlers/CommonHandlers.cpp:58-78` `int64_t lb = recv.read_long()` → `Window::set_limit_break(lb)` + `damage::set_server_limit_break(lb)`。
- clamp：`Gameplay/Combat/Damage.h:42-66` `server_limit_break()` 静态实例、`effective_cap(configured)=min(config cap, 破功值, 2^53)`（破功值<=0 忽略）；`:69-83` `clamp_damage`。
- 落地：`Gameplay/MapleMap/Mob.cpp:1179-1184` 唯一 clamp 点 → `DamageLine`。
- 配置：`Configuration.h:1141-1148` `damage.cap` 默认 `9007199254740992`（2^53）；`Configuration.cpp:949-960` 用 stoull 解析、封顶 2^53。
- 192 突破石窗（已移植）：`IO/UITypes/UIBreakthroughStone.cpp:33` 资源 `UIWindowCN.img/CN_Limitbreakthrough`；`:156-175` `apply_state/apply_result` 显示「当前破功值」；`Net/Handlers/WaveAShellHandlers.cpp:5185-5218` 0x371C 状态/结果解析；`Net/Packets/WitchForestPackets.h:35-54` 0x371B 出站。
- **当前端无武器突破字段**：`Net/Handlers/Helpers/ItemParser.cpp:119-173` 装备尾段只有 p1..p3/bp1..bp3/spark/soul/star/bp3/potState/addState，无 `limitBreak`。

### 2.3 192 原生客户端逻辑的可取证性
- `docs/features/ui006-cn-port-2026-11/notes/ida-192.md`：192 MapleStory.exe 加壳，IDB 仅 3 函数/10 字符串，目标字符串 `Limitbreakthrough / 突破 / limitbreak` 全部 0 命中；**静态二进制无法取证 192 原生逻辑**。因此本报告的「192 客户端逻辑」以仓库已移植实现 + s9 协议为准，并显式标注此局限。

---

## 3. 两套体系的本质差异（核心答案）

| 维度 | 197（TMS280 原生） | 192 / BeiDou（s9） | 当前 083 客户端 |
|---|---|---|---|
| 上限载体 | **武器/装备数值属性**（WZ info/limitBreak + Equip.limitBreak + addLimitPoint） | **角色字段** `Character.limitBreak` | 角色破功值（0x3730 下发）+ 配置 cap |
| 默认值 | WZ 默认 999999；普攻基线 2e11 | 199999，上限 2.1e9 | 配置 cap 默认 2^53 |
| 谁 clamp | **服务端** `DamageParse` 超过即封号 + DOT clamp | **客户端** `effective_cap`；服务端只做宽松反外挂 | 客户端 `Mob::next_damage` |
| 突破道具 | 突破攻击上限卷 26140xx（写 Equip.limitBreak）；极限突破石 2614082（写 addLimitPoint）；账号突破能量 502739 | 突破石（s9 DB 档位 `xy_breakthrough_tier`）提升角色破功值 | 已移植 s9 突破石窗；无武器突破卷 |
| 同步协议 | `LOAD_GAME_INFO` 子命令 22（上限 2e9）、`LIMITBREAK_EFFECT(834)`、装备包尾 4 字段 | `LIMIT_BREAK_SYNC 0x3730`（1 long）、`0x371C` 快照 | 已接 0x3730 / 0x371C |
| 武器突破属性参与伤害 | **直接加数**（每 +1 上限 +1） | **不参与**（无该字段） | **不参与**（无该字段） |

**关键认知**：用户截图里的「突破上限武器」「可突破次数 0」「突破之影套装」是 197/TMS 体系的装备属性；它和 BeiDou 的「破功值」虽然中文都带「突破」，但**是两套不同的数值体系**。197 的上限来自身上武器，192/s9 的上限来自角色字段。

---

## 4. 当前 083 版本应如何调整（建议方向，待用户拍板后进入 Plan）

> 本节是分析建议，不是已实施。按 skill 门禁，涉及协议 opcode / 存档结构 / 全局数值，须用户抉择后再实现。

### 4.1 必须澄清的语义分叉（交用户拍板）
当前的真实运行端是 s9（v83 协议）+ 083 客户端，但用户在做 197 全系统移植。**「伤害突破上限」要对齐哪一套？**

- **方案 A（沿用 s9/192 简化体系，最小改动）**：保持角色破功值 0x3730 全局 clamp。但要注意一个重要事实：s9 登录即下发 `limitBreak`（DB 默认 199999），当前端 `effective_cap` 会取 `min(配置 cap 2^53, 破功值 199999)` → **实际单段伤害被压到 199999**。若用户期望的是「高版本爽游大数字」，这恰恰是当前 bug 级现状；要么把角色破功值初始/上限抬到 2^53 量级，要么在 `effective_cap` 里对低于某阈值的破功值做语义重定义。需用户明确目标数值。
- **方案 B（移植 197 武器级突破体系，完整但大）**：s9 新增 Equip.limitBreak/addLimitPoint 字段 + DB 迁移 + 装备包尾字段 + 客户端 ItemParser/Equip/Tooltip 显示「突破上限武器 / 可突破次数」+ 服务端按 `max(武器上限, 技能上限)` 做 clamp/校验。工作量涉及三端同步 + DB DDL（须用户单独授权）+ 新 opcode 段，属于 `server197-full-port` 的 A 梯队扩展。
- **方案 C（混合，推荐先做）**：短期按方案 A 修正「破功值压顶」问题（让上限符合当前玩法预期）；中期把 197 的武器突破值作为**显示 + 上限加数**追加到装备包尾（与 6 槽 potState/addState 同样的「追加不平移」策略），服务端 `Character.getLimitBreak()` 汇总武器值后通过 0x3730 下发——这样不动 197 那套 `LOAD_GAME_INFO/DamageParse` 封号逻辑，也能让武器突破属性真正影响上限。

### 4.2 无论哪个方案都要修的现状缺口
1. **0x3730 语义冲突**：s9 默认 199999 会让当前端 clamp 到 199999（`Character.java:280,282` + `Damage.h:62-63` + `PlayerLoggedinHandler.java:274`）。需确认这是不是用户想要的；若不是，先调整默认/上限或 clamp 策略。
2. **武器突破属性零支持**：当前 `Equip.h/cpp`、`ItemParser.cpp:119-173`、`EquipTooltip` 无 `limitBreak` 字段，截图里的「突破上限武器」「可突破次数」在当前端无法显示也无数值来源。
3. **换装不刷新上限**：197 换装即变上限（`PlayerStats.getLimitBreak` 实时算），s9 只在登录/突破石成功时下发（`PlayerLoggedinHandler:274`、`setLimitBreak`）；若采纳方案 B/C，需在换装路径补 `syncLimitBreak()` 或把武器值纳入 0x3730 重算。
4. **192 原生二进制无法取证**：不要向用户承诺「已还原 192 客户端原生突破上限逻辑」；已移植的窗口/协议是 s9 自研实现，非 192 原生反编译结果。

### 4.3 验证门禁（若进入实现）
- 三端同版本构建：客户端 Rebuild 0 error；s9 `mvn package`；live exe/jar SHA 实时核对。
- opcode 门禁：新增/变更 opcode 跑 `tools/gen_opcode_matrix.py --check`。
- 若动装备包尾：`ItemParser.cpp` 按剩余字节门控读取（延续 `:149/:164/:169` 的 `length()` 门控风格），旧包不重组。
- 若动 DB：按 skill 门禁先取得用户 DDL 授权，仅 SELECT 只读可用。
- 真机联调：需用户启动 s9 + 客户端，抓包确认 0x3730 值与伤害 clamp 一致；**我不宣称已点测**。

---

## 5. 证据索引
- 197：`client/PlayerStats.java:8093-8110`、`client/PlayerSkillHandler.java:4009-4068`、`client/inventory/Equip.java:68-71`、`server/MapleItemInformationProvider.java:3747-3748,2493-2620`、`server/life/MapleMonster.java:1935-1938`、`handling/channel/handler/DamageParse.java:157,183-188`、`tools/MaplePacketCreator.java:6680-6699`、`tools/packet/InventoryPacket.java:957-969`、`constants/ServerConstants.java:38,41-42`。
- s9：`org/gms/client/Character.java:275-283,2797-2826,2808-2810,6989-6992`、`net/server/channel/handlers/PlayerLoggedinHandler.java:271-274`、`net/server/handlers/BreakthroughStoneHandler.java:27-60`、`util/PacketCreator.java:450-470,4465-4469`、`config/DamageLinesConfig.java:24-63`。
- 客户端：`Gameplay/Combat/Damage.h:35,42-83`、`Gameplay/MapleMap/Mob.cpp:1179-1184`、`Net/Handlers/CommonHandlers.cpp:58-78`、`Net/Handlers/WaveAShellHandlers.cpp:5185-5218`、`IO/UITypes/UIBreakthroughStone.cpp:33,156-175`、`Net/Handlers/Helpers/ItemParser.cpp:119-173`、`Configuration.h:1141-1148`。
- 既有文档：`docs/features/damage-calc-cap-parity-2026-11/README.md`、`docs/features/window-title-xiaoye/README.md`、`docs/features/ui006-cn-port-2026-11/notes/ida-192.md`、`docs/features/server197-full-port-2026-11/README.md`。
