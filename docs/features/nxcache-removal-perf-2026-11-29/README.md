# 移除 .nxcache + 切换堆式后端：P0/P1 可执行改动与验收清单

> 日期：2026-11-29　分支：`feature/dev_0.0.1`
> 状态（2026-11-29 19:54 更新）：**用户已拍板 1B/2A/P0+P1/同意 perf。但现场在 48 分钟内已被其他会话改动**：
> - live `xy-config.yaml:73` `nxcache` **已是 `false`**，且新增诊断注释：`.nxcache` 转换器把约 1/3 NPC canvas 转成全透明空图（出租车 1012000/1002004/1002007 等，源 `.img` 正常）。这比"不同步"更严重，坐实必须关。
> - live exe SHA 已从 `c8601638…`（18:50/6021632B）变为 `1ce593e0…`（19:22/6044160B）——登录器已回滚/更新。
> - 8 个 MapleStory.exe 仍在跑（PID 已变），`perf_log` 仍 `false`，无 `boot_perf.log`。
> - 故本清单 P0 的"改 nxcache"项**已完成（非本会话）**，本会话剩余：开 perf_log、采集、验收、回应"登录慢"。
> 本文区分三类证据：`[源码]` 行号级代码事实、`[配置/文件系统]` 实测、`[真机]` 本轮**未做**的验证。

---

## 0. 目标与非目标

**目标**：消除 `.nxcache` 与 live `.img` 的不同步；在移除 `.nxcache` 的前提下保持启动流畅、进图/换图资源加载顺畅、低延迟。

**非目标**：不改业务逻辑、不动协议、不重写渲染、不改任何 `.cpp`。本清单只涉及**部署配置 + 缓存目录处置 + 观测开关**。

**核心判定（先说结论）**：不同步的根源不是 `.nxcache` 文件本身，而是 live 开启了走它的后端。切到堆式后端后客户端**根本不读** `.nxcache`，不同步自然消失；删目录只是回收 61GB 磁盘，属可选。

---

## 1. 基线证据（行号级）

### 1.1 `.nxcache` 是运行时产物，不是构建产物
- `[源码]` 构建脚本 [build-eight-issues-20261129.bat:5-10](../../../build-eight-issues-20261129.bat#L5-L10) 仅 MSBuild，不碰 `.nxcache`；编译单元来自 `MapleStory.vcxproj`（358 个）。
- `[源码]` 唯一入口：`Configuration::get_resource_nxcache()`（[Configuration.cpp:892-895](../../../Configuration.cpp#L892-L895)）→ `ImgBackend::open()`（[Backends.cpp:160-187](../../../Util/Resource/Backends.cpp#L160-L187)）→ `ImgFiles::init()` → [ImgFiles.cpp:216-217](../../../Util/ImgFiles.cpp#L216-L217) 建目录并转换。
- `[配置/文件系统]` 构建日志实测 6-7 分钟：`build_combat_20261129.log`=6:45、`build_extra_int_20261129.log`=7:00、`build_final_20261128.log`=6:56。与 `.nxcache` 无关。

### 1.2 live 实际启用了 mmap 后端
- `[源码]` 内置默认 `resource.nxcache=false`（[Configuration.h:1205-1212](../../../Configuration.h#L1205-L1212)）。
- `[配置/文件系统]` live `E:\MXD\BeiDou-Client-xy\xy-config.yaml:70-71` 覆盖为 `resource: nxcache: true`；该文件 UTF-8 无 BOM，优先级高于内置默认与 Settings（[Configuration.h:42-46](../../../Configuration.h#L42-L46)）。
- `[配置/文件系统]` live `Data\.nxcache` = **61GB / 31 文件**（`UI.nx` 622MB、`Item.nx` 336MB、`String.nx` 21MB）。

### 1.3 不同步的真实证据
- `[源码]` [UIWorldSelect.cpp:244-250](../../../IO/UITypes/UIWorldSelect.cpp#L244-L250)：origin 三源矛盾——打包 UI.wz 无 origin、`.nxcache/UI.nx`=(29,16)、运行时 `Data/UI/Login.img`=(12,16)，结论"像素级以 Data 为准"。
- `[源码]` [UILogin.h:72-74](../../../IO/UITypes/UILogin.h#L72-L74)：因 `nxcache=true` 改 live `.img` 不生效，被迫用 `LocalPngTexture` 盖字标。
- `[源码]` 过期检测弱点：[ImgFiles.cpp:275-297](../../../Util/ImgFiles.cpp#L275-L297) 用 gather 缓存的 mtime 比 `.nx` 时间；保留旧 mtime 的改写/改名迁移会漏检。命中即 `fs::remove`+整根原子重建（[:302-318](../../../Util/ImgFiles.cpp#L302-L318)），622MB 级重建是分钟级。

### 1.4 堆式后端（要切回的目标路径）已内建
- `[源码]` [ImgSource.h:31-38](../../../Util/Resource/ImgSource.h#L31-L38)：不落盘、内存解析、per-root 惰性。
- 已内建优化：boot 只装 5 根（[ImgSource.cpp:157-176](../../../Util/Resource/ImgSource.cpp#L157-L176)）；后台并行预热 + 选角根早放行（[ResourceService.cpp:171-222](../../../Util/Resource/ResourceService.cpp#L171-L222)）；低频根懒加载（[ImgSource.cpp:45-59](../../../Util/Resource/ImgSource.cpp#L45-L59)）；gather 多线程读（[:365-405](../../../Util/Resource/ImgSource.cpp#L365-L405)）；Map 子树剪枝（[:330-353](../../../Util/Resource/ImgSource.cpp#L330-L353)）；单图直开+近图 LRU(3)（[:283-304](../../../Util/Resource/ImgSource.cpp#L283-L304)、[:537-543](../../../Util/Resource/ImgSource.cpp#L537-L543)）；查询隔离缓存防 0xC0000374（[:555-581](../../../Util/Resource/ImgSource.cpp#L555-L581)）。

---

## 2. 前置阻塞（执行前必须解除）

- `[配置/文件系统]` 检查时刻有 **8 个 `MapleStory.exe` 进程**（PID 26292/36840/42860/10856/56676/213332/272864/276536；其中 276536 占 60,820K）。改配置与删缓存前**必须全部关闭**。
- 关闭范围仅限游戏/登录器相关进程，禁止误杀无关软件。
- 若用户选择"AI 自动结束进程"，需先告知再执行；若选择"用户自行关闭"，等待用户回复"已关"再继续。（本会话首次遇到占用冲突，按 skill 门禁须先询问。）

---

## 3. P0 — 配置改动（零代码改动）

文件：`E:\MXD\BeiDou-Client-xy\xy-config.yaml`（UTF-8 无 BOM，2 空格缩进，保持原编码与换行）

| 行 | 当前 | 改为 | 作用 |
|---|---|---|---|
| 71 | `  nxcache: true` | `  nxcache: false` | **核心**：切到堆式零转换后端，客户端不再读 `.nxcache`，不同步消失 |
| 62 | `  perf_log: false` | `  perf_log: true` | **仅采集期**：开 `boot_perf.log` 分段计时；采集完必须改回 `false`（[Configuration.h:1196-1199](../../../Configuration.h#L1196-L1199) 要求默认关） |

注意：
- 两个键都在 `xy-config.yaml`，优先级高于 Settings 与内置默认，改完即生效，无需重编译。
- [Configuration.h:62-63](../../../Configuration.h#L62-L63) `reload_if_changed()` 按 mtime 热重载；但 `resource.nxcache` 只在后端 `open()` 时读取，故**必须重启客户端**才切换后端。
- 不碰 `data.format: img`（:38）与 `data.dir: Data`（:40）。

### 3.1 perf_log 落点提醒
`[源码]` [PerfLog.cpp:60](../../../Util/PerfLog.cpp#L60) 用相对路径 `boot_perf.log`，落在**进程工作目录**。若从登录器启动，需确认工作目录是否为 `E:\MXD\BeiDou-Client-xy\`；若日志没出现，先查登录器工作目录，而非判定采集失败。

---

## 4. P1 — 缓存处置（二选一，需用户拍板）

| 方案 | 动作 | 收益 | 代价 |
|---|---|---|---|
| **P1-A（保守，推荐先做）** | 保留 `.nxcache` 目录不动，仅靠 P0 让它不生效 | 零风险、可随时改回 `true` 秒级切回 | 61GB 磁盘仍占用 |
| **P1-B（回收磁盘）** | P0 生效并真机验收通过后，删除 `E:\MXD\BeiDou-Client-xy\Data\.nxcache` | 释放 61GB | 之后若改回 `nxcache:true`，首启需全量转换 ~12 万 `.img`（数分钟 + 数 GB 临时空间，[Configuration.h:1208](../../../Configuration.h#L1208)） |

删除安全流（仅 P1-B）：
1. 确认无客户端进程占用。
2. `[配置/文件系统]` patch 系统不管理 `.nxcache`（grep `Util/Patch` 无命中），删除不会破坏补丁链。
3. 建议先 `Move-Item` 改名到同盘 `.nxcache.bak-20261129` 观察一段时间，确认无回退需求后再真正删除——**禁止直接 `rm -rf` 不可逆删除**。
4. 删除/改名后跑 §5 验收。

---

## 5. 验收清单（真机，本轮全部未做）

### 5.1 性能采集（开 perf_log 后跑一轮）
- `[源码]` 采集通道：[PerfLog.cpp:49-72](../../../Util/PerfLog.cpp#L49-L72) 写 `t=xxxms TAG msg`；BOOT 段 [MapleStory.cpp:98-160](../../../MapleStory.cpp#L98-L160)，ROOT 段 [ImgSource.cpp:696-709](../../../Util/Resource/ImgSource.cpp#L696-L709)，MEM 段 [ResourceService.cpp:336-370](../../../Util/Resource/ResourceService.cpp#L336-L370)。
- 采集动作：冷启动 → 登录 → 选角 → 进图 → 换 3 张图 → 退出。
- 判据：记录 `BOOT after_resource`、`ROOT <name>=Nms`、`MEM privateMB/atlas%/fps/roots` 的实际值，与切换前（若有基线）对比。**注意**：[ResourceService.cpp:199](../../../Util/Resource/ResourceService.cpp#L199) 的 `Mob 7583ms / Character 5293ms` 是历史注释值，不是本次数据，不得引用为结论。

### 5.2 功能/不同步点测（切后端后 origin 来源变化，最易回归）
逐项真机确认，任何一项异常即记录并回滚：
1. 登录页字标：确认 [UILogin.h:72-74](../../../IO/UITypes/UILogin.h#L72-L74) 的覆盖层是否仍需要；若 live `.img` 已正确，覆盖层可能多余。
2. 状态栏底条：[UIStatusBar.cpp:2148-2165](../../../IO/UITypes/UIStatusBar.cpp#L2148-L2165) `zero_origin` 是否过度清零。
3. 选角底板：[UICharSelect.cpp:316-318](../../../IO/UITypes/UICharSelect.cpp#L316-L318) origin 补偿是否过量。
4. NPC 对话按钮：[UINpcTalk.h:134-139](../../../IO/UITypes/UINpcTalk.h#L134-L139) 按钮位置/尺寸（尺寸原取自已停用的 `.nxcache/UI.nx`）。
5. 世界频道红圈：[UIWorldSelect.cpp:244-251](../../../IO/UITypes/UIWorldSelect.cpp#L244-L251) `get_origin()` 抵消是否仍正确。
6. 道具图标：[Icon.cpp:34-52](../../../IO/Components/Icon.cpp#L34-L52) `origin.y>=20` 才 shift(0,32) 的双轨判据是否仍成立。
7. 纹理脏值兜底：[Texture.cpp:32-44](../../../Graphics/Texture.cpp#L32-L44) `sanitize_origin` 是否仍触发（触发说明仍有脏数据）。
8. **不同步核心验证**：改一个 live `.img`（如 UI.nx 对应源）→ 重启 → 确认改动**立即生效**（这是 `nxcache:false` 的核心收益；`true` 时不生效）。
9. 进图/换图：确认无 0xC0000374 堆损坏、无白屏、无"未响应"。

### 5.3 部署完整性
- `[配置/文件系统]` 执行前后各跑一次 `sha256sum E:\MXD\BeiDou-Client-xy\MapleStory.exe`，确认未被登录器回滚。
  - 本清单出具时基线：时间戳 `2026-11-29 18:50:16`、大小 `6021632`、SHA256 前 32 位 `c86016380037712f904225e41ff42063`（完整值执行时实时复核）。
  - 本清单**不改 exe**；若 SHA 变化，说明登录器已回滚，部署声明失效。

---

## 6. 回滚方案

| 触发条件 | 回滚动作 |
|---|---|
| 任一 §5.2 点测异常 | `xy-config.yaml:71` 改回 `true`，重启 → 恢复 mmap 后端；若 P1-B 已删缓存，首启会全量重建（预期数分钟） |
| `perf_log` 采集完成 | `xy-config.yaml:62` 改回 `false`，重启或等待热重载 |
| P1-B 改名后需回退 | `.nxcache.bak-20261129` 改回 `.nxcache`，`nxcache:true`，重启 |
| 白屏/进图失败 | 先查 §5.3 SHA 是否被回滚；再查 `boot_perf.log` 的 `ROOT`/`BOOT after_resource`；按 [s9-protocol-align/notes/enterfield-exp-misalign.md](../../s9-protocol-align/notes/enterfield-exp-misalign.md) 排查 exp 宽度（已知历史坑，非本次改动引入） |

回滚不需要改源码、不需要重新编译。

---

## 7. 用户拍板记录（19:54）

1. **进程处理**：选 **1B** —— 授权 AI 结束 MapleStory.exe 进程。
2. **P1 方案**：选 **2A** —— 保留 `.nxcache` 目录不动，仅靠配置让它不生效。
3. **执行范围**：**P0+P1**（P1 按 2A = 保留目录，实际只剩 perf 采集 + 验收）。
4. **perf_log**：**同意**采集期临时开 `true`、采集后按门禁改回 `false`。
5. 用户追加关切：**"关掉配置以后，登录各个阶段会很慢"** —— 见 §9 专项分析。

### 现场实况更新（19:54 复核，与拍板时的差异）
- `nxcache` 已被外部会话改为 `false`（§0 头部已记），故 P0 的"改 nxcache"项无需本会话再做。
- exe SHA 已变（登录器回滚/更新，§5.3 基线失效，执行时实时重取）。
- 进程仍 8 个、且仍在被登录器/玩家重启；结束进程后需防止登录器立即拉起。
- `perf_log` 仍 `false`、无 `boot_perf.log` —— 本会话的实际动作集中在"开 perf_log + 采集 + 验收 + 解决登录慢"。

## 9. 专项：关闭 nxcache 后"登录各阶段很慢"的分析（行号级）

用户关切成立且必须正面回应。核心事实：**堆式后端要在登录/选角阶段内存解析海量独立 `.img`**，而 mmap 后端是开机一次性转换 + OS 换页。

### 9.1 数据量实测（本轮 `[配置/文件系统]`）
live `Data` 共 **124,491 个 `.img`、约 87.6GB**：
- `Mob` 11,063 img / 10.8GB；`Character` 63,673 img / 4.5GB；`Npc` 18,700 img / 1.5GB；
- `Map` 27,796 img / 5.8GB；`Sound` 103 img / 1.4GB；`Effect` 26 img / 0.5GB；
- `UI` 45 img / 399MB；`Item` 1,454 img / 153MB；`String` 21 img / 20MB。

### 9.2 哪些阶段会慢、为什么（逐阶段行号级）
| 阶段 | 触发点 | 堆式后端行为 | 慢的原因 |
|---|---|---|---|
| 启动→登录页 | [MapleStory.cpp:120-128](../../../MapleStory.cpp#L120-L128) `ResourceService::init()` | [ImgSource.cpp:167-176](../../../Util/Resource/ImgSource.cpp#L167-L176) boot 只装 UI/Map/Map001/Sound/String 五根 | 五根里 `Map` 助手需 gather 目录 + `Sound` 1.4GB；`Map` 子树已剪枝（[:330-353](../../../Util/Resource/ImgSource.cpp#L330-L353)），但 UI 399MB + Sound 1.4GB 仍要读盘+解析 |
| 登录→选角 | [ResourceService.cpp:147](../../../Util/Resource/ResourceService.cpp#L147) `ensure_char_select()` | [ImgSource.cpp:249-268](../../../Util/Resource/ImgSource.cpp#L249-L268) 装 Character/Item/Morph/TamingMob | **Character 63,673 img / 4.5GB 是最大瓶颈**；但它在启动时后台预热（[MapleStory.cpp:133](../../../MapleStory.cpp#L133)），登录响应期间并行（[LoginHandlers.cpp:136-163](../../../Net/Handlers/LoginHandlers.cpp#L136-L163) 泵帧等待），多数情况下被登录交互时间掩盖 |
| 选角→进图 | [ResourceService.cpp:208](../../../Util/Resource/ResourceService.cpp#L208) `ensure_remaining()` 后台 | 装 Mob(10.8GB)/Npc(1.5GB)/Skill/Reactor 等 | 全量根预热在后台跑，选角根早放行（[ResourceService.cpp:195-204](../../../Util/Resource/ResourceService.cpp#L195-L204)），**不阻塞登录**；但低内存机堆常驻会升（[Configuration.h:1206-1208](../../../Configuration.h#L1206-L1208)） |
| 换图 | [ResourceService.cpp:253](../../../Util/Resource/ResourceService.cpp#L253) `ensure_map()` | [ImgSource.cpp:271-320](../../../Util/Resource/ImgSource.cpp#L271-L320) 单图直开 + LRU(3) | 单图直开避免全扫，通常不慢；冷路径 perf 已埋点（[:306-317](../../../Util/Resource/ImgSource.cpp#L306-L317)） |

**结论**：用户说的"慢"最可能落在**启动→登录页**（UI+Sound 读盘）和**登录→选角**（Character 4.5GB 解析，虽后台并行但低配机仍可能追不上）。代码已把重根移到后台，但**解析本身仍是主线程单线程**（[ImgSource.cpp:367-368](../../../Util/Resource/ImgSource.cpp#L367-L368)），这是慢的根源。开 perf_log 后 `ROOT xxx=Nms` 会精确落到哪个根。

### 9.3 变慢时的预案（不慌、有退路）
1. **先量化再优化**：开 perf_log 跑一轮，拿到 `BOOT after_resource` / `ROOT Character=…` / `ROOT Sound=…` 的真实毫秒，别凭体感。
2. **退路 A（秒级回退）**：`nxcache:true` 改回，重启 → 恢复 mmap 快启动。但**注意**：新诊断已坐实 true 会把 1/3 NPC canvas 转全透明（§0），回退等于拿正确性换速度，**不推荐**。
3. **退路 B（保正确又提速，需改码，另立 Plan）**：
   - `Sound` 根拆出启动必需项（只装登录 BGM，其余 lazy）：[ImgSource.cpp:167-176](../../../Util/Resource/ImgSource.cpp#L167-L176) 的 kBootRoots 调整 + `is_lazy` 扩展（[:45-59](../../../Util/Resource/ImgSource.cpp#L45-L59)）。
   - `open_merge` 解析按根并行化（[ImgSource.cpp:367-368](../../../Util/Resource/ImgSource.cpp#L367-L368) 是当前唯一串行点），需配合 `RootTable::bind` 加锁（[:674-677](../../../Util/Resource/ImgSource.cpp#L674-L677)）。
   - 这属于功能改动，须另立 Plan 并经用户确认，本清单只诊断不动码。
4. **体感缓解**：登录→选角的 Character 预热已后台并行 + Wait 弹窗泵帧（[LoginHandlers.cpp:143-163](../../../Net/Handlers/LoginHandlers.cpp#L143-L163)），正常应看到进度条动画而非冻屏；若冻屏说明预热线程异常，查 `LOG(LOG_ERROR)` 与 60s 超时兜底（[:142](../../../Net/Handlers/LoginHandlers.cpp#L142)）。

> 结论：慢是可量化、可定位、可回退的；先用 perf_log 拿到真实数据，再决定是否需要退路 B 的改码优化。

---

## 8. 证据局限声明

- `[源码]`/`[配置/文件系统]` 项本轮已实测，行号可复核。
- `[真机]` 采集本轮**受阻**：7 个 `MapleStory.exe` 运行在更高权限，`Stop-Process -Force` 全部 `Access is denied`，agent 无权结束；登录器还在自动拉起（进程数 8→7→…）。因此**没有重启客户端、没有拿到 boot_perf.log**。
- 本会话实际改动：仅 `xy-config.yaml:64 perf_log: false→true`（UTF-8 无 BOM/LF 保持）；`nxcache:false` 是外部会话已改，`.nxcache` 按 2A 保留未动。
- 所有"会更快/更流畅/会更慢"目前仍是基于代码路径 + 数据量的推断，**不是实测结论**。
- 声明"已部署/已修复"前必须按 §5.3 实时核对 live exe SHA（19:22 基线 `1ce593e0…` 已因登录器更新再次过期，执行时实时重取）。

## 10. 当前状态与下一步（交回用户）

**已完成**：配置 `perf_log=true`、`nxcache=false`（确认）、`.nxcache` 保留、§9 登录慢分析落盘。

**阻塞**：
1. 7 个高权限 `MapleStory.exe` 无法由 agent 结束（`Access is denied`）。
2. 采集需要客户端**完全退出后重启**以加载新配置；登录器会自动拉起，需在登录器层面停掉或由用户手动全关。

**请用户执行**（或授权更高权限方式）：
1. 手动关闭全部游戏实例 + 登录器（或从登录器停止自动拉起）。
2. 确认无 `MapleStory.exe` 后，告诉我"已全关"，我再确认配置并给启动采集指令；
3. 用户启动客户端跑一轮（冷启动→登录→选角→进图→换 3 图），退出后把 `E:\MXD\BeiDou-Client-xy\boot_perf.log` 路径给我（或我直接读）。
4. 我据真实 `BOOT/ROOT/MEM` 数据判定"登录慢"是否成立、慢在哪个根，再决定是否立 Plan 做 §9.3 退路 B 的改码优化。
5. 采集完成后：把 `xy-config.yaml:64` 改回 `false`。

> 若你希望我以其他方式处理高权限进程，请明确授权并说明方式；我不会自行绕过系统权限。

## 11. 真机采集结果（2026-11-29 20:27，实测，非推断）

用户跑了一轮，中途系统卡死、客户端闪退（白屏未响应）。**证据全部到手，结论明确。**

### 11.1 perf 数据（`E:\MXD\BeiDou-Client-xy\boot_perf.log`，两次运行）
| 段 | 实测 | 含义 |
|---|---|---|
| `BOOT resource` | **10.7s / 10.9s** | 启动→登录页要 11 秒 |
| └ `ROOT Map` | **7.8s / 8.0s** | 登录页背景（Map 助手 gather+解析）占 resource 段 73% |
| └ `ROOT Sound` | 2.0s / 2.1s | 音频根 |
| `ROOT Character` | **25.4s / 25.8s** | 选角外观根，后台预热（非阻塞登录，但吃 CPU/内存） |
| `ROOT Mob` | **105.9s** | 进图后预热怪物根，1.1 万 img / 10.8GB |
| `ROOT Npc` | **54.9s** | 预热 NPC 根，1.8 万 img / 1.5GB |
| `MEM privateMB` | **26768.8（26.7GB）** | 私有提交内存，系统总内存 31.4GB |
| `BOOT ui` / `loop_exit` | 第1次 t=60s、第2次 t=232s | 第二次在 230s 才退出（卡死） |

### 11.2 崩溃铁证
- Windows 事件日志：`2026-11-29 20:23:35` Application Error，`MapleStory.exe` / `ntdll.dll`，**异常码 `0xc0000374`（堆损坏）**，出错进程 0x488DC，应用路径 `E:\MXD\BeiDou-Client-xy\MapleStory.exe`。
- `_init_debug.log`：首轮 `init:done` 到 `loop:exit` 相隔约 188 秒（1061936533→1062124052），`connected=0`。

### 11.3 根因（点到面，行号级，逐层确认）
**用户说的"关掉后很慢"完全成立，且已恶化为崩溃。根因不是单点，是三个叠加：**

1. **全量根常驻堆式后端 = 26.7GB 内存**：[ImgSource.h:81-85](../../../Util/Resource/ImgSource.h#L81-L85) 明示 `s_files` 持久持有所有 `img_file` 直到 close，"不支持卸载已加载根（释放即 node 悬垂）"。`ensure_remaining`（[ResourceService.cpp:208](../../../Util/Resource/ResourceService.cpp#L208)）把 Mob(10.8GB)/Npc(1.5GB)/Character(4.5GB) 全部解析进堆 → 26.7GB，逼近 31.4GB 物理内存，系统整体卡死（包括截图工具）。
2. **解析单线程 + 目录 gather 巨量文件**：[ImgSource.cpp:367-368](../../../Util/Resource/ImgSource.cpp#L367-L368) `open_merge` 主线程单线程；Mob 11,063 个 img 逐个解析 = 106 秒，Npc 18,700 个 = 55 秒。
3. **0xc0000374 堆损坏**：与 [ImgSource.h:96-99](../../../Util/Resource/ImgSource.h#L96-L99) 已记载的同类问题一致——node 持有已释放 img_file 缓冲时 `operator bool` 检测不出 → 堆损坏。26.7GB 内存压力 + 后台预热线程与主线程并发（`s_load_mtx` 只护 s_files/RootTable，[ImgSource.cpp:674-677](../../../Util/Resource/ImgSource.cpp#L674-L677)）大幅放大该风险。

**对比 mmap 后端**：同一 87GB 数据走 OS 页缓存可换出冷根（[Configuration.h:1206-1208](../../../Configuration.h#L1206-L1208)），不会 26.7GB 全常驻；但有"1/3 NPC canvas 转全透明"的正确性 bug（§0）。**两条路各有致命问题，必须二选一或改码。**

### 11.4 一次性处置方案（三选一，交用户拍板）

| 方案 | 做法 | 结果 |
|---|---|---|
| **A. 回退 mmap（保速度）** | `xy-config.yaml:75` 改回 `nxcache:true`，重启 | 启动快、内存稳；但 NPC canvas 全透明 bug 回来，**不可接受**（除非只玩不涉及出租车的场景） |
| **B. 堆式后端保正确 + 收窄预热（推荐，需改码）** | ① `ensure_remaining` 不再全量装 Mob/Npc：把 `RootId::Mob`/`Npc` 加入 `is_lazy`（[ImgSource.cpp:45-59](../../../Util/Resource/ImgSource.cpp#L45-L59)），首次进图用到某怪/NPC 时按单 img 懒加载；② `Sound` 移出 boot 或只装登录 BGM；③ Map 助手 gather 剪枝已做，可再查 7.8s 里 SOUND 与 helper 占比 | 内存回到可控（预计 <8GB）、启动/进图流畅、保留"改 .img 立即生效"与 NPC canvas 正确；需改码 + 重新编译 + 真机回归 |
| **C. 只降内存不改码（临时缓解）** | 保持 `nxcache:false`，但把 `ensure_remaining` 完全关掉（改配置做不到，需改码一行） | 不解决 106s Mob 预热；仍会首次进图卡 |

**推荐 B**：它同时解决"慢""卡""闪退""NPC 透明"四个问题，是唯一保正确的路。B 属于功能改动（改 `ImgSource.cpp`），按 skill 门禁我必须另立 Plan、一次性给完整任务分解并经你确认后才动码。

### 11.5 立即状态
- `perf_log=true` **保持开启**（诊断还没结束，且已拿到关键数据；采集告一段落后按门禁改回 `false`）。
- exe SHA 采集期间稳定在 `416bb006…`（19:57），未在本次闪退中被回滚。
- 那 7 个幽灵进程仍在（0 CPU/0 内存/无窗口/live 文件无锁），不影响采集，也不是本次崩溃元凶。

> 结论：不同步已解决（`nxcache:false`），但暴露出堆式后端在全量预热下的结构性缺陷（26.7GB + 单线程 106s + 0xc0000374）。**必须走 B 改码**才能同时满足"流畅 + 不闪退 + 功能正确"。等你拍板 B 后，我出完整 Plan 再实现。
