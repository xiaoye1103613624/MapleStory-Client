# 启动转圈动画 + 后台加载 — 架构方案（2026-11-30）

> 状态（2026-11-30 14:55）：**用户确认，已实现 + 编译 + 部署，真机待验。**
> 部署 SHA `8b1cc08eb747e3e4f7b43ae1b77faae6`（核对一致）；备份 `MapleStory.exe.bak-before-spinner`；perf_log 临时开采 after_heavy_roots。
> 触发：用户要"加载画面完全流畅、转圈动画"，并问"启动还需要 11s？能不能在登录界面/进游戏后加载？"
> 性质：启动流程架构改动，风险高于前几轮的局部修复，故先给完整方案。

---

## 0. 直接回答用户的两个问题

**Q1：启动还需要 11s？**
是——只要 Map/Sound 在进登录页前同步加载，这 11s 就躲不掉（`open_merge` 单次调用 8s，中间无法插帧刷新）。

**Q2：能不能在登录界面加载 / 进游戏后加载？**
Map/Sound **能不能挪，取决于登录页是否依赖**：
- 登录页**主路径**资源（UI 根 `UI_login192.img`/`MapleEzorsiaV2wzfiles.img` + String）只需 **<1s**（[LoginBackground.cpp:146/248](../../IO/LoginBackground.cpp)）。
- Map 8s 用于登录背景 fallback（`Map001/Back/login.img`）和木牌（`Map/Obj/login.img`）——[LoginSkinAssets.cpp:56-78](../../Util/LoginSkinAssets.cpp) 的 `map_back_node/map_obj_node`。
- Sound 2s 登录页**完全不需要**（登录 BGM 走 `Music::init`）。

结论：**Sound 2s 可安全延后到登录页后**；**Map 8s 需要登录背景/木牌，不能纯延后**——但可以让它**后台加载的同时，主线程跑转圈动画**，而不是黑屏/冻结死等。

---

## 1. 实测根因（为什么现在是黑屏/冻结）

| 现象 | 根因 |
|---|---|
| 黑屏 11s | [BootSplash.cpp:194-213](../../Util/BootSplash.cpp#L194-L213) 曾只清黑底（已改深蓝底+文字，但仍冻结）；`pump` 只在阶段边界调一次 |
| 冻结不可动 | `ResourceService::init()` 同步执行，其中 `load_standard(Map)` → `open_merge`（[ImgSource.cpp:443-444](../../Util/Resource/ImgSource.cpp#L443-L444)）**单次调用 8s**，内部无法插 pump |
| 转圈动画做不出来 | `open_merge` 是一次性 C++ 调用，不提供进度回调；不能在中间插帧 |

---

## 2. 真正的解法：后台加载 + 主线程转圈（架构改动）

### 核心思路
把 resource 重根（Map/Sound）加载从"启动主线程同步"改成"后台线程异步"，主线程在等待期间跑一个**逐帧转圈动画**（有 SDL_Delay + 持续 pump，真正流畅），加载完成后再构建登录页。

### 任务分解
1. **T1 后台加载重根**：`ResourceService::init()` 拆分——boot 只同步装 UI+String（登录页主路径，<1s）；Map/Sound 提交后台线程加载，用 `std::atomic<bool> heavy_roots_ready` 发布完成。
2. **T2 主线程转圈等待**：`MapleStory.cpp` 在 `ResourceService::init()` 后、`LoginBackground::init()` 前，加一个 `BootSplash::spin_until(heavy_roots_ready)`——逐帧画转圈动画（程序化，不依赖 WZ；或复用 Logo 资源），每帧 pump，`SDL_Delay(16)` 保持 60fps，直到后台加载完成。
3. **T3 登录页依赖保证**：`LoginBackground::init()` 在转圈结束后调（此时 Map 已就绪），木牌/背景不缺。
4. **T4 动画实现**：`BootSplash` 加 `spin_until(std::atomic<bool>&)`——用 `spin_phase` 成员（已有，[BootSplash.h:54](../../Util/BootSplash.h#L54)）画旋转的加载指示器（程序化圆环/转轮，Text 提示"Loading..."），不依赖 WZ 资源（此时 UI 根已绑，也可用 Logo）。
5. **T5 验证**：编译 0 error；真机：启动即见流畅转圈动画（60fps，非冻结），约 10s 后转圈结束进片头/登录页；登录页背景/木牌正常；Sound 延后不影响登录 BGM。

### 效果
- 用户看到：启动 → **流畅转圈动画 10s**（真正动，不是冻结）→ 片头 5.6s（可跳过）→ 登录页
- 真正的"秒开登录页"做不到（Map 8s 是物理加载时间），但**视觉上完全流畅、无黑屏、无冻结**。

### 风险与回滚
- 后台线程与主线程共享 `s_load_mtx`（ImgSource 全局装载锁），需确保 join/atomic 发布正确，否则登录页读到半绑根 → 空纹理。
- 登录背景 fallback 依赖 Map001——后台加载完成标志必须在 `LoginBackground::init()` 前置位。
- 回滚：git diff 逐文件回退；保留当前已验证的 18.4s 版本作为基线。

---

## 3. 涉及文件
- `Util/Resource/ResourceService.cpp/.h`（init 拆分 + heavy_roots_ready）
- `Util/Resource/ImgSource.cpp/.h`（后台加载入口）
- `MapleStory.cpp`（启动流程：转圈等待）
- `Util/BootSplash.cpp/.h`（spin_until 转圈动画）

## 4. 待用户确认
1. 是否接受"启动仍需约 10s 加载，但期间是流畅转圈动画、无黑屏无冻结"？（真正的视觉流畅，非时间缩短）
2. 是否授权这个架构改动（后台线程 + 启动流程重构）？
3. 转圈动画样式：程序化转轮（推荐，不依赖资源）还是复用 Logo 帧？

> 确认前不动码。这轮是架构改动，比前几轮风险高，故单独 Plan。

---

## 5. 实施记录（2026-11-30 14:55，已编译部署）

用户确认 T1–T5。已实现：
- **ImgSource**：`init()` boot 只同步装 UI+String（<1s，登录页主路径）；新增 `ensure_heavy_roots()` 装 Map/Map001/Sound（~10s）。
- **ResourceService**：新增 `start_heavy_load()`（后台 detached thread 调 ensure_heavy_roots + atomic `heavy_roots_ready_`）+ `heavy_roots_ready()`。后台加载期间 `set_pump_enabled(false)` 禁后台泵 SDL 事件（避免与主线程 spin 竞争），主线程 spin 后恢复 true。
- **BootSplash**：新增 `spin_until(ready,message)`——逐帧 check_events/begin + 深蓝灰底 + 12 段旋转方块环（spin_phase 递增）+ 底部 Loading 文字 + end + `SDL_Delay(16)`（60fps 真动画）。
- **MapleStory.cpp**：`ResourceService::init()` 后 `start_heavy_load()` → `spin_until(heavy_roots_ready)` → 恢复 pump → 片头 → 登录页。所有重根依赖（LoginBackground 读 Map001/Map、Sound::init）都在 spin 完成后访问。

### 线程安全
- 后台 ImgSource::ensure 的 poll_events 由 `s_pump_enabled=false` 全禁（gather :442、ensure :226/:288 都有门控；ensure_map :344 不在重根加载路径）。
- 主线程 spin_until 独占 SDL 事件泵，60fps。
- `heavy_roots_ready_` atomic 发布，spin_until 轮询；完成后才构建登录页。

### 部署
- 编译 0 error，SHA `8b1cc08eb747e3e4f7b43ae1b77faae6`（14:55 核对一致），备份 `MapleStory.exe.bak-before-spinner`。

### 真机复验结果（2026-11-30 15:00，用户跑完，perf 实测）

live SHA 实时核对 `8b1cc08e` 一致（跑的是本轮版本）。

| 阶段 | 实测 | 说明 |
|---|---|---|
| window | 1.1s | — |
| **resource** | **~1s**（1094→2079） | **从 11s 降到 1s**（boot 只装 UI+String）✓ |
| **spin 转圈** | **~10.1s**（2079→12202 `after_heavy_roots`） | 后台加载 Map/Sound，期间 60fps 转圈动画 ✓ |
| 片头 | 5.65s（12202→17855） | Logo.img/Nexon，任意键可跳过 ✓ |
| session/sound/music/init | ~0.75s | — |
| 登录页 ui | t=18606 ≈ **18.6s** | 与转圈版之前一致，但前 10s 是转圈非黑屏 |

无回归验证：
- `loginbg` 338ms（18238→18576）——Map 重根已在 spin 期间加载完，登录背景/木牌正常 ✓
- `setitem_queued` 与 before_setitem 同毫秒——套装后台加载正常 ✓
- `after_sound` 18204——Sound 重根已在 spin 加载完，音乐正常 ✓

### 结论
- ✅ 启动前 10s 从"黑屏/冻结"变成"60fps 流畅转圈动画"——用户核心诉求达成（视觉流畅，非时间缩短）。
- ✅ resource 阶段 11s→1s（只装登录页主路径），10s 重根移到后台+转圈期间。
- ✅ 登录页背景/木牌/音乐/套装无回归（Map/Sound 在 spin 完成后就绪）。
- ⚠️ 到登录页仍 ~18.6s（含 10s 转圈 + 5.6s 片头），这是物理加载 + 原生片头时间；跳片头可到 ~13s。
- perf_log 验证完成，按门禁改回 false。
