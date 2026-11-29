# 资源生命周期全流程审计与 nxcache 移除评估（2026-11-25）

## 结论摘要
- 本端**已有**真正的按需映射后端（`NxBackend`：mmap + lazy decode，`Backends.h:59-73`），但它读的是 `.nx` 快照；快照导致数据更新不一致。
- `nxcache` 的不一致有 **4 个确定机制**（见 §3），其中 Map 分支**完全没有 mtime 检测**。
- 纯堆式 `.img` 后端（无快照、直接读源文件）实测启动 **~40s**（resource 10s + setitem 26s），比 nxcache 的 ~1.5s 慢一个数量级；慢的主因已定位且**可修**。
- 建议路径：移除 nxcache（读实时 .img，从根上消除不一致）+ 修复堆式启动的两处瓶颈 + 可选上真正的单文件按需打开。

## 1. 生命周期全流程（逐层行号）

### 1.1 定位（ResourceLocator）
- `Util/Resource/ResourceLocator.cpp:60-106` `candidates()`：优先级 `XY_DATA_DIR` → `data.dir` → exe 目录 → exe/Data → 父目录 → cwd。
- `:110+` `locate(wanted)`：对每个候选目录跑 `make_backends()`（`Backends.cpp:77-86`，顺序 Wz→Nx→Img）的 `probe()` 自省打分。

### 1.2 后端选择与初始化（ResourceService / Backends）
- `MapleStory.cpp:117-133`：`ResourceService::get().init()` → `prewarm_game_roots()`。
- `ResourceService.cpp:58-74`：`init()` 幂等（`if (backend_) return`，:54-56）；按 `data.format` 选 `WzBackend/NxBackend/ImgBackend`。
- `Backends.cpp:160-187` `ImgBackend::open()`：**分叉点**——`resource.nxcache=true` → `ImgFiles::init()`（派生 .nx + mmap）；否则 → `ImgSource::init()`（堆式直读）。
- `Backends.cpp:189-209`：`root(id)` / `close()` / `requires_preload()` 都随 `via_cache_` 分叉。

### 1.3 根绑定（RootTable）
- `RootTable.cpp:36-69` `slots()`：28 个 `nl::nx::*` 全局节点的地址数组。
- `:72-90` `bind/root`：后端在 `open()`（mmap）或 `ensure()`（堆式）时把根写进这些全局变量 → 上千处业务代码零改动。

### 1.4 运行时读取
- 业务层统一 `nl::nx::Character[...]`，不感知后端。
- mmap 后端：`nl::nx::load_all()` 一次映射，节点/bitmap 懒解码（`Backends.h:70-72` caps lazy_nodes/lazy_bitmap=true）。
- 堆式后端：`ImgSource::ensure(id)` → `load_standard()`（:423-435）→ `gather()`（:322-421）读整根 `.img` → `open_merge()` → `bind()`；node 生命周期绑定 `s_files` 中的 `img_file`（:81-85 注释：释放即悬垂）。

### 1.5 数据更新路径
- **没有任何运行时热重载**：全仓 `reload` 只命中 `Configuration::reload_if_changed()`（`MapleStory.cpp:267`），只刷配置项不重绑资源。
- 数据变更只能：改 live `.img`（或 `.nxcache/*.nx`）→ **重启客户端**。
- mmap 路径重启时由 `ImgFiles::init()` 决定是否重建快照；堆式路径重启时直接读新 `.img`（无快照、天然一致）。

## 2. 192 端"按需映射"到底是什么
- 192 是 382 个 PKG1 `.wz` + 0 个散装 `.img`：少量带索引大容器，OS map 后按需取页。
- 本端 `NxBackend` 是同构方案（PKG4 `.nx` + lazy decode）；差异只在"容器从哪来"：192 随包分发，本端从 `.img` 现场派生（`.nxcache`）——**派生快照正是不一致的根源**。

## 3. nxcache 数据不一致的 4 个确定机制
1. **删除检测缺失**（ `ImgFiles.cpp:273-300`）：非 Map 根仅当某 `.img` 的 mtime > `.nx` mtime 才重建；被**删除**的 `.img` 不出现在 gather 结果里 → 不触发重建 → 旧节点残留在快照里。
2. **Map 根完全无 mtime 检测**（`:377-412`）：`Map001.nx`/`Map.nx`/`Map002.nx` 只用 `nx_is_complete()`（只查 PKG4 头/表完整性，`:81-159`），**不比对任何源 mtime** → 地图/登录背景改了永不重建。
3. **顶层散装 img 同样只查完整性**（`:410+`）：smap/zmap/StandardPDD 等无 mtime 检测。
4. **mmap 绑定不可变**（`nx.cpp:28-76`、`ResourceService.cpp:54-56`）：快照在 `open()` 固定，运行中改 `.nx`/`.img` 都不会被已绑定节点看到，必须重启。

净效果：改了 `.img` 后，有的根会重建（非 Map 且 mtime 变新）、有的不会（Map / 删除文件）→ **同一个客户端里部分数据新、部分旧**，即用户报告的"数据不一致"。

## 4. 移除 nxcache 的代价实测（配置 `nxcache:false`，优化 exe）
- 启动到 `init:done`：**42,744 / 44,893 / 39,595 ms**（3 次）。
- 分阶段：resource **10,119ms**，setitem **25,956ms**，ui 556ms。
- 对比 nxcache：resource 143ms / setitem 2ms / 总计 ~1.5s。

### 4.1 两处瓶颈的可修性
- **setitem 26s**：`SetItemData::load_from_wz()`（`SetItemData.cpp:39-48`）启动时访问 `root(Etc)` → `ImgSource::ensure(Etc)` 被 `s_load_mtx`（`ImgSource.cpp:677`）阻塞；该锁被后台 `ensure_remaining()`（`ResourceService.cpp:173-222`）逐根串行持有。修法：启动阶段先把 Etc 加入 boot 根 / 或让 setitem 在 `game_roots_ready` 后再读 / 或临时无锁读 Etc。
- **resource 10s**：`gather()`（`ImgSource.cpp:322-421`）并行读整根 `.img`（Character 63,673 个）并 `open_merge`；属整根加载的固有成本，需改为真正的**单文件按需打开**才能降。

## 5. 方案评估

| 方案 | 一致性 | 启动 | 改动量 | 风险 |
|---|---|---|---|---|
| A. 仅移除 nxcache（纯堆式现状） | ✅ 读实时 .img，无快照 | ❌ ~40s | 极小（关开关） | 启动慢；内存基线高 |
| B. A + 修 setitem 锁竞争 | ✅ | ~14s（去掉26s） | 小（1 处启动顺序） | 低 |
| C. B + 单文件按需打开（真 192 式） | ✅ | 接近 nxcache | 大（改 img_file 解析/节点解析路径） | 高（node 生命周期/悬垂风险） |
| D. 保留 nxcache 但修 4 个不一致机制 | ⚠️ 缓解非根治 | ✅ ~1.5s | 中（mtime 覆盖 Map/删除检测/清单） | 中；快照本质仍在 |

## 6. 建议
用户诉求是"移除 nxcache、消除不一致" → 走 **A→B**，先拿到一致性，再用 B 把启动从 40s 压到可接受；如果仍嫌慢再评估 C。D 与"移除"诉求相悖，不推荐。

## 7. 方案 C 可行性复核（2026-11-25 追加，结论：当前架构下不可安全实施）

用户选 C（真 192 式单文件按需映射）后，对 `nl::node` 内部做了针对性复核，**否决 C**，理由全是硬约束：

1. **node 是裸指针对**：`node.hpp:135-136` `data const* m_data; _file_data const* m_file;`；`node.hpp:62-64` 明示 file 被删后 node 静默失效（operator bool 检测不出）。
2. **懒子节点无挂载点**：`node.cpp:262-280` `get_child()` 只有两条路径——`m_file->wz->find_child()`（需整包已解析进 parser）或 `node_table` 二分（需整根已 open_merge）。要"按名取时再单文件打开"须改写 get_child 并让虚拟根持有目录解析上下文，等于重写 nlnx 核心。
3. **位图解码要求 file 常驻**：`node.cpp:328-339` `to_bitmap()` 返回 `{owner(wz_file*), bitmap_id,...}`，`resolve_bitmap()` 依赖该 owner 在**绘制时仍存活**；任意 LRU 淘汰都可能让正在绘制的 node 悬垂 → 历史实证 `0xc0000374` 堆损坏（`ImgSource.h:95-99` 已因同类问题拆出 s_query_files，明确"绝不重绑/淘汰渲染持有 file"）。
4. **135 个调用点零改动是硬要求**：`nl::nx::*` 的使用遍布全仓，虚拟节点方案必须完全兼容 `operator[]/begin/end/to_bitmap`；任何语义偏差都会静默出错。
5. **"删除 file = node 失效"与"按需淘汰"根本冲突**：真按需映射的前提是能安全换出 file，而本 node 模型做不到（这正是 192 用 OS mmap 而不是用户态 LRU 的原因——mmap 页换出由 OS 保证指针仍有效）。

**替代**：用 OS mmap 达到同等效果且零悬垂风险 —— 即 .nxcache 的 mmap 路径（`Backends.h:59-73`）。它与 192 同构，唯一缺陷是"派生快照"的不一致（§3）。因此正确方向是 **D+**：保留 mmap 容器，但把 §3 的 4 个不一致机制修成"清单完备 + 内容哈希校验 + Map/删除检测"，而不是回到堆式或改写 nlnx。

## 8. 验收声明
- 4 个不一致机制、生命周期行号、40s/1.5s 启动数据均为本轮实测/实读。
- C 的否决基于 `node.hpp`/`node.cpp`/`ImgSource.h` 实读代码；未做实际改写尝试（避免引入不可控风险）。
- 方案 B/D+ 的效果为推断，**未实现、未验收**。
- 真机 `!item` 与名字显示仍未验收。
