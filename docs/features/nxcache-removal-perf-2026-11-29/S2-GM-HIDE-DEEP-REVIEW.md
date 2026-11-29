# S2 深度检查报告：GM 换频道自动隐身（重点核对 Angel / 参考端）

> 日期：2026-11-29 22:05　状态：**报告阶段，未动服务端**。用户要求 S2 深入检查代码实现逻辑、重点是 Angel，先出报告。
> 性质：`[源码]` 行号级取证 + `[实测]` 本轮 trace；真机验证项如实标注未做。

---

## 0. 结论先行

1. **Angel 是 IDA 逆向证据（`E:\MXD\反编译IDA\v83\Angel.i64`），不是可编译源码**。本地无 Angel 源码目录，只有 `tools/ida_angel_*.py` 脚本 + `docs/features/*angel*` 证据文档。Angel 对本次 GM 换频道隐身**无直接参考**（隐身是服务端账号体系行为，Angel 是客户端 v83 单体）。
2. **根治点在服务端 s9，不在客户端**：`hidden` 是纯内存字段、不存 DB，换频道重建 Character 后丢失，触发 `use_auto_hide_gm` 自动重新隐身。
3. **S2 可行，但必须先解决"换频道 vs 首次登录无法区分"**——现有 session transition 状态只存 charId、不含 hidden，且 `hidden` 不入 DB。本报告给出 3 个精确改法并推荐其一。
4. **顺带纠正一条过期记忆**：本次核对确认服务端 `addCharStats` 现行 exp 是 `writeLong` 8B（PacketCreator.java:212）、客户端 `parse_stats` 是 `read_long()`（LoginParser.cpp:217），**两边一致**；记忆里"s9 exp 必须 4B"是旧口径（服务端为 999 级已改为 8B），不能再拿它当判断依据。

---

## 1. Angel 证据核对（用户重点）

### 1.1 Angel 是什么
- Angel 证据 = GMS 083 客户端 IDA 逆向：基准 `E:\MXD\反编译IDA\v83\Angel.i64`，IDA MCP 13339，imagebase 0x400000（`docs/features/mob-lifecycle-angel-review-2026-11/README.md` 头部）。
- 本地相关：`tools/ida_angel_*.py`（数十个反编译/交叉核对脚本）、`docs/features/angel-*/`、`docs/features/*angel-calibration-*`。源码里 Angel 注释 127 个文件。

### 1.2 Angel 对本次问题的参考价值
- **GM 隐身**：Angel 是单机/客户端 v83，无 s9 账号-GM-buff-storage 体系；`use_auto_hide_gm` 是 BeiDou s9 服务端 `GameConfig` 配置（V1.7.0 migration:253）。Angel 侧无可对照的"换频道自动隐身"逻辑。**结论：该问题 Angel 不覆盖，只能查 s9 服务端。**
- **切图怪物残留**（上一问题的②）：Angel 有明确对照价值——`CMobPool::OnMobLeaveField @0x67961d` 收 `Decode4(oid)+Decode1(flag)`，公共尾部 `CWvsContext::OnMobDead + sub_679A04 + ZMap::RemoveKey(oid)` **立即从池删除**（同文档 §1.1）。即 Angel 用"服务端下发离场包 → 确定性删池"，不是本地用 foothold 猜。这印证了本端"fh 启发式判残留"是偏离原生的脆弱做法。
- 口径沿用 `angel-flow-audit`："**s9 联机协议优先；Angel 只作逻辑/语义对照；校准 ≠ 改回原生**"。

---

## 2. 根因链（逐环行号级，服务端 s9）

1. GM 隐身 = SuperGM.HIDE 技能 9101004（[SuperGM.java:32](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/constants/skills/SuperGM.java#L32)）。
2. `!hide`/`!unhide` 命令都 `applyTo(9101004)`（[HideCommand.java:40](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/client/command/commands/gm2/HideCommand.java#L40)、[UnHideCommand.java:40](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/client/command/commands/gm2/UnHideCommand.java#L40)）。
3. 技能 applyTo 对 HIDE 是 `applyto.toggleHide(false)`（[StatEffect.java:927-929](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/server/StatEffect.java#L927-L929)）→ `hide(!hidden, false)`（[Character.java:1049-1051](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/client/Character.java#L1049-L1051)），维护 `this.hidden` 并下发 `getGMEffect(0x10, mode)`（[Character.java:1014-1043](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/client/Character.java#L1014-L1043)）。`!unhide` 当下把 `hidden=false`、下发 mode 0（:1016-1018）——**当下有效**。
4. **`hidden` 是纯内存字段**（[Character.java:307](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/client/Character.java#L307) `private boolean hidden;`），**无 DB 列、changeChannel 不保存**（全文 grep：只有 1017/1032/1050 写读，saveCharToDB 无关）。
5. **换频道**：`Client.changeChannel`（[Client.java:1500-1554](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/client/Client.java#L1500-L1554)）`saveCharToDB()` 后 `setSessionTransitionState()`（:1548，只 `client.setCharacterOnSessionTransitionState(this.getId())`，[Character.java:786-788](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/client/Character.java#L786-L788)，**只存 charId**）；buff 存 `PlayerBuffStorage`（:1526），但 GM HIDE 因 `toggleHide` 后直接 return（StatEffect:929）**不产生常规 DARKSIGHT buff 入 storage**。
6. 新频道 `PlayerLoggedinHandler` 重建 Character，`hidden` 默认 false → [:306-309](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/net/server/channel/handlers/PlayerLoggedinHandler.java#L306-L309) `isGM() && use_auto_hide_gm(true)` → `toggleHide(true)` **无条件自动隐身**。
7. 进图 `MapleMap` 按 `chr.isHidden()` 下发 GM effect mode 1（[MapleMap.java:2563-2565](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/server/maps/MapleMap.java#L2563-L2565)）→ 客户端 `AdminResultHandler` `set_hidden(true)`（[WaveAShellHandlers.cpp:859-873](../../Net/Handlers/WaveAShellHandlers.cpp#L859-L873)）→ 又隐身。

**一句话根因**：`!unhide` 的"我主动取消隐身"这个意图，既没存 DB、也没随 session transition 传递；换频道重建角色后 `hidden=false`，被 `use_auto_hide_gm=true` 当作"还没隐身"重新开启。

---

## 3. 为什么无法简单区分"首次登录"与"换频道重连"

- `PlayerLoggedinHandler` 是首次登录和换频道重连**共用**的入口。两者都必经 loginState == `LOGIN_SERVER_TRANSITION`（[:200](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/net/server/channel/handlers/PlayerLoggedinHandler.java#L200) 校验），到 handler 内都已 `LOGIN_LOGGEDIN`（:212）。
- `setSessionTransitionState` 只带 charId（用于 `validateCharacteridInTransition` 的 IP 校验，[Server.java:1548-1562](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/server/Server.java#L1548-L1562)），**不携带 hidden 意图**。
- GM HIDE 不入 buff storage，无法从恢复的 buff 反推"玩家之前是隐身还是主动 unhide"。

---

## 4. S2 三个改法（按推荐度排序）

### S2-A（推荐）：把"GM 隐身意图"随 session transition 传递
- 加字段：`Client.characterOnSessionTransitionState` 从 `int charId` 扩展为携带 `boolean hidden`（或单独 `Client.gmHiddenOnTransition`）。
- `Client.changeChannel`（:1548 `setSessionTransitionState()` 之前）把当前 `player.isHidden()` 记录进去。
- `PlayerLoggedinHandler` 读回：若属于 transition 且记录了 hidden 意图，则按记录的意图 `hide(intent, true)` 恢复，**跳过 :306-309 的 auto_hide 覆盖**；仅首次登录（无 transition 记录）才按 `use_auto_hide_gm` 自动隐身。
- 优点：精确保留玩家主动 unhide/hide 的选择；首次登录仍自动隐身；不动 DB。
- 风险：改 Client + Character + PlayerLoggedinHandler 三处，需重编译重启；transition 记录要在读后清理（仿 `transitioningChars.remove`）。

### S2-B（中等）：DB 增加 hidden 列
- characters 表加 `gm_hidden` 列，saveCharToDB 写入、登录读取并恢复 hidden。
- 优点：跨频道/跨会话都保留，语义最完整。
- 风险：改 DB schema（migration）+ 实体 + SQL，改动面最大；且要处理历史数据默认值。

### S2-C（最小）：换频道重连不自动隐身
- `PlayerLoggedinHandler:306-309` 改为仅"首次登录"生效：判断是否 transition（有 `characterOnSessionTransitionState` 记录即为换频道），transition 时不执行 auto_hide。
- 效果：换频道后保持服务端默认 `hidden=false`（即显示角色），等于变相"换频道自动 unhide"。
- 优点：改动最小（一个 handler）。
- 风险：如果玩家换频道前是**主动 hide** 的，换频道后会变可见——但服务端其他玩家视图/仇恨也随之改变，符合"未隐身"状态，不算错；只是不保留 hide 意图。

**推荐 S2-A**：唯一能精确保留"玩家主动选择"的方案，且不动 DB schema。若追求最小改动、能接受"换频道后统一可见"，选 S2-C。

---

## 5. 反作弊与协议边界
- 本次改动仅在服务端 GM 隐身状态管理（账号/GM 表现层），**不涉及伤害/掉落/exp/任何客户端可篡改字段**，无反作弊降级。
- 客户端 `AdminResultHandler` 保持被动显示服务端下发 mode，不改。

---

## 6. 附带核实：exp 宽度记忆已过期（重要）
- 记忆（2026-11-05）："s9 addCharStats exp=4B，parse_stats 必须 read_int + skip4"。
- **当前源码实测**：服务端 `writeLong(exp)` 8B（[PacketCreator.java:212](../../../../BeiDou-Server_s9/gms-server/src/main/java/org/gms/util/PacketCreator.java#L212)，注释"999 级累积经验远超 int32，必须 8 字节"），客户端 `read_long()`（[LoginParser.cpp:217](../../Net/Handlers/Helpers/LoginParser.cpp#L217)），后接 `skip(4) gacha + read_int mapid + read_byte portal + skip(4) tail`（:218-228）——**两边一致，mapid 解析正确**。
- 结论：服务端后续为 999 级把 exp 改成 8B，客户端同步跟上；旧 4B 记忆作废。本次换线 mapid 错乱与 exp 宽度无关，是 `fieldstats.mapid` 没写回 player.stats（已在上一轮修复）。

---

## 7. 真机验证边界（本轮未做）
- 本报告为源码/IDA/文档取证；**未改服务端、未重启服务端、未真机验证**。
- 上一轮 `!unhide` 当下有效、换频道复现自动隐身，是用户真机反馈（`setfield_trace.log` 无 GM hide 字段，隐身来自用户观察）。
- S2 实施后需真机：GM `!unhide` → 换频道 → 观察是否仍可见；首次登录 GM → 是否按配置自动隐身。

---

## 8. 实施记录（2026-11-29 22:15，用户拍板"首次登录生效，登录后按命令" + 授权改服务端/部署）

### 用户语义澄清
- **"首次登录生效，登录后按命令"**：首次登录按 `use_auto_hide_gm` 自动隐身；一旦进游戏，隐身由 `!hide`/`!unhide` 决定，换频道/跨服保留玩家主动选择。这对应"保留玩家意图"（报告 S2-A 语义），不是 S2-C（换频道统一可见）。
- 用户"主要是 Angel"是要求**检查功能是否对照原生、有无改错**，不是研究 Angel 的 GM 隐身。检查结论见 §9。

### 已实施（S2-A：hidden 意图随 session transition 传递）
- `Server.java`：新增 `ConcurrentHashMap<Integer,Boolean> gmHiddenOnTransition` + `setGmHiddenOnTransition(int,boolean)` / `consumeGmHiddenOnTransition(int)`（按 cid 存/一次性消费）。
- `Character.java:786-788` `setSessionTransitionState()`：存入当前 `hidden` 意图。
- `PlayerLoggedinHandler.java:302-329`：先 `consumeGmHiddenOnTransition(player.getId())`；有记录（换频道/跨服重连）→ 按记录恢复 hidden（命令决定），跳过 auto_hide；无记录（首次登录）→ 沿用 `use_auto_hide_gm` 配置。
- 无 DB schema 改动、无反作弊降级。

### 构建与部署（实测）
- 服务端：`mvn -o -q compile -DskipTests` EXIT=0，三个 class 22:13 更新。
- 重启：杀旧 PID 278376 → `_restart_qa.bat` 启新 PID 90120，"北斗 启动完成 11.249s"，端口 8484/7575/7576/7577 均 LISTENING（PID 90120）。
- 客户端：杀占用 exe 的真实客户端 PID 181624 → 部署 `clear_spawns` 修复版，live exe SHA 实时核对 = `ffb68ea160312f6fd688c3bc10b177ae`（一致）。备份链：`MapleStory.exe.bak-20261129-mapidfix`。

### 真机复验清单（待用户，本轮未做真机）
1. 首次登录 GM → 应按 `use_auto_hide_gm=true` 自动隐身。
2. `!unhide` → 可见；换频道 → **仍可见**（本次修复核心）。
3. `!hide` → 隐身；换频道 → **仍隐身**。
4. 野外→城镇换图：怪物不再被带进城镇（`clear_spawns` 二次清场）。
5. 配置 `perf_log:true` 采集期保持；验证通过后改回 false。

## 9. 功能对照原生正确性检查（用户"主要是 Angel"要求）
- **Angel 定位**：IDA 逆向证据（`Angel.i64` + `tools/ida_angel_*.py` + `docs/features/*angel*`），非源码；对 s9 GM 隐身无直接对照（服务端账号体系）。对怪物残留有对照价值：Angel `CMobPool::OnMobLeaveField` 用 `ZMap::RemoveKey(oid)` 确定性删池，反证本端 fh 启发式偏离原生——这也是本次 `clear_spawns` 时序清场（回归确定性）的依据。
- **三处客户端改动正确性复核**：
  1. `set_field` mapid 写回：与 MinMS `CharStats::apply(StatsEntry)`（含 mapid/portal）语义一致（MinMS CharStats.cpp:282-295、set_field:270），修复前本端手动字段表漏了 mapid/portal——**改对了**。
  2. `clear_spawns` 二次清场：服务端 `changeMapInternal` 先 `sendPacket(warpPacket)`（Character.java:1868 SET_FIELD）后 `map.addPlayer`（:1873 spawn 当前图怪），网络序保证新图怪在 clear 之后到 → 一刀切不误杀；MinMS 用 `drain_spawns` 门控"新图 foothold 存在后实例化"（MapMobs.cpp:216-229），与"load 后清场"同属确定性语义——**改对了，但实现路径与本端既有架构一致**。
  3. 查询兜底 `entity::node`：仅展示层（名字/立绘），未碰协议/发包，反作弊链路不变——**无功能风险**。
- **诚实边界**：以上"改对了"是源码对照 + 发包时序证据，真机复验（§8）尚未做，不声称已实机验收。
