# 客户端启动速度 + 原生片头 — 一次性完整 Plan（2026-11-30）

> 状态（2026-11-30 13:34）：**用户确认，已实现 + 编译 + 部署，真机待验。**
> 部署 SHA `0a4bb172f0dbfadf31a265b6c942754d`（核对一致）；备份 `MapleStory.exe.bak-before-bootopt-20261130`；perf_log 临时开采集。
> 触发：用户反馈"客户端启动半天黑白屏，一直在加载资源；启动没有播放原生动画（可按任意键跳过）"。
> 证据：`boot_perf.log` + `_init_debug.log` 实测 + 源码行号；全部 `[源码]`/`[实测]`，非推断。

---

## 0. 启动耗时实测（铁证）

| 阶段 | 实测 | 代码位置 |
|---|---|---|
| window | ~1s | [MapleStory.cpp:92](../../MapleStory.cpp#L92) |
| patch | 0ms | [:107](../../MapleStory.cpp#L107) |
| **resource** | **11 秒** | [:120](../../MapleStory.cpp#L120) ResourceService::init → ImgSource boot 5 根 |
| session/sound/music | ~0.5s | [:139-160](../../MapleStory.cpp#L139-L160) |
| **after_music → ui** | **~24 秒** | [:163-202](../../MapleStory.cpp#L163-L202) |
| **合计** | **~35 秒** | |

黑白屏 = 这 35 秒里 `BootSplash::pump` 虽调用 `check_events/begin/end`，但每阶段之间是同步阻塞的重 I/O，窗口几乎不刷新 → 用户看到卡住的黑/白屏。

---

## 1. 缺口清单（逐条行号级）

### G1【元凶1】resource 11s：boot 同步加载 5 根
- [MapleStory.cpp:120](../../MapleStory.cpp#L120) `ResourceService::init()` → ImgSource::init → boot 根 `UI/Map/Map001/Sound/String`（[ImgSource.cpp:167-176](../../Util/Resource/ImgSource.cpp#L167-L176)）。
- Map 助手 gather 全目录（Map 5.8GB）、Sound 1.4GB 同步读 + open_merge 解析。
- 登录其实只需要 Map001/UI 的登录页几张图 + String；全量 5 根同步阻塞是浪费。

### G2【元凶2】after_music→ui 24s：Etc lazy 根被同步拖入
- [MapleStory.cpp:173](../../MapleStory.cpp#L173) `SetItemData::load_from_wz()` → [SetItemData.cpp:49](../../Data/SetItemData.cpp#L49) `ResourceService::root(Etc)`。
- Etc 是 lazy 根，门面 `root()` 触发 `ensure(Etc)` **同步加载整个 Etc 目录**（大量 img）→ 24s。
- 只是为了读一个 `SetItemInfo.img`，却把整个 Etc 根拖进内存同步解析。

### G3【片头位置错】play_logo 在 35s 之后
- [MapleStory.cpp:200](../../MapleStory.cpp#L200) `BootSplash::play_logo()` 在 `ui` 阶段（LoginBackground::init 之后）。
- 即：先黑/白屏 35 秒 → 才播片头。原生应是**一开窗口就播片头**，资源加载与片头并行。
- 片头本身实现完整（[BootSplash.cpp:205-266](../../Util/BootSplash.cpp#L205-L266)：Logo.img/Nexon 137 帧、任意键跳过、`boot.logo` 开关）——问题只是**调用时机太晚**。
- 配置 `boot.logo` 在 Settings（xy-config.yaml 无显式项，走默认开）。

### G4【pump 不真正刷屏】BootSplash::pump 同步阶段无效
- [BootSplash.cpp:184-203](../../Util/BootSplash.cpp#L184-L203) `pump` 每阶段调 check_events/begin/end，但它是**单次调用**，阶段间重 I/O 时不 pump → 窗口冻结。
- 片头若能提前播（G3），用 `play_logo` 的逐帧循环（有 SDL_Delay）就能持续刷屏，黑/白屏观感消失。

---

## 2. 任务分解（ordered，一次性完成）

### T1 — 片头前置（G3/G4，收益最大）
- 把 `play_logo()` 从 ui 阶段（:200）**提前到 window 之后、resource 之前**（:100 附近）。
- 逻辑：窗口建好 → 立即播 Logo.img/Nexon 片头（任意键跳过）→ 片头播放期间/之后再做 resource 重 I/O。
- 关键依赖：片头需要 UI 根（Logo.img）已绑定。`ui` 根在 boot 5 根里，resource init 才绑。所以要么：
  - (a) 在 resource init 里**先只绑 UI 根**（快速），再播片头，再绑其余 4 根；
  - (b) 片头用 procedural spinner（不依赖 UI 根）先顶住，等 UI 根就绪再播 Logo。
- 推荐 (a)：把 UI 根从 boot 5 根里拆出，init 开头先 ensure(UI)（UI 45 img/399MB，比 5 根快很多），播片头，再 ensure 其余。

### T2 — Etc 同步加载改异步/收窄（G2）
- `SetItemData::load_from_wz` 只需 `SetItemInfo.img`，不该触发整个 Etc 根 ensure。
- 方案：给资源门面加"单 img 查询"接口（类似 P-B 的 `ensure_entity_query`），直接读 `Etc/SetItemInfo.img`；或把 SetItemData 初始化延后到登录页之后（不阻塞启动到登录页）。
- 推荐：延后 SetItemData 加载（它只影响套装 tip，登录页不需要），放到登录成功后/后台线程。

### T3 — resource 5 根收窄（G1）
- boot 只装登录页真正需要的：Map001（登录背景）+ UI（片头/登录UI）+ String（文字）。Map/Sound 延后到后台 prewarm。
- 注意 Map 助手（login.img 木牌）在 Map 根——需保留 Map 的最小登录子集或局部加载，不能整根。

### T4 — 验证门禁
- 编译 0 error；perf_log 采集启动各阶段；真机：启动到登录页时间显著下降（目标 <10s）、片头一开窗口就播且任意键可跳过、无黑白屏卡顿。
- 部署前实时核对 live SHA。

---

## 3. 涉及文件预估
- `MapleStory.cpp`（片头/SetItemData 调用时机）
- `Util/BootSplash.cpp/.h`（片头前置所需的 UI 根依赖处理）
- `Util/Resource/ImgSource.cpp/.h`（UI 根拆分 ensure、单 img 查询）
- `Data/SetItemData.cpp`（延后加载/单 img 读取）
- `Configuration.h`（可能加 boot 相关开关）

## 4. 风险与回滚
- 片头前置需要 Logo.img 资源（live UI 根）在位——需 orange-wz 确认（历史证据说有 137 帧）。
- 延后 SetItemData 需确保套装 tip 在需要时已加载（登录成功后补加载）。
- 回滚：git diff 逐文件回退。

## 5. 待用户确认
1. 是否按 T1–T4 一次性实现？
2. 片头方案选 (a) 拆 UI 根提前播（推荐）还是 (b) procedural spinner 顶住？
3. 是否授权部署 + 真机验证？

> 确认前不动码。所有耗时为实测、缺口为源码证据，优化效果真机未验。

---

## 6. 实施记录（2026-11-30 13:34，已编译部署）

用户确认方案 (a)，一次性实现 T1/T2（T3 boot 根收窄暂缓——Map 木牌依赖 Map 根，强拆会破坏登录页，风险高于收益）：

### 已改
1. **片头前置**（[MapleStory.cpp:128](../../MapleStory.cpp#L128) 附近）：`try_load_nexon + play_logo + clear` 从 ui 阶段（旧 :200）**提前到 resource init 之后**——UI 根已绑（Logo.img 可用），11s 即播片头，不再等 35s。加 `BOOT after_logo` perf 埋点。删旧 :200 调用。
2. **Etc 黑洞根治**（[SetItemData.cpp:45](../../Data/SetItemData.cpp#L45)）：不再 `root(Etc)`（会 ensure 整个 lazy Etc 目录 → 24s），改用新增的 `ResourceService::query_img_file(RootId::Etc,"Etc","SetItemInfo.img")` 直读单文件（[ResourceService.cpp:269](../../Util/Resource/ResourceService.cpp#L269) 附近转发：img 后端走 `ImgSource::ensure_entity_query` 隔离单文件缓存，wz/nx 后端直接索引）。SetItemData 立即把数据拷进 definitions，不长期持有 node ✓。

### 未改（诚实）
- **T3 boot 根收窄暂缓**：Map 根承载登录木牌 `Map["Obj"]["login.img"]`，Sound 虽可延后但收益有限；强拆风险高于收益，保持现状。resource 11s 仍在，但片头前置后用户 11s 就能看到动画（可跳过），黑白屏观感大幅改善。

### 编译/部署
- 0 error，SHA `0a4bb172f0dbfadf31a265b6c942754d`（13:34 核对一致），备份 `MapleStory.exe.bak-before-bootopt-20261130`。
- perf_log 临时开 true 采启动分段；旧 boot_perf.log 已归档。

### 真机复验（待用户，未验不声称修复）
1. 启动到登录页时间（看 `BOOT after_resource`、`after_logo`、`ui` 的 t 值对比旧 35s）。
2. 片头一开窗口后（约 11s）就播、任意键可跳过。
3. 黑白屏时间明显缩短、无卡死。
4. 套装 tooltip 仍正常（验证 SetItemData 单文件查询没丢数据）。
5. 验证后 perf_log 改回 false。

---

## 7. 第二轮真机定位与修复（2026-11-30 14:00，关键纠错）

### 用户反馈
"启动还是先黑屏后白屏、没动画，你确定改造了吗？"——质疑合理。核实：live SHA 一致、after_logo 埋点存在，改造**确实生效但效果为零**。

### 真机 perf 铁证（新采）
- `after_resource` t=13922 → `after_logo` t=19540 = **5.6s** → **片头这次播了**（上一版瞬间返回是因为配置）。
- `before_setitem` t=19757 → `after_setitem` t=42885 = **23.1 秒** ← **黑洞精确定位在 SetItemData**，不是 Etc root、不是 Map/Sound。

### 两个真因（纠错）
1. **没动画真因**：Settings 里 `boot.logo` 是**空值**，`BoolEntry::load()` = `value=="true"`（Configuration.cpp:789）→ 读成 false → `play_logo()` 首行 return。→ **已在 xy-config.yaml 显式写 `boot.logo: true`**（部署级覆盖）；本次真机证实片头已播 5.6s。
2. **23s 黑洞真因**：不是 root(Etc) 整根（单文件查询改动已生效），而是 **SetItemData 解析 625 个 set 节点本身就要 23s**（`for(setnode : root)` × 每节点多次树查找）。我上一版 T2 修错了对象（以为 root(Etc) 是元凶），实则解析本身慢。

### 本轮修复（SHA `ac307b44d8e45bf1fba9df9e12b0af54`）
- **SetItemData 后台异步加载**：[MapleStory.cpp:175](../../MapleStory.cpp#L175) 把 `load_from_wz/load` 包进 detached thread，启动主流程不再等 23s。
- **数据竞争防护**：[SetItemData.h](../../Data/SetItemData.h) `loaded` 改 `std::atomic<bool>`，新增 `is_loaded()`；[SetItemData.cpp:279](../../Data/SetItemData.cpp#L279) `set_of/get` 开头检查 `is_loaded()`，未加载完返回空——后台写 map 期间主线程不读，靠 atomic 发布保证 happens-before，无竞争。
- 影响：套装 tooltip 在加载完成前（约 20s）短暂显示空套装，之后正常；登录页/属性（服务端 0x175 权威）不受影响。

### 预期与待复验
- 启动到登录页 ≈ 14s（resource 12s + 片头可跳过），不再 43s。
- 片头约 12s 播、任意键跳过。
- 套装 tooltip 20s 后正常。
- perf 埋点：`setitem_queued` 应在 before_setitem 后立即出现（不再有 after_setitem 的 23s 阻塞）。
- 真机未验，不声称已修复。

---

## 8. 真机复验结果（2026-11-30 14:11，用户跑完，perf 实测对照）

live SHA 实时核对 `ac307b44` 一致（跑的是本轮版本）。

| 指标 | 修复前（32ce6f8a 诊断版） | 修复后（ac307b44） | 差异 |
|---|---|---|---|
| `BOOT ui`（启动到登录页） | t=43659ms ≈ **43.6s** | t=18442ms ≈ **18.4s** | **快 25.2s（-58%）** |
| `before_setitem → after_setitem` | 19757→42885 = **23.1s 阻塞** | 18137→18137 `setitem_queued` = **0ms** | **黑洞消失** ✓ |
| 片头 `after_resource → after_logo` | 5.6s（上一诊断版已播） | 12227→17857 = **5.6s** | 保持 ✓ |
| `after_logo → ui` | — | 17857→18442 = **0.6s** | 片头后直接进登录页 ✓ |
| `resource` | 11.1s | 11.1s | 未变（T3 boot 收窄暂缓） |

### 逐条结论（源码证据 + 真机数据）
1. **23s 黑洞已消除（真机证实）**：`before_setitem` 与 `setitem_queued` 同毫秒（18137），SetItemData 后台 detached thread 生效（MapleStory.cpp:175），atomic `is_loaded()` 保护无竞争。启动到登录页从 43.6s→18.4s。
2. **片头已播（真机证实）**：after_resource→after_logo = 5.6s（Logo.img/Nexon 137帧×40ms），`boot.logo: true` 配置修复生效。任意键可跳过（跳过则启动到登录页 ≈12.8s）。
3. **剩余耗时大头 = resource 11s**：T3 boot 根收窄暂缓（Map 木牌 `Map["Obj"]["login.img"]` 依赖 Map 根，强拆会破坏登录页）。这是当前最大剩余可优化项，但需单独方案（保留 Map 最小登录子集），不冒然改。

### 验收判定
- ✅ 启动速度提升 58%（43.6s→18.4s）、23s 黑洞消失、片头播放且可跳过——三项核心目标真机达成。
- ⚠️ 仍非"秒开"：11s resource 是剩余瓶颈（登录资源同步加载）；32MB 级 img 首启解析有物理下限。
- perf_log 验证完成后按门禁改回 false。

### 后续可选（未做，需用户拍板）
- T3 resource 收窄：Map 只装登录木牌所需最小 img（需 orange-wz 确认 login.img 依赖），Sound 延后——可再省数秒，但风险高于当前收益，列为可选优化而非必做。
