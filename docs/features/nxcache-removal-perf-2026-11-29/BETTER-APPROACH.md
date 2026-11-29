# 以"顺滑不黑屏"为目标的资源加载重构方案（建议稿）

> 日期：2026-11-29 20:45　分支：`feature/dev_0.0.1`　状态：**建议稿，待用户拍板；未动任何源码**
> 用户真实诉求（原文）：**登录流程顺畅，游戏流畅顺畅，尤其切图/换线/传送加载顺滑；花一点时间可以，但不能黑屏一直加载。**
> 本文全部结论为 `[源码]` 行号级 + `[实测]` 数据；真机验证项如实标注"未做"。

---

## 0. 先把问题重新定义（这决定了方案方向）

之前我们一直在问"怎么让加载更快"。但按你的诉求，真正的问题不是快慢，而是**等待无反馈 + 黑屏 + 卡顿冻结**：

- "花一点时间可以" → 加载 2~3 秒可接受；
- "不能黑屏一直加载" → 关键是**等待期间黑屏、无进度、主线程冻结**。

所以方案重心从"压缩加载时长"转为三件事：
1. **把重活移出黑罩**（黑屏时长与加载时长解耦，不再"加载多久黑多久"）；
2. **等待可见**（加载期间有过渡画面/进度，不是纯黑 + 未响应）；
3. **内存可控**（不再因为预热把 26.7GB 塞进堆导致堆损坏闪退）。

---

## 1. 黑屏因果链（行号级，逐环确认）

切图/传送/换线的黑屏是**一条完整因果链**，不是单点：

| 环节 | 代码 | 现象 |
|---|---|---|
| ① 入口先锁 GL + 清场 | [SetFieldHandlers.cpp:250-252](../../Net/Handlers/SetFieldHandlers.cpp#L250-L252) `GraphicsGL::lock()` + `Stage::clear(true)` | 从这一刻起 `GraphicsGL::draw` 的 `if(locked) return`（[GraphicsGL.cpp:906](../../Graphics/GraphicsGL.cpp#L906)）→ 画面冻结 |
| ② fadeout 黑罩 | [SetFieldHandlers.cpp:109-116](../../Net/Handlers/SetFieldHandlers.cpp#L109-L116) 设 `opcstep=-0.04`；[Window.cpp:784-820](../../IO/Window.cpp#L784-L820) 每帧把 opacity 降到 0 | 屏幕渐黑 |
| ③ **黑罩回调里同步干重活** | [SetFieldHandlers.cpp:150](../../Net/Handlers/SetFieldHandlers.cpp#L150) `ensure_map_roots()` → `ensure_remaining()` → **Mob 实测 105.9s / Npc 54.9s**（`boot_perf.log`） | **这是"黑屏一直加载"的真凶** |
| ④ 地图读盘解压也在回调里 | [SetFieldHandlers.cpp:162](../../Net/Handlers/SetFieldHandlers.cpp#L162) `Stage::load()` → [Stage.cpp:181](../../Gameplay/Stage.cpp#L181) `ensure_map()` → [ImgSource.cpp:306-317](../../Util/Resource/ImgSource.cpp#L306-L317) 读盘+解压（同步，主线程） | 叠加卡顿 |
| ⑤ 全部跑完才解锁 | [SetFieldHandlers.cpp:202](../../Net/Handlers/SetFieldHandlers.cpp#L202) `unlock()`；[Window.cpp:817](../../IO/Window.cpp#L817) opacity 回 1 | 黑屏时长 = ③+④ 的同步耗时，可能是 **106 秒** |

**换线同理**：`set_field` 的 channel-hop 分支（`[SetFieldHandlers.cpp:334](../../Net/Handlers/SetFieldHandlers.cpp#L334)` 复用 Stage 快照）仍走同一个 `transition()`，且 `Stage::clear(true)` 把 state 置 INACTIVE（[Stage.cpp:143](../../Gameplay/Stage.cpp#L143)），导致 [Stage.cpp:85](../../Gameplay/Stage.cpp#L85) 判定需要 `load_map()` —— **换线也重载地图 + 全量黑罩**，完全没必要。

**登录慢同源**：启动→登录页 10.7s（`ROOT Map 7.8s` + `ROOT Sound 2.0s`，`boot_perf.log`），Map 助手把整个 helper 目录 gather + 解析（[ImgSource.cpp:438](../../Util/Resource/ImgSource.cpp#L438)），而登录页实际只用 `Map001["Back"]["login.img"]`、`Map["Obj"]["login.img"]`（[ImgSource.cpp:159-163](../../Util/Resource/ImgSource.cpp#L159-L163) 注释已点明）。

---

## 2. 方案总览：四大支柱（一次性交付，内部有验证顺序，不挤牙膏）

| 支柱 | 解决什么 | 核心手段 | 风险 |
|---|---|---|---|
| **P-A 重活移出黑罩 + 可见过渡** | 黑屏一直加载 | 去掉黑罩里的 `ensure_map_roots`；加载异步化，黑罩只留 200ms；加载期间画进度/过渡 | 低~中 |
| **P-B 按需加载当前图 Mob/Npc + 切图 LRU** | 26.7GB 内存 + 首次遇怪卡顿 + 堆损坏 | 从地图 life 收集 id，只加载当前图怪/NPC，聚合绑定，切图重绑 + 有界 LRU | 中（有边界，见 §5） |
| **P-C 预测预载 + 近图快路径** | 切图/传送顺滑 | 靠近传送门后台预读目标图；扩 `MAP_KEEP` 近图命中 | 低 |
| **P-D 登录瘦身 + 换线轻量路径** | 登录慢、换线黑 | Map 只装登录必需 img；Sound 移 boot；换线跳过地图重载 | 低 |

---

## 3. 逐支柱详细设计

### P-A — 重活移出黑罩 + 可见过渡（体验核心）

1. **删除黑罩里的全量预热**：移除 [SetFieldHandlers.cpp:150](../../Net/Handlers/SetFieldHandlers.cpp#L150) 的 `ensure_map_roots()` 调用。理由：换图根本不需要 Mob/Npc 全量根常驻；真需要的是当前图的怪/NPC（见 P-B）。这一步单独就把 106s 从黑罩里拿掉。
2. **加载异步化**：`Stage::load()` 里的 `ensure_map()` 读盘（[Stage.cpp:181](../../Gameplay/Stage.cpp#L181)）改为提交后台线程；主线程不锁 GL 一整段，继续泵帧（[Window.cpp:823](../../IO/Window.cpp#L823) `poll_events`）。
3. **可见过渡替代纯黑**：加载期间用一张半透明进度/过场 UI（复用 `UILoginWait` 模式或新 `LoadingOverlay`），显示"传送中…"；`opacity` 不再降到 0 停住，而是保持一层可见遮罩。这样即使加载 2~3s，用户看到的是"在加载"而不是"黑屏未响应"。
4. **保留幂等解锁**：[Window.cpp:800-815](../../IO/Window.cpp#L800-L815) 的异常兜底 `unlock()` 与 [SetFieldHandlers.cpp:202](../../Net/Handlers/SetFieldHandlers.cpp#L202) 的正常 `unlock()` 必须保留，防止异常永久黑屏。

**验收**：切图黑屏时长从"= 加载时长"变为"固定 ~200ms 过场 + 可见进度"；任务管理器不出现"未响应"。

### P-B — 按需加载当前图 Mob/Npc + 切图 LRU（内存与根治核心）

**约束回顾（诚实）**：`img_file` 一次性 `open_merge`，`finalize()` 一次性建索引（[WzRuntime.cpp:161-177](../../Util/WzRuntime.cpp#L161-L177)）；`nl::bitmap` 是 `wz_file*+index` 轻量句柄（[bitmap.hpp:49-53](../../includes/NoLifeNx/nlnx/bitmap.hpp#L49-L53)），销毁 file 会让存活 node 悬垂。所以**不能随意淘汰已加载根**——这是 26.7GB 降不下来的根因。

**但切图是天然安全点**：`Stage::clear()` 已 `mobs.clear()/npcs.clear()`（[Stage.cpp:145-147](../../Gameplay/Stage.cpp#L145-L147)），旧图 Sprite 析构、不再持有旧 file 的 bitmap 句柄；这与现有 `load_single_map` 的 MAP_KEEP 论证（[ImgSource.cpp:537-546](../../Util/Resource/ImgSource.cpp#L537-L546)）**完全同构**。据此设计：

1. **不整根加载 Mob/Npc**：把 `RootId::Mob/Npc/Skill/Reactor` 加入 `is_lazy`（[ImgSource.cpp:45-59](../../Util/Resource/ImgSource.cpp#L45-L59)），`ensure_remaining` 不再 `open_merge` 整个 10.8GB Mob 根。
2. **按当前图收集 id**：`load_map()` 拿到地图 `src`（[Stage.cpp:183](../../Gameplay/Stage.cpp#L183)）后，遍历其 `life` 节点收集 mobid/npcid（复用 [Misc.cpp:402/444](../../Util/Misc.cpp#L402) 已有 life 读取）。
3. **聚合绑定**：按 id 从 `Data/Mob/`、`Data/Npc/` 直读对应 `.img`（像 `load_single_map` 那样按路径直开），用 `open_merge` 合成一个聚合 `img_file`，绑定 `nl::nx::Mob/Npc`（`RootTable::bind`）。业务代码 `nl::nx::Mob[strid]`（[Mob.cpp:39](../../Gameplay/MapleMap/Mob.cpp#L39) 等 15+ 处）**无需改动**。
4. **切图 LRU**：聚合 file 入有界队列（保留最近 3 张，与 MAP_KEEP 一致），旧图 sprite 析构后销毁最老——**这就是你要的"LRU 卸载"，且安全**。
5. **特殊节点兜底**：聚合 file 始终包含 `SpecialEff.img`、`0000000.img` 等全局节点（[Mob.cpp:231](../../Gameplay/MapleMap/Mob.cpp#L231)、[Npc.cpp:86](../../Gameplay/MapleMap/Npc.cpp#L86) 引用）。

**边界（必须诚实）**：怪物手册/图鉴/商店会访问**非当前图**的怪/NPC（[UIMiscShells.cpp:1388](../../IO/UITypes/UIMiscShells.cpp#L1388)、[UIMapMobPanel.cpp:333](../../IO/UITypes/UIMapMobPanel.cpp#L333)、[UIShop.cpp:537](../../IO/UITypes/UIShop.cpp#L537) 等）。这些 id 不在当前图聚合里会落空。处理见 §5 决策点 D2。

**验收**：`MEM privateMB` 从 26.7GB 降到可控（目标 <10GB）；进图不再出现 `ROOT Mob=105s`；无 0xc0000374。

### P-C — 预测预载 + 近图快路径（切图顺滑）

1. `ensure_map()` 已有近图命中快路径（[ImgSource.cpp:283-304](../../Util/Resource/ImgSource.cpp#L283-L304)）：MAP_KEEP 环里命中即重绑，跳过读盘+解压。
2. **预测预载**：`Stage::update()` 里检测玩家靠近传送门（复用 [Stage.cpp:589](../../Gameplay/Stage.cpp#L589) `find_warp_at` 的距离判定），提前把 `warpinfo.mapid` 的地图 img 后台读进 MAP_KEEP。这样真正切图时命中快路径，几乎无感。
3. **换线预载**：换线地图通常与当前图相同，命中 MAP_KEEP；见 P-D 轻量路径。

**验收**：连续传送/切图，第二次经过的图走 rebind hit（日志 `[IMG] ensure_map rebind hit`），黑罩期内无读盘。

### P-D — 登录瘦身 + 换线轻量（登录与换线顺滑）

1. **Map 助手只装登录必需**：`load_map_helpers`（[ImgSource.cpp:437-465](../../Util/Resource/ImgSource.cpp#L437-L465)）当前 gather 整个 helper 目录。改为只加载登录页实际用到的 `Map001/Back/login.img`、`Map/Obj/login.img`（依据 [ImgSource.cpp:159-163](../../Util/Resource/ImgSource.cpp#L159-L163)），其余 helper 延后到首次进图。
2. **Sound 移出 boot**：从 `kBootRoots`（[ImgSource.cpp:167-176](../../Util/Resource/ImgSource.cpp#L167-L176)）移除 Sound，BGM 走 `Music::init`（[MapleStory.cpp:155-160](../../MapleStory.cpp#L155-L160)）不受影响。需先只读核对登录页无 Sound 节点依赖。
3. **换线轻量路径**：`set_field` 的 channel-hop 分支（[SetFieldHandlers.cpp:332-337](../../Net/Handlers/SetFieldHandlers.cpp#L332-L337)）传 `was_ingame` 给 `transition`；当 mapid 未变时跳过 `unload_atlas`（:141）、`ensure_map_roots`（:150）、`Stage::load` 的地图部分，不做 `Stage::clear` 置 INACTIVE，只更新角色/其他玩家状态。

**验收**：启动→登录页从 10.7s 明显下降；换线黑屏消失或仅剩极短过场。

---

## 4. 分层内存模型（最终形态，替代"全量常驻"）

| 层 | 内容 | 策略 | 依据 |
|---|---|---|---|
| L1 常驻（小） | UI / String / Item / 登录 Map helper | 启动装载，常驻 | HUD/登录依赖，量级可控 |
| L2 按场景聚合 + LRU | 当前图地图 + 当前图 Mob/Npc | 切图重绑，保留最近 3 张 | 切图时 sprite 已析构，安全（[ImgSource.cpp:537-546](../../Util/Resource/ImgSource.cpp#L537-L546)） |
| L3 纯 lazy | Effect / Etc / Quest / Reactor / Skill | 首次访问才加载 | [ImgSource.cpp:45-59](../../Util/Resource/ImgSource.cpp#L45-L59) 既有机制 |
| GPU atlas | 已上传 bitmap | 每帧有界回收 | [GraphicsGL.cpp:811](../../Graphics/GraphicsGL.cpp#L811)、[:876](../../Graphics/GraphicsGL.cpp#L876) |

不再有"Mob 10.8GB 整根常驻"，26.7GB 结构性消除。

---

## 5. 诚实边界与决策点（一次性列全）

**D1 — P-A 异步加载的工程复杂度**：把 `Stage::load` 改异步涉及 Stage 状态机（[Stage.cpp:85-96](../../Gameplay/Stage.cpp#L85-L96) 的 ACTIVE/INACTIVE 与异常语义）。可选轻量版：不真正异步，只把 `ensure_map_roots` 移出黑罩 + 缩短黑罩 + 加可见进度条（加载仍在回调里同步，但不再 106s，通常第二百毫秒级）。**推荐先做轻量版**，真异步作为第二步。

**D2 — 图鉴访问非当前图**（P-B 边界）：三种处理——
- (a) 图鉴常驻一个"紧凑索引 file"（离线预生成的所有怪/NPC stand 帧小图，体量远小于 10.8GB），图鉴读它（推荐，需离线工具）；
- (b) 图鉴打开时按需重建聚合 file（当前图 ids + 图鉴 ids），保留旧 file 到关闭（内存临时上升，可接受）；
- (c) 接受图鉴只显示当前图怪的降级（不推荐，功能退化）。

**D3 — 部署**：本会话无法结束 7 个受保护 `MapleStory.exe`（`taskkill /F` 仍 `Access is denied`）。改码/编译不受阻；**部署 exe + 真机验证需你手动关闭客户端 + 登录器**。

**D4 — 真机验证边界**：本文所有性能数字来自上一轮 `boot_perf.log`（真实），但**本方案的效果全部未实测**。完成后需按 §6 重新采集对比。

---

## 6. 验证门禁（真机，本轮未做）

1. **编译**：隔离 OutDir/IntDir Release x64，0 error。
2. **登录**：`BOOT after_resource` 目标 <5s（基线 10.7s）。
3. **切图/传送**：连续 10 次切图 + 5 次传送，黑罩期无读盘（`rebind hit` 命中率），无"未响应"，进度可见。
4. **换线**：换线无地图重载日志、无长黑屏。
5. **内存**：进图后 `privateMB` <10GB（基线 26.7GB）；连续换图 20 次不单调增长。
6. **稳定**：进有怪图 + 战斗 + 世界地图 hover，无 0xc0000374。
7. **图鉴**：按 D2 选定方案验证怪物手册/商店显示正确。
8. **不同步**：改一个 live `.img` 重启立即生效（nxcache:false 收益保持）。

---

## 7. 与上一版 Plan 的关系

本文**替代** PLAN.md 的 T1–T6/§8 中"接受首次卡一次"的保守设定，改为以体验为中心的四支柱方案。核心增量：①把"黑屏"当作独立问题解耦（P-A），②按图聚合 Mob/Npc 的安全 LRU（P-B），③预测预载（P-C），④换线轻量（P-D）。

---

## 8. 请你拍板

1. **是否按本方案（P-A 轻量版起步 + P-B/C/D）一次性实现？**（推荐）
2. **D2 图鉴方案选 (a)/(b)/(c)？**（推荐 a，若嫌离线工具复杂选 b）
3. **部署**：确认由你手动关客户端+登录器后我给替换指令？
4. perf_log 采集期保持 `true`、验收后改回 `false`（已确认，沿用）。

> 你确认前：不动源码、不编译、不部署。所有效果均为设计推断，真机未验。
