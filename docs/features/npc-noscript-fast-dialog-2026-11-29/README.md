# 无脚本 NPC 快速打开对话（2026-11-29）

> 范围：服务端 `E:\project\BeiDou-Server_s9`（gms-server）。纯源码只读取证 + 编译检查，
> **未改运行中的服务端、未重启、未真机抓包**。用户明确选择"只改源码+文档，自己编译重启"。

## 一、真因（源码级，逐条行号）

用户现象：双击无服务端脚本的 NPC，约 2 秒多才看到对话框（或打不开）。

| # | 事实 | 文件:行号 |
|---|---|---|
| 1 | **无脚本 NPC 根本不发对话框**：`!hasNpcScript && !hasShop` 只 `log.warn + enableActions()`，不开对话。 | `NPCTalkHandler.java:96-101` |
| 2 | 默认对话能力 `sendDefault()` 存在，但只被 4 个有脚本 NPC 调用，**从不在无脚本 miss 路径调用**。 | `NPCConversationManager.java:175-177`、`LifeFactory.java:608-610` |
| 3 | 双重 500ms 冷却门：`block_npc_race_condition` 默认 500ms + `canClickNPC()` 也 500ms。 | `NPCTalkHandler.java:54`、`Client.java:1564-1569`、`V1.7.0__create_game_config.sql:116` |
| 4 | **777ms 量化时钟**：两门读 `Server.getCurrentTime()` = 每 tick +777ms 的缓存时钟 → 名义 500ms 实际拖到最多 ~1.28s；两门叠加 ≈2s，吻合体感。 | `Server.java:199-205`、`AbstractPacketHandler.java:33-35` |
| 5 | 时钟基准混用：`npcCd` 由 `dispose()` 用 `System.currentTimeMillis()` 写，却用量化时钟比较。 | `NPCScriptManager.java:250`、`NPCTalkHandler.java:54` |
| 6 | 排除项：无脚本只做 2 次 `Files.exists` 后 return null，不建 GraalJS 引擎、不扫描目录；`ScriptEngineManager` SPI 只构造时一次；客户端 null 结果被缓存。 | `AbstractScriptManager.java:48-50,63-68,91-99` |
| 7 | 客户端无延迟源：发包单包、无 sleep/timer，UI 创建同步。 | `NpcInteractionPackets.h:67-74`、`NpcInteractionHandlers.cpp:382-408` |

## 二、改动（4 处，一次性）

1. **`Client.java:1560-1574`**：`canRequestCharlist/canClickNPC/setClickedNPC` 从 `Server.getCurrentTime()`（777ms 量化）
   改 `System.currentTimeMillis()`（wall clock），与 `npcCd` 的写入基准一致，消除量化延迟。
2. **`NPCScriptManager.java`（类尾新增 `sendDefaultTalk`）**：不建引擎、不做文件 IO，
   `new NPCConversationManager` + `cms.put` + `setClickedNPC` + 写 `npcCd` + `cm.sendDefault()`，
   用内存 WZ 字符串立即发默认对话。注册 cms 保证客户端回复能正常路由/dispose。
3. **`NPCTalkHandler.java:97-101`**：无脚本非商店 NPC 从"静默 enableActions"改为调用 `sendDefaultTalk()`。
4. **`NPCScriptManager.action()`（`iv==null` 分支）**：默认对话无脚本引擎，客户端回复走 `action()`；
   旧代码 `iv==null` 时空操作 → CM 残留 → `handler:72 c.getCM()!=null` 挡掉后续所有对话。
   改为 `getCM(c)!=null` 时 `dispose(c, true)` 收口。

### 关于第 3 项（用户原清单"修双击第二包 return false"）的判定修正
经全链路复核**不改 `start()` 冷却失败分支的 `return true`**：
- 对话已开时 `handler:72 c.getCM()!=null` 已提前吞掉第二包，`canClickNPC` 失败路径仅异常场景触发；
- 若改成 `return false`，handler 会把"冷却拒绝"误判为"无脚本"，对有脚本 NPC 误发默认对话（回归）。
- 双击体感延迟已由第 1 项（500ms 真实时钟）根治，无需动 return 值。此项如实标注为"分析后不改"。

## 三、验证状态
- ✅ 服务端 `mvn -o compile -DskipTests` 通过（EXITCODE=0，mybatis flex processor 正常）。
- ❌ 未打包、未重启服务端、未真机抓包/点击验证 —— 按用户选择，由用户自行编译重启后验收。
- live 状态：改动只在源码，运行中的服务端未受影响。

## 四、部署（用户自行）
1. `cd E:\project\BeiDou-Server_s9\gms-server && mvn -o clean package -DskipTests`（或按项目既有脚本）。
2. 备份当前运行 jar / 关闭服务端 → 替换 `target/BeiDou.jar`（或部署产物）→ 重启。
3. 验收：双击无脚本 NPC 应立即弹默认对话；连续双击不再有 ~2s 延迟；默认对话点按钮可正常关闭，
   且关闭后能立即打开下一个 NPC 对话（验证 CM 收口）。

## 五、关联
- 客户端侧 2026-11-23 修复：`docs/features/npc-talk-delay-fix-2026-11-23/README.md`（去 NPC_ACTION 伴随包等）。
- IDA 095 `CUserLocal::TalkToNpc`/script message 语义仅作旁证，opcode 以 s9 为准。
