# P0+P1 收尾与堆式后端性能/稳定性改造 — 一次性完整 Plan

> 日期：2026-11-29 20:30　分支：`feature/dev_0.0.1`　状态：**待用户确认 Plan，未动任何源码**
> 用户已选 B（保正确 + 收窄预热）。本 Plan 遵循 skill 门禁 1（先证据后计划）、门禁 2（一次性完整）、门禁 13（防遗忘）。

---

## 0. 目标、已确认决策、证据摘要

**目标**：在 `nxcache:false`（直读 `.img`，修好 NPC canvas 全透明 + 资源不同步）前提下，消除实测的"启动 11s / Character 25s / Mob 106s / 私有内存 26.7GB / 0xc0000374 堆损坏闪退"，做到启动流畅、换图顺畅、内存可控、不闪退。

**已确认决策**：用户 20:27 拍板走 B（保正确 + 收窄预热），不走 A（回退 mmap，因 NPC 全透明不可接受）。

**证据摘要（实测，非推断）**：
- `boot_perf.log`：`BOOT resource=10.7s`（ROOT Map=7.8s / Sound=2.0s）、`ROOT Character=25.4s`、`ROOT Mob=105.9s`、`ROOT Npc=54.9s`、`MEM privateMB=26768.8`。
- Windows 事件日志 20:23:35：`MapleStory.exe` + `ntdll.dll` 异常码 `0xc0000374`（堆损坏）。
- live Data：124,491 img / 87.6GB；Mob 10.8GB、Npc 1.5GB、Character 4.5GB、Sound 1.4GB、Map 5.8GB。

**架构约束（决定方案边界，源码实证）**：
- `img_file` 只有一次性 `open_merge/open_single/open_tree`，`finalize()`（[WzRuntime.cpp:161-177](../../Util/WzRuntime.cpp#L161-L177)）一次性建 node_table/parents/redirects，无增量 merge。
- node 引用 `m_data->view`（[WzRuntime.cpp:274-278](../../Util/WzRuntime.cpp#L274-L278)），`img_file` 一销毁 node 即悬垂，`operator bool` 检测不出 → 这正是 0xc0000374 的根源（[ImgSource.h:96-99](../../Util/Resource/ImgSource.h#L96-L99) 已记载）。
- `nl::nx::Mob/Npc` 访问点分散 15+ 处（Mob.cpp / Npc.cpp / GraphicsGL / MapTooltip / UIMapInfoPanel / UIMapMobPanel / UIMiscShells / UINpcTalk / UIQuestLog / UIShop / Misc.cpp 等），且 `node::operator[]` 无懒加载钩子（[node.hpp:69-78](../../includes/NoLifeNx/nlnx/node.hpp#L69-L78)）。

> **诚实边界**：真正"未访问的 .img 完全不占内存"需要改造 nlnx node 为可延迟解析的聚合视图（risk 极高，可能引入新的悬垂/堆损坏），**本 Plan 不做**。本 Plan 用"分阶段常驻 + 砍掉不必要的全量预热 + 单线程解析并行化"达成同等目标，且每步可独立验证、可回滚。

---

## 1. 全缺口清单（通读全链路后一次性列全）

| # | 缺口 | 证据 | 归属任务 |
|---|---|---|---|
| G1 | `ensure_remaining` 遍历所有非 lazy 根并全量 `ensure()`，Mob(10.8GB)/Npc(1.5GB) 在进图前被强制解析进堆 | [ImgSource.cpp:186-207](../../Util/Resource/ImgSource.cpp#L186-L207)、[ResourceService.cpp:208](../../Util/Resource/ResourceService.cpp#L208) | T1 |
| G2 | `is_lazy` 只列 Effect/Etc/Quest/Reactor，未含 Mob/Npc/Skill 等重根 | [ImgSource.cpp:45-59](../../Util/Resource/ImgSource.cpp#L45-L59) | T1 |
| G3 | boot 根含 Sound(1.4GB)，启动即 gather+解析 2s | [ImgSource.cpp:167-176](../../Util/Resource/ImgSource.cpp#L167-L176) | T2 |
| G4 | 单根 `open_merge` 主线程单线程；Map 助手 7.8s、Mob 106s 全是串行解析 | [ImgSource.cpp:367-368](../../Util/Resource/ImgSource.cpp#L367-L368)、[WzRuntime.cpp:227-243](../../Util/WzRuntime.cpp#L227-L243) | T3 |
| G5 | `gather` 多线程读已在，但 Map 助手 gather 仍单线程 `recursive_directory_iterator` 扫 5.8GB 目录 | [ImgSource.cpp:340-360](../../Util/Resource/ImgSource.cpp#L340-L360) | T3 |
| G6 | 已加载根不卸载（架构限制），26.7GB 无法回落 | [ImgSource.h:81-85](../../Util/Resource/ImgSource.h#L81-L85) | T1（通过不加载来规避，非改造） |
| G7 | 0xc0000374 堆损坏：node 悬垂 + 26.7GB 内存压力放大 | [ImgSource.h:96-99](../../Util/Resource/ImgSource.h#L96-L99)、事件日志 | T1/T4（降内存即降风险） |
| G8 | `perf_log` 采集期临时开，采集完须按门禁改回 false | [Configuration.h:1196-1199](../../Configuration.h#L1196-L1199) | T5 |

---

## 2. 任务分解（有序，含依赖，标注闭环/预留）

### T1 — 砍掉进图前的重根全量预热（核心，解决 Mob 106s + 26.7GB + 堆损坏主因）
- **改动**：把 `RootId::Mob`、`RootId::Npc`、`RootId::Skill`（含 Skill001/002/003）、`RootId::Reactor` 加入 `is_lazy()` 的返回 true 列表（[ImgSource.cpp:45-59](../../Util/Resource/ImgSource.cpp#L45-L59)），使 `ensure_remaining` 跳过它们。
- **落地机制**：这些根首次被业务访问时，由既有 `ensure()` 惰性路径按根加载（[ImgSource.cpp:663-739](../../Util/Resource/ImgSource.cpp#L663-L739)）——即"进图用到怪物/NPC 时才加载对应根"，而非进图前全量。
- **关键风险与对策**：`ensure()` 惰性加载仍是一次性 `open_merge` 整个 Mob 根（106s），首次进图仍会卡一次。为规避，**增加按地图预筛**：`ensure_map()` 进图时，从当前地图 `life` 节点收集本图出现的 mobid/npcid，只把这些 `.img` 读进一个**按图专用的 `img_file`**（复用 `load_single_map` 的 `open_tree` + Map002 隔离思路，[ImgSource.cpp:473-535](../../Util/Resource/ImgSource.cpp#L473-L535)），绑定到全局 `nl::nx::Mob/Npc` 的根可见范围。
- **关于"首次进图卡一次"**：用户明确不能接受。按 §8 的 α/β 方案解决——T1 不再降级为"接受卡一次"，而是配合 §8 的按需加载 + LRU 卸载，把单根 106s 的整根解析拆散/卸载。
- **验收**：进图前不再出现 `ROOT Mob`/`ROOT Npc` 日志；私有内存显著下降；首次进有怪物的图不崩、不白屏、无一次性 106s 卡顿。
- **依赖**：无（先做，收益最大）。

### T2 — Sound 移出 boot（解决启动 2s + 降基线内存）
- **改动**：从 `kBootRoots`（[ImgSource.cpp:167-176](../../Util/Resource/ImgSource.cpp#L167-L176)）移除 `RootId::Sound`，并加入 `is_lazy()`；确认登录页/片头不依赖 Sound 节点（登录 BGM 走独立 `Music::init`，[MapleStory.cpp:155-160](../../MapleStory.cpp#L155-L160)）。
- **风险**：若登录页有音效依赖 Sound 根，移除会无声或空节点 → **T2 前先只读核对** `BootSplash`/`UILogin` 对 `nl::nx::Sound` 的依赖，确认无依赖再改；有依赖则只移 `Sound` 的非登录部分（拆不出则保留，列为预留）。
- **验收**：启动至登录页时间下降；登录/片头音效正常。

### T3 — 单根解析并行化候选（解决 Map 7.8s / Mob 106s 的串行瓶颈）
- **改动**：`gather()` 已多线程读（[ImgSource.cpp:365-405](../../Util/Resource/ImgSource.cpp#L365-L405)），但 `open_merge` 解析串行（[WzRuntime.cpp:227-243](../../Util/WzRuntime.cpp#L227-L243)）。评估把单个大根（Mob/Npc）的 `.img` 分桶，每桶一个 `img_file` 并行 `open_merge`，再由 RootTable 聚合。
- **可行性闸门**：`img_file`/node 无增量 merge、无懒加载钩子（§0），多桶聚合需改 nlnx 结构 → **risk 高，本任务默认只做评估与基准，**若确认需改 nlnx 则列为 P2 预留，不在本轮实现。
- **可立即做的低风险项**：Map 助手 gather 的多线程读（G5）若未覆盖，补上；验证 Map 7.8s 里 gather 与 parse 各占多少（用 perf 细分埋点）。
- **验收**：Map 助手装载时间下降（若实现）；否则给出"需改 nlnx，本轮预留"的明确结论。

### T4 — 堆损坏风险回归（0xc0000374）
- **动作**：不单独改码，靠 T1 降内存 + T2 降基线，消除 26.7GB 压力；保留 `ensure_map_query` 的查询隔离（[ImgSource.cpp:555-581](../../Util/Resource/ImgSource.cpp#L555-L581)）不回退。
- **验证**：连续换图 20 次 + 进有怪图 + 世界地图 hover，观察无 0xc0000374、无白屏。

### T5 — 观测与清理
- 保留 `perf_log=true` 贯穿开发与验收（采集通道 [PerfLog.cpp:49-72](../../Util/PerfLog.cpp#L49-L72)）。
- 验收通过后 `xy-config.yaml:64` 改回 `false`（门禁默认）。
- 更新本功能 README §11/§12 记录最终实测对比数据。

### T6 — 构建与部署
- 用隔离 OutDir/IntDir 脚本构建（沿用 [build-eight-issues-20261129.bat](../../build-eight-issues-20261129.bat) 模式），不污染其他会话产物。
- 构建通过后，按用户首次选择的进程处理策略（1B）部署 exe 到 live——**但本会话实测 7 个高权限进程无法由 agent 结束**，部署/替换 exe 需用户在关闭客户端+登录器后执行，或授权更高权限方式。
- 部署前后复核 live exe SHA（[README §5.3](README.md)），防登录器回滚。

---

## 3. 涉及文件/模块预估

| 文件 | 改动 | 任务 |
|---|---|---|
| `Util/Resource/ImgSource.cpp` | `is_lazy()` 加 Mob/Npc/Skill/Reactor(/Sound)；`ensure_map` 按图预筛（若可行）| T1/T2 |
| `Util/Resource/ImgSource.h` | 若按图预筛，加按图 mob/npc 缓存成员与接口 | T1 |
| `Util/WzRuntime.cpp` / `includes/NoLifeNx/nlnx/*` | 仅评估多桶聚合可行性；本轮**不改**（risk 高） | T3 |
| `MapleStory.cpp` / `BootSplash` / `UILogin` | 只读核对 Sound 依赖，不改 | T2 |
| live `xy-config.yaml` | perf_log 采集后改回 false | T5 |
| `docs/features/nxcache-removal-perf-2026-11-29/` | README/PLAN 产物更新 | T5 |

---

## 4. 验证门禁（逐项可验收）

1. **编译**：隔离 OutDir/IntDir MSBuild Release x64 通过，0 error。
2. **性能对比**（perf_log：改前数据已在 §11）：
   - 启动→登录页 `BOOT after_resource` 从 10.7s 下降（目标 <5s）；
   - 不再出现进图前 `ROOT Mob=105s`/`ROOT Npc=55s`；
   - `MEM privateMB` 从 26.7GB 明显下降（目标 <10GB）。
3. **功能回归**：登录→选角→进图→连续换 3 图→有怪物战斗→NPC 对话/商店→世界地图 hover→任务手册，逐项真机点测，无白屏/无 0xc0000374/无缺图。
4. **不同步回归**：改一个 live `.img` 重启确认立即生效（nxcache:false 核心收益）。
5. **内存稳定**：连续换图 20 次，`privateMB` 不单调增长（延续既有 LRU 治理）。
6. **未跑项声明**：若登录器/进程占用导致无法部署真机，如实记录"编译通过、真机未验"，不声称已修复。

---

## 5. 产物与交付

- `docs/features/nxcache-removal-perf-2026-11-29/README.md`（实测证据 + §11 结果）
- `docs/features/nxcache-removal-perf-2026-11-29/PLAN.md`（本文）
- `docs/features/nxcache-removal-perf-2026-11-29/evidence/`（boot_perf.log 副本、WER 崩溃签名脱敏摘要）
- 构建产物索引（exe 路径 + SHA + 时间戳）

---

## 6. 风险与回滚

| 风险 | 回滚 |
|---|---|
| T1 首次进图按根加载仍卡一次 | 降级为 P2 预留（按图预筛），或临时回退 `nxcache:true`（接受 NPC 透明 bug，仅应急） |
| T2 移除 Sound 致登录无声/空节点 | Sound 加回 `kBootRoots`/移出 lazy，重编译 |
| 0xc0000374 仍出现 | 保留查询隔离路径；降内存失效则说明堆损坏另有根因，需单独取证（WER dump 分析） |
| 部署被登录器回滚 | 按 §5.3 实时核对 SHA，回滚后重新部署 |

---

## 8. 专项：真正的按需加载 + LRU 卸载（回应用户第 2 点，20:37 读穿全链路后补）

### 8.1 为什么"卸载"危险 —— 根因行号级
- `nl::bitmap` 内部仅 `wz_file* m_wz + uint32_t m_wz_index`（[bitmap.hpp:49-53](../../includes/NoLifeNx/nlnx/bitmap.hpp#L49-L53)），`data()` 解压时回指 img_file，`Do not free the pointer...previous pointers become invalid`（[:36-40](../../includes/NoLifeNx/nlnx/bitmap.hpp#L36-L40)）。
- `Texture::Texture(nl::node src)` 里 `bitmap = src`（[Texture.cpp:78](../../Graphics/Texture.cpp#L78)），`Frame::Frame` 里 `texture = src`（[Animation.cpp:73](../../Graphics/Animation.cpp#L73)）—— **都是轻量句柄，不是深拷贝**。
- 结论：**销毁 img_file ⇒ 所有存活 Texture/Sprite/Animation 的 bitmap 句柄悬垂 ⇒ 0xc0000374**。这就是既有 `ImgSource.h:81-85` "不支持卸载已加载根"的底层原因。

### 8.2 但 GPU atlas 提供了安全卸载窗口（关键发现）
- `GraphicsGL::getoffset` 首次访问 bitmap 时 `glTexSubImage2D` 把像素**上传进 GPU atlas**（[GraphicsGL.cpp:876](../../Graphics/GraphicsGL.cpp#L876)，GLES 路径 :873），并按 `bmp.id()` 缓存 offset（[:695-714](../../Graphics/GraphicsGL.cpp#L695-L714)）。
- atlas 每帧 `clearscene` 可整体回收（[:811](../../Graphics/GraphicsGL.cpp#L811) `clearinternal`）；已上传的 bitmap 运行时 draw 走 GPU（[:904](../../Graphics/GraphicsGL.cpp#L904) 起），**不再读 img_file 内存**。
- ⇒ 在某个安全点（换图/清场后、无活跃 Sprite 引用时）淘汰 img_file，若其全部 bitmap 均已进 atlas，则不产生悬垂 draw。

### 8.3 方案 α（推荐先行）：GPU-atlas 门控的分片 LRU 卸载
1. **分片**：Mob/Npc 不再整根 `open_merge`，改按 `.img` 分片 `open_single`（[WzRuntime.cpp:245-256](../../Util/WzRuntime.cpp#L245-L256)），每片一个 `img_file`，惰性加载。
2. **LRU 卸载**：维护 per-分片 LRU；淘汰条件 = ①该分片所有 bitmap 已 `getoffset` 进 atlas（查 `GraphicsGL::offsets` 命中，[:695-714](../../Graphics/GraphicsGL.cpp#L695-L714)）②当前无活跃 Sprite/Animation 引用。
3. **安全点**：只在 `clearscene`/换图完成后执行淘汰（此时上一图 Sprite 已析构），绝不在 draw 中途。
4. **访问聚合**：Mob/Npc 的 15+ 访问点（Mob.cpp:39/76/231/575、Npc.cpp:64/86/94、GraphicsGL.cpp:1705/1707、MapTooltip.cpp:53/66、UIMapInfoPanel.cpp:856/863、UIMapMobPanel.cpp:333/340、UIMiscShells.cpp:1388/1390、UINpcTalk.cpp:1408/1414/1428、UIQuestLog.cpp:957、UIShop.cpp:537、Misc.cpp:402/444）不改——由 `RootTable`/一个聚合 `img_file` 视图按 name 路由到分片（**需验证 nlnx 是否允许一个 root node 的子节点来自不同 img_file；若不允许则退化为改访问点**）。
5. **门禁**：任何卸载前必须证明无 `copy_pixels`（[Texture.cpp](../../Graphics/Texture.cpp) 唯一会再读 `bmp.data()` 的通道）在途；否则宁可不淘汰。

### 8.4 方案 β（α 的兜底）：按地图预筛，不加载整根
- 进图时从当前地图 life 节点收集 mobid/npcid，只为这些 id `open_single` 对应 `.img`（复用 `load_single_map` 的 open_tree + 隔离 file 缓存思路，[ImgSource.cpp:473-535](../../Util/Resource/ImgSource.cpp#L473-L535)），未出现的怪/NPC 根本不进内存。
- 这从源头避免 106s 整根解析，与 α 的 LRU 卸载叠加使用。

### 8.5 诚实边界（不变）
- 无论 α/β，都**不改造 nlnx node 结构本身**；聚合若需改 nlnx（risk 高）则只改访问点（15+ 处，机械替换，可回归）。
- 全部改动以"可独立验证、可回滚"为原则；任一步触发 0xc0000374 即回退该步。

## 9. 用户确认状态（20:37）
1. **走 T1–T6** —— 已确认。
2. **不能接受首次进图卡一次** —— 已确认，改走 §8 α+β 真按需加载 + LRU 卸载（不再接受"卡一次"降级）。
3. **直接杀进程** —— 已尝试 `Stop-Process -Force` 与 `taskkill /F` 均 `Access is denied`（7 个受保护进程，agent 无权）；其为幽灵进程（0 CPU/内存、live 文件无锁），不阻塞改码/编译，仅阻塞部署真机；**部署需用户手动关闭客户端+登录器**。
4. **perf_log 采集期 true、验收后 false** —— 已确认。

> 用户四点已回；本节 α/β 方案属对第 2 点的增量设计，请用户过目确认后，我一次性动码（按 T1–T6 + §8）。未确认前不改源码。
