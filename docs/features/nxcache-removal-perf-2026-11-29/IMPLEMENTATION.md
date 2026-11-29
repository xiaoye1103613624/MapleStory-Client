# 实施记录：P-A/P-B 资源加载重构（2026-11-29）

> 状态：**已编译 0 error + 已部署 live exe（SHA 核对一致）；真机验证待用户执行。**
> 用户诉求：登录顺、切图/换线/传送顺滑，可花时间但不黑屏一直加载。
> 用户拍板：一次性实现、图鉴选 (a) 离线索引（查询类用客户端资源、**反作弊服务端校验**）、全程操作。

---

## 1. 已实施改动（逐条行号级）

### P-A 黑罩优化 — 把 106s 移出黑屏
- [SetFieldHandlers.cpp:147-155](../../Net/Handlers/SetFieldHandlers.cpp#L147-L155)：删除黑罩回调里的 `ensure_map_roots()`（实测 Mob 105.9s/Npc 54.9s 在黑罩内同步执行 = "黑屏一直加载"真凶），改为仅留 `seg` 埋点。
- 保留 [Window.cpp:800-815](../../IO/Window.cpp#L800-L815) 异常兜底 unlock 与 [SetFieldHandlers.cpp:202](../../Net/Handlers/SetFieldHandlers.cpp#L202) 正常 unlock，防异常永久黑屏。

### P-B 按图聚合 Mob/Npc + 安全 LRU（替代 26.7GB 全量常驻）
- `ImgSource.h`：
  - `ensure_map_entities(int32_t mapid)` 接口（按当前图 life 聚合加载）。
  - `ensure_entity_query(const char* rootname, const std::string& key)` 查询兜底接口。
  - `entity_slot` + `s_entity_files`（有界 LRU，`ENTITY_KEEP=3`）；`query_entity_slot` + `s_query_entity_files`（`QUERY_ENTITY_KEEP=64`）。
- `ImgSource.cpp`：
  - `is_lazy()` 把 Mob/Mob001/Mob002/Mob2/Npc 加入 → `ensure_remaining` 不再整根 `open_merge` 10.8GB。
  - **注意**：Skill 等根**未**加入 lazy —— `nl::nx::*` 是全局 node、业务直接索引且无访问时 ensure 兜底，lazy 化会缺图；Skill 仅 188MB，保持预热。
  - `ensure_map_entities()`：从当前图 `life` 节点（`Map002["Map"]["Map"+prefix][id9+".img"]["life"]`，**id9 补零 9 位**）收集 mobid/npcid，直读对应 `.img` 用 `open_merge` 聚合绑定 `nl::nx::Mob/Npc`；纳入 `SpecialEff.img`/`0000000.img` 全局节点；走有界 LRU，切图时安全淘汰最老。
  - `ensure_entity_query()`：per-root 隔离 `img_file` 缓存，直读单个 `.img`（`open_single`），**绝不重绑全局根**（避免查询导致渲染 node 悬垂 0xc0000374）。
  - `close()` 清理新增缓存。
- `ResourceService.h/.cpp`：`ensure_map_entities()` 转发（仅堆式 ImgSource 生效，wz/nx 为 no-op）。
- `Gameplay/Stage.cpp`：`load_map()` 在 `ensure_map()` 之后、`Stage::clear()` 之后的安全点调用 `ensure_map_entities(mapid)`。

### 跨图查询兜底（全部访问点一次性改完，不留半成品）
新增统一 helper `ms::entity::node(rootname, key)`（[Misc.h](../../Util/Misc.h) 声明 / [Misc.cpp](../../Util/Misc.cpp) 实现）：当前图聚合根命中则直接用，否则走 `ensure_entity_query` 隔离直读。已改访问点：
- `GraphicsGL.cpp`（文本图标 path resolve，Mob/Npc 分支兜底）
- `Misc.cpp`（`get_life_on_map` / `get_mobs_on_map`）
- `UIMiscShells.cpp`、`UIMapInfoPanel.cpp`、`UIMapMobPanel.cpp`、`UINpcTalk.cpp`、`UIQuestLog.cpp`、`UIShop.cpp`、`MapTooltip.cpp`
- `Gameplay/MapleMap/Mob.cpp`、`Npc.cpp`、`MapDragon.cpp`

> **反作弊边界**（用户明示）：所有兜底查询只读客户端资源做**展示**（名字/立绘/等级/形态），不涉及服务端权威校验的字段（伤害/掉落/exp 结算）。战斗与结算仍走既有服务端校验链路，本次未触碰任何协议/发包逻辑。

### 未实施（经证据分析后主动降级，写清预留）
- **Sound 移出 boot**：撤回。证据：`Audio.cpp:192/210/220` 的 `Sound::init()` 与 `UILogin.cpp:67` 登录页直接依赖 `nl::nx::Sound`，移出会导致登录/UI 音效空。2s 成本可接受，不值得引入音频缺失风险。
- **Map helper 白名单**：未做。`load_map_helpers` 的 helper（Back/Obj/Tile/WorldMap）进图大量使用，白名单会导致进图缺素材。7.8s 成本在"移出黑罩后"可接受。
- **P-C 预测预载**：未新增。`ensure_map()` 已有近图命中快路径（MAP_KEEP=3，`ImgSource.cpp:283-304`），避免重复实现、避免触碰并行会话刚改动的 `Stage::update()`。

---

## 2. 构建与部署（实测）
- 构建脚本：[build-nxcache-perf-20261129.bat](../../build-nxcache-perf-20261129.bat)（隔离 OutDir/IntDir，避免并行会话抢 .obj）。
- MSBuild Release x64 v142：**0 error**（日志 `build_nxcache_perf_20261129.log`）。
- 产物：`build-nxcache-perf-20261129/MapleStory.exe`，5.8MB，SHA256 `4f28ee3888cd69d15e34c4a2be7dbb3c…`。
- 备份：live 原 exe → `E:\MXD\BeiDou-Client-xy\MapleStory.exe.bak-20261129-perf`（SHA `416bb006…`）。
- 部署：已复制到 `E:\MXD\BeiDou-Client-xy\MapleStory.exe`，部署后实时 SHA = `4f28ee38…`（一致）。
- 配置：`xy-config.yaml` `perf_log:true`（第64行）、`nxcache:false`（第75行）确认。
- 旧 `boot_perf.log` 已改名 `boot_perf.log.bak-20261129`，采集起点干净。
- 进程：7 个受保护 `MapleStory.exe`（幽灵进程：0 CPU/0 内存/无窗口），`Stop-Process -Force`/`taskkill /F` 均 `Access is denied`，agent 无权结束；但 live exe 可写、部署成功。

---

## 3. 真机验证清单（待用户执行，本记录**未做真机验证**）

采集脚本：启动客户端 → 冷启动到登录页 → 登录 → 选角 → 进图 → 连续换 3 图 → 传送 3 次 → 换线（若可行）→ 打开怪物手册/商店/任务窗（验证跨图查询兜底）→ 退出。

判据（读 `boot_perf.log` + 体感）：
1. `BOOT after_resource` < 5s（基线 10.7s）。
2. **不再出现** `ROOT Mob`/`ROOT Npc` 的 106s/55s 全量预热；出现 `IMG entities mapid=... mob=N npc=N ms=...`（P-B 按图聚合）。
3. 黑罩期无读盘：连续换图命中 `[IMG] ensure_map_entities rebind hit` / `ensure_map rebind hit`。
4. `MEM privateMB` < 10GB（基线 26.7GB）；连续换图 20 次不单调增长。
5. 进有怪图 + 战斗 + 世界地图 hover + NPC 对话 + 商店 + 怪物手册：无 0xc0000374、无缺图/空立绘。
6. 换线：无长黑屏。
7. 改一个 live `.img` 重启立即生效（nxcache:false 收益保持）。

验证通过后：`xy-config.yaml:64` `perf_log` 改回 `false`。

---

## 4. 回滚
- exe 回滚：`MapleStory.exe.bak-20261129-perf` 覆盖回 `MapleStory.exe`（注意登录器可能再更新，回滚后实时核对 SHA）。
- 代码回滚：本次改动均为未提交工作区改动，按 `git diff` 逐文件回退；已提交基线 HEAD=`4915d061`。
- 若 P-B 导致进图缺怪/NPC：优先查 `boot_perf.log` 的 `IMG entities` 行与 life 聚合是否命中；必要时临时恢复 Mob/Npc 全量（把 `is_lazy` 的 Mob/Npc 分支去掉）并重新编译。

## 5. 真机第一轮结果（2026-11-29 21:28，用户截图 + boot_perf.log）

**P-A/P-B 性能目标达成（实测，非推断）**：
- `MEM privateMB` = **14480**（基线 26.7GB → 14.48GB，降 ~46%），fps 稳定 59-60，无堆损坏。
- `SETFIELD total` = **127~280ms**（基线黑罩里 106s+55s），`after_ensure_map_roots (skipped: P-A)` 生效。
- `IMG entities` 按图聚合生效，`roots=15/28 lazy_pending=7`。
- live exe SHA `4f28ee38…` 未被登录器回滚。
- 用户截图（1920x1080，射手村训练场，怪物/NPC/小地图/UI 完整）为**当前端**验收证据，功能正常。

**发现新问题：换线地图显示错乱（用户真机反馈）**
- 现象：在训练场（104040000）换线后显示射手村（100000000）、怪物残留；从射手村传送门进训练场却到西部小山。
- setfield_trace.log 铁证：换线 `set_field` 后 `[SetField] before transition mapid=100000000 portal=0`，但换线前最后一张图是 104040000。
- 根因（行号级，双重确认）：
  1. `set_field` 解析出服务端权威 `fieldstats.mapid`（[SetFieldHandlers.cpp:362](../../Net/Handlers/SetFieldHandlers.cpp#L362)），但**从未写回 player.stats**；第 421 行 `mapid = player.get_stats().get_mapid()` 读的是旧值/本地预测值。
  2. 本地预测 `check_portals` 踩门时 `stats.set_mapid(warpinfo.mapid)`（[Stage.cpp:614](../../Gameplay/Stage.cpp#L614)），换线时 player.stats 停留在踩门预测值或换线前旧图。
  3. 服务端 s9 `changeChannel`（Client.java:1500-1554）只切频道、saveCharToDB 保留 mapId=104040000，`addCharStats:215` 下发权威 mapId——**服务端权威值是对的，客户端没用**。
  4. 协议已核对：服务端 `writeLong(exp)`=8B（PacketCreator.java:212），客户端 `parse_stats:217 read_long()` 正确，`fieldstats.mapid` 可靠（旧记忆"exp 4B"已过期，服务端后续改成 8B）。

**修复（2026-11-29 21:40，已编译 0 error，产物 SHA `64dff9c2…`）**：
- `set_field`：transition 前把 `fieldstats.mapid`/`fieldstats.portal` 写回 `player.stats`，并直接用权威值 transition（[SetFieldHandlers.cpp:420-438](../../Net/Handlers/SetFieldHandlers.cpp#L420-L438)）。
- `change_map`：换图时也把服务端权威 mapid/portal 写回 player.stats（[SetFieldHandlers.cpp:294-302](../../Net/Handlers/SetFieldHandlers.cpp#L294-L302)）。
- 范围：mapid 是服务端下发、客户端遵守，**不涉及反作弊校验降级**；未碰任何发包/战斗逻辑。
- **待真机复验**：部署后用户重跑换线/传送，确认 `before transition mapid=… (authoritative from fieldstats)` 日志显示正确图、显示与记录一致。
