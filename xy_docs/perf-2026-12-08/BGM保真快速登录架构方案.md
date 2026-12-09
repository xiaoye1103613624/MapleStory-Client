# BGM保真 + 快速进登录页 + Map后台续载 · 架构方案（2026-12-08）· 只读取证未改码

## 用户硬约束
启动BGM不能少；快速到登录页（用户停留几秒输账号）；Map后台续载利用这段时间。

## 三处前提纠偏（子代理Dive Deep，必须先看）
- **A**：启动Map 8s是**helper树**（Back/Obj/Effect/MapHelper/WorldMap），不是5.36G单图——单图从不参与启动，进图按图毫秒级直开。所以"后台续载5.36G"表述不成立，真实收益=省8s helper解析。
- **B**：`ensure(Sound)`只绑经典根，**不绑Sound002**。BGM解析顺序Sound002→Sound→Sound001→Sound2（Audio.cpp:62-80），Newtro BGM在Sound002。保原配置那首必须显式ensure(Sound002)，否则静默回退经典Title。
- **C**：5img是**同一物理目录Data/Map下Back/+Obj/几个文件**，Map与Map001只是同一img_file的两个全局别名（ImgSource.cpp:487-488）。剥离成独立缓存只需直读这几个文件，毫秒级。

## 核心方案：独立5img缓存 + Sound高优先级 + 拆分ready + spin提前放行
### 1. 独立5img缓存（让登录UI不依赖整棵Map helper树）
- 复用现成隔离范式`s_query_files`（ImgSource.h:116-121，注释"绝不重绑全局"），新增持久slot装5img（Back/login.img、UI_login.img、UI_login192.img、Obj/login.img、login192.img）。
- `LoginSkinAssets::map_back_node/map_obj_node`优先返回独立node，fallback全局Map（wz/nx后端全绑）。
- **两处绕过facade的直连必须一并改**：UICharSelect.cpp:262、UICommonCreation.cpp:678。
- 独立img_file持久持有到close()，不重绑全局根 → 不悬垂。

### 2. Sound高优先级 + ready拆分
- `kHeavyRoots`调序：Sound→Sound002→Map（原来Map→Map001→Sound）。Sound2s先就绪。
- ResourceService加 `sound_ready_`/`login_img_ready_`/`map_ready_` 三个atomic。
- spin条件从 `heavy_roots_ready()` 改为 `sound_ready() && login_img_ready()`（~2s放行），Map树后台继续。

### 3. 悬垂防护（严谨论证）
- 悬垂只发生在img_file被**销毁**时，不是"bind同一file两次"。后台续载Map树是一次性open_merge+bind、s_files持久持有到close，不淘汰不重绑 → 登录UI持有Map node也不会因后台续载悬垂。
- 独立缓存是**防御性解耦+让spin能提前放行**，不是修已存在的bug。
- 验证：登录页长停留+反复登录/选角/创角/返回+进图换图，0xc0000374零复现。

### 4. 进图衔接
- ensure_map开头ensure(Map)与后台共用s_load_mtx——Map未ready时主线程拿锁等待（安全阻塞，在fadeout黑罩内），不崩不空。
- 极端快（<8s）点开始：等一根时间（秒级），用户无感。

## 修改文件（10个，行号级）
- ImgSource.h/.cpp：+独立slot+ensure_login_imgs+kHeavyRoots调序+ensure(Sound002)
- ResourceService.h/.cpp：+3个ready atomic+分段store
- MapleStory.cpp:134-137：spin条件改sound&&login_img
- LoginSkinAssets.h/.cpp：+init_fast_cache+访问器优先独立node
- UICharSelect.cpp:262 / UICommonCreation.cpp:678：直连改facade
- Configuration：新增`resource.fast_login` feature flag（默认**关**）

## Feature Flag与灰度
`resource.fast_login=false`默认关→完全现有路径零回归。开启→独立缓存+拆ready+spin提前。灰度：单测→083→192→真机。

## 验证门禁（G1-G5，全部真机未验）
- G1 BGM保真：083经典Title与192 Newtro两条配置登录页均正常，无静默回退（_audio.log确认Sound/Sound002已bind）
- G2 双skin无空纹理：083/192登录/选角/创角四页有图、木牌在位、创角场景在位；192 alias物理存在性需orange-wz补验
- G3 无堆损坏：长停留+反复进出+换图，0xc0000374零复现
- G4 提速：spin由~8s降至~2s（boot_perf [BOOT] spin_until done对比）
- G5 进图衔接：慢盘模拟Map未ready时点开始仍能进图无空图/软锁

## 回滚
- 一级：fast_login=false回原路径
- 二级：摘除ensure_login_imgs让facade永远fallback全局根，退化为"仅Sound调序"部分优化

## 诚实边界
- 未改任何代码/构建/运行。G1-G5全部待验。
- BGM保真(Sound002是否需显式ensure)、192 alias物理存在性、提速数值(~2s估算)、悬垂零复现(源码推理)均未真机验证。
- orange-wz本宿主不可用，192 alias需另验。

## 一句话
用户"BGM不能少+快速进登录页+利用停留时间"的诉求，方案用"独立5img缓存让登录UI脱离Map树 + Sound/Sound002高优先级先就绪 + spin只等sound&&login_img"实现，feature flag默认关保证可回滚。但G1-G5未真机打勾前只是候选方案，不是完成。
