# 083 → 192 从登录整链切换：可行性与实施方案（2026-11-26）

> 状态：**评估交付，未改业务代码**。用户 4 张截图按默认规则视为**当前端实机截图**；本会话未做真机点测（无桌面控制工具），崩溃结论依据当前端 `_create_char.log` + 源码。
> 已止血：`xy-config.yaml:74` 由 `modern` 改回 `classic`（创角页闪退后不再进入）。

## 0. 用户现象与直接根因（逐条，行号级）

| 现象（当前端截图/日志） | 直接根因 | 证据 |
|---|---|---|
| 创角页整体不适配：卡图只露上沿、说明板与卡错位、底部出现两个"反抗者" | 192 `RaceSelect_new` 是 **1024×768 基准**（`Back0/0/0` 1375×1277 等），本端视口恒 **1280×720**（`Configuration.cpp:445-449`、`Constants.h:34-41`）；我改的 `order/35=[1,2,3,4,8,...]` 与 `button/<id>` 图片槽位不是同一套索引 → `UIRaceSelect.cpp:430-446` 用 `class_map[i]`（来自 button 子名）取图、`:500` 用 `class_index[i]`（来自 order）定选中职业，两者错位 → 显示"龙神"却选中别的职业 | orange-wz 实测；`UIRaceSelect.cpp:425/430-446/500` |
| 选龙神弹"暗影双刀 您要选择该职业群吗？" | 同上：`m_dlg` 文案用 `selected_class`，而卡片图/点击热区来自 `class_map`，index 不一致；双刀=8 被排在第 5 位，与显示槽位对不上 | `_create_char.log`: `[RaceSelect] enter creation class=4` 后界面弹 8 的确认框 |
| 确定后角色设置页错乱（树屋场景 + 空紫框 + 女性提示） | page2 读 `Login/CustomizeChar/<key>`（本端已导入）但**场景背景**读 `Map["Obj"]["login.img"]["CustomizeChar"][key]`（`UICommonCreation.cpp:228`），192 的该场景在 `Obj_015.wz`（114MB）里，我当时加载失败**没导入** → `:242` 用空节点造 Sprite；同时 `NewChar/charSet` 192=201×320 vs live=225×377、`avatarSel` 160×17 vs 200×17（`audit-192-login-ui` 实测），布局常量全错 | `UICommonCreation.cpp:228,242,509-538` |
| 输入名称后确认卡死→闪退 | 日志断在 `[Creation] mode=modern class=2001`：`init_modern()` 构造期/发包期空节点解引用 + 尺寸错配导致堆损坏 | `_create_char.log` 尾部；无 .dmp，与历史 StatusBar3 `0xC0000374` 同类 |

**结论**：把 192 创角资源硬塞进 083 代码框架必然失败——这不是调几个坐标能修的，是**整套 UI 体系（分辨率基准 + 节点语义 + 布局）不匹配**。

## 1. 整链切换可行性（证据）

### 1.1 本端（083）登录链是写死的 1280×720 绝对坐标体系
- 登录态视口恒 1280×720：`Configuration.cpp:445-449`、`Constants.h:34-41`、`ResolutionTiers.h:30-31`。
- 8 个 UI 类共 ~50+ 处 083 IDA/截图反推的硬编码坐标：
  - `UILogin.cpp:56,80,149,172,181-185,192-198,203,246,259,308,355-356,404-405`
  - `UIWorldSelect.cpp:70-71,124-125,133-162,170-174,195,198-210,216,227,242`
  - `UICharSelect.cpp:153-154,156,166,403`、`.h:82-89`（PAGESIZE=3）
  - `UIRaceSelect.cpp:42-45,56,69-74,274,284-285`、`.h:67-70`
  - `UICommonCreation.cpp:138,509-538,547,737-740`
  - `LoginBackground.cpp:37-38,47-56,93-95,101-102,127,151-160`
- 无全局 UI 缩放因子；`dimension(800,600)` 只是 UIElement 参数，非布局分支（`UICommonCreation.cpp:484-487` 随即改写为 view 尺寸）。

### 1.2 资源后端不能双版本共存
- `ResourceService.cpp:52-135` 单选一个后端 + 单 base + 一次装载；28 个根写回唯一一组 `nl::nx::*`（`RootTable.cpp:34-67`）。
- 业务层全部硬编码同名节点 `nl::nx::UI["Login.img"]`（`UILogin.cpp:76`、`UICharSelect.cpp:162`、`UIRaceSelect.cpp:98/327`、`UICommonCreation.cpp:148`、`LoginBackground.cpp:140/178`）。
- HUD 能切版本是因为用了**异名 img**（`StatusBar.img`/`StatusBar3.img`/`StatusBar2.img`，`UiThemeLayout.cpp:49-121`）；登录链无这种分卷。

### 1.3 192 侧资源/结构差异（orange-wz 实测）
- 192 `UI_000..008.wz` ~647MB PKG1；`Login.img` 在 `UI_001.wz`，21 顶层节点。
- **分辨率基准不同**：192 `Common/frame`=1×1 @ origin(512,384) → 1024×768；live=1280×720 满幅。192 世界页同时有 800×600（`Gateway.img/WorldSelect/backgrnd`）与 1024×768（`backgrnd2/3`）。
- **节点集合差异**：192 独有 `Title_new/mapleID_list/OtpSet/2ndPasswordWarning/copyWaitingQueue/ECard/LoginVer/Membership`；live 独有 `Pincode/ViewAllChar/NoticeScroll1/2/NewCharKnight/NewCharAran/Gender/RaceSelect`。
- **选角页 683 vs 92 个 CANVAS**：192 多 `WorldTransferInfo`（跨服转区）、`EditCharList`、`characterCopy`（角色复制）、`event/<日期>` 横幅——对应**服务端下发字段**，s9 无。
- **世界页多** `waitingQueue`、`SoftKey`(590×320 vs 148×278)、`Burning`。
- **接近同构的两页**：`RaceSelect_new` 344 CANVAS 与 live 同名同尺寸；`CustomizeChar` 208 vs 215、职业 ID 基本重合——这两页是唯一"接近纯资源替换"的部分。
- **192 主程序强加壳**（`job-expansion-192-align/README.md:23-39`：IDA `total_functions=3`），行为/布局逻辑不能静态反编译，只能靠资源节点 + 197 源码 + 本端 s9/Angel 校准。

### 1.4 协议约束
- 服务端是 s9（083）：`CharCreationPackets.h:38-60` 字段顺序明确"以北斗 gms083 为准"；`LoginPackets.h:31-53`（4B hwid）、`SelectCharPackets.h:25-124`。
- 整链切 192 UI **必须保持这些字段不变**；192 的 OTP/排队/跨服转区字段 s9 根本不发，不能显示。

## 2. 判定

| 方案 | 范围 | 可行性 | 关键理由 |
|---|---|---|---|
| **A. 止损回经典五卡**（已做一半） | 回 `classic`，不再碰 modern | **高，立即可用** | 旧页经 W0-W2 修过 P1/P2，发包链源码对齐；192 现代页作为独立项目另立 |
| **B. 只修 modern 创角页（不切登录）** | 导入 Obj 场景 + 重做 order/button 映射 + 1280×720 下重排 + crash guard | **中低，且不解决分辨率切换** | 用户已见整体错位；登录页仍 1280×720，现代页 1024×768 基准始终拧着，修完仍可能残留偏位 |
| **C. 从登录整链切 192（用户提议）** | 登录→世界→选角→创角→定制 全 192 风格 + 1024×768 基准 | **中，但是独立大项目（数周级）** | 唯一能让"分辨率不再来回切"的方案，但要改 8-9 个 UI 类 ~50+ 坐标 + 资源后端隔离 + 保持 083 协议；192 exe 加壳使布局证据只能靠资源/197 源码 |

**结论**：用户的判断方向对——**要让新版创角页不别扭，就必须连登录整链一起切**，否则两个分辨率基准永远打架。但这不是"换套 UI"的小活，是一个完整前端移植项目，且必须在"整体 UI 都使用、布局都实现"的前提下做（用户明确要求），否则不做。

## 3. 实施方案（仅当确认走 C 时执行）

### 阶段 0 — 决策与证据门槛
1. **【已定 2026-11-26】分辨率按模式走**：`ui.login_skin=192` → 启动视口 **1024×768**（192 `Common/frame` = 1×1 @ origin(512,384)，orange-wz 实测）；`ui.login_skin=083` → 保持 **1280×720**（现状，`Configuration.cpp:445-449`、`Constants.h:34-41`、`ResolutionTiers.h:30-31`）。这是**启动时一次性决定**（资源后端一次装载，不运行时热切）。`LoginBackground.cpp:151-160` 的 frame 名匹配（frame1280/frame1024）随视口基准切换。整个世界页含 800×600/1024×768 双套背景，按当前视口选。
2. 确认服务端仍 s9/083 → 协议字段不动（`CharCreationPackets.h:38-60`）；192 独有业务面板（OTP/排队/跨服）**不实现**（s9 无数据），写显式预留。
3. 192 行为证据：exe 加壳 → 走资源节点 + 197 源码 + 本端 s9/Angel 校准，必要时内存 dump 后再 REA；禁止凭截图猜坐标（截图只作布局校准兜底，落 `notes/layout-*.json`）。

### 阶段 1 — 资源隔离（关键工程决策）
4. 不能覆盖现有 `Login.img`（classic 还要用）。采用 HUD 同款**异名分卷**思路：把 192 的 `Login.img` 及依赖以**新根名**装载（如 `Login192.img`/`Gateway192.img`/`Logo192.img`），需改 `ResourceService`/`RootTable` 增加一个"第二资源命名空间"或独立的 `nl::nx::ui192` 根；否则只能整包替换 + classic 整体失效。
   - 192 零 IV → GMS IV 必须 `batch_convert_key(verify:true)` + `--resource-probe` + 短启（AGENTS.md §3.1）。
   - 192 `Obj/login.img` 的 27 个 ~100MB wz 里需定位具体包号后再导场景背景（上次 Obj_015 加载失败，改用服务端 `Map.wz/Obj/login.img.xml` 或分包逐个 `find_node`）。

### 阶段 2 — UI 类改造（8-9 个，~50+ 坐标）
5. `UILogin`/`UIWorldSelect`/`UICharSelect`：按 192 资源节点重建（新节点名 `Title_new/OtpSet/...`，新坐标基准 1024×768）；删/置灰 s9 无数据的面板（OTP、排队、跨服转区）。
6. `UIRaceSelect`：走 `RaceSelect_new`，`SELECTED_LIST` 35→192（`.h:68`），修正 `order` 与 `button` 索引同源（根除"龙神弹双刀"）；保留五职业白名单。
7. `UICommonCreation`：导入 `CustomizeChar` 场景背景 + 按 192 `charSet 201×320`/`avatarSel 160×17` 重排九行；`UICommonCreation.cpp:228/242` 空节点守护（防闪退）。
8. `LoginBackground`：frame 名 1280→1024（`LoginBackground.cpp:151-160`）、相机 step 常量重算（`:37-56,93-102`）。

### 阶段 3 — 配置与回滚
9. `ui.theme` 现只管 HUD（`UiTheme.cpp:107-117`）；新增 `ui.login_skin=083|192` 整链开关，且**必须在启动时选定**（资源后端一次装载，不能运行时热切）。
10. classic 资源与代码保留，192 失效时一键回退。

### 阶段 4 — 验证门禁（用户明确"整体 UI 都要使用、布局也要实现"）
11. 逐页真机截图（当前端）：登录→世界→选角→创角页1→页2→发包建角→进游戏；每页对照 192 原生布局做 Layout Contract + PASS/FAIL。
12. 192 独有字段（OTP/排队/跨服）必须在 UI 上隐藏或显式"不可用"，不得空白。
13. 构建 EXIT=0 + live SHA 实时核对 + 无 0xC0000374。

## 4. 用户决策记录（2026-11-26）
1. 分辨率：**按模式走**——192 模式启动即 1024×768，083 模式保持 1280×720（用户明确）。已写入阶段 0。
2. 职业谱系：**192 是 30 职业**（`order/192`：1,8,13,15,27,25,1000,24,23,22,21,20,19,3,4,5,7,10,16,2,9,0,6,14,11,12,18,1001,1002,1003），不是 6 个。**全部职业都要在书架显示**，已闭环的 5 个（冒险家/骑士团/战神/龙神/双刀）可选，其余 **25 个用 192 现成的 `buttonDisabled/<id>` 置灰占位**（32 个禁用态槽齐全，代码 `UIRaceSelect.cpp:437-438` 已在读）。不做完整链路但要有占位，不隐藏。
3. 整链切换：确认走 C（独立项目）；先 A 止损（已做）。

## 5. 仍待拍板

1. 资源隔离方式：**新增 `ui192` 命名空间（两套共存，可来回切；工程量大）** vs **整包替换（192 生效则 083 失效；简单）**？推荐前者（用户要"083 保持现状、192 按 192"，天然需要两套共存）。
2. 192 独有但 s9 无数据的面板（OTP/排队/跨服转区）:**隐藏** 还是 **置灰显示"暂未开放"**？推荐置灰（与职业占位一致）。
3. 目标工期：整链 ~8-9 UI 类 / 50+ 坐标 / 资源隔离，数周级；是否现在启动？

> 回"按推荐执行"= ui192 命名空间共存 + 192 独有面板置灰 + 现在启动 C，我再出逐波次可执行 Plan。本轮不改代码。
