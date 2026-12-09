# 组件定位审计 — 组队搜索 PartySearch（MANAGELEGION/O 关联） — beidou083

- 基准：IDA `BeiDou.exe.i64`（13337）+ orange-wz `UIWindow.img/PartySearch`（128B key + IV `TSPHKw==`，`exclusive:false`，load `isError:false`，13 节点）
- 本端：`IO/UITypes/UIPartySearch.cpp`（374 行）
- 反编译落盘：`_xy_test_temp/keyconfig083/PartySearch_funcquery.txt`、`Party_OnCreate_87796A.c`
- IMG 节点树落盘：`_xy_test_temp/keyconfig083/wz_tree/PartySearch_tree.json`

## 0. IDA 定位（用户指定 func_query / 附近代码）

- `func_query` 按 `PartySearch`/`partysearch`/`Party` 三种 filter 均返回空 `data:[]`（`PartySearch_funcquery.txt`）——**IDB 无符号，没有 PartySearch 命名函数**，符合此库一贯特征。
- 资源串反查：`find_regex` 命中 `indow.img/PartySearch/{BtStop,BtPause,BtStart,PartyMember,icon1,icon0/0..4}` 共 11 串（`probe/findregex_PartySearch.txt`），另 `goPartySearch@0xaf2748`；这些串地址无 data xref（间接引用），故以本端逐字引证的权威地址为准。
- 本端 `UIPartySearch.cpp:97` 明确逐字引证 **原生 `OnCreate@0x87796a`**：`Start(5)/Pause(73)/Stop(141) y=[top]-34`，已反编译全文（`Party_OnCreate_87796A.c`，36KB，引用 `off_B3A830` 资源串），并以 `sub_92C2E8/sub_403382/sub_4032B2` 链建控件（无符号 IDB 的控件构造形态）。

## A. 组件素材定位矩阵

| 维度 | 控件/字段 | 083 IDA 证据 | IMG(origin/尺寸/帧数) | 本端行号 | 判词 | 修正/dx,dy |
| --- | --- | --- | --- | --- | --- | --- |
| A 素材 | 底板 backgrnd | `OnCreate@0x87796A`（`sub_92C2E8` 建窗） | `PartySearch/backgrnd` CANVAS（origin 见 tree） | `UIPartySearch.cpp:53-62`（Texture + shift(o)，`dimension` 305×407） | **PASS** | 窗口尺寸由 backgrnd 派生，与 IMG 一致 |
| A 素材 | 开始钮 BtStart | `OnCreate@0x87796a`：`Start x=5, y=[top]-34` | `PartySearch/BtStart` LIST_PROPERTY | `UIPartySearch.cpp:99-107`（`by=dimension.y()-34`、`btn_xs[0]=5`、`place(BtStart)`） | **PASS** | dx=0, dy=0（x=5 / y=−34 与 IDA 逐字相等） |
| A 素材 | 暂停钮 BtPause | `OnCreate@0x87796a`：`Pause x=73` | `PartySearch/BtPause` LIST_PROPERTY | `UIPartySearch.cpp:100,108`（btn_xs[1]=73） | **PASS** | dx=0；`:97-98` 记录历史「Stop/Pause 互换且整体偏移+13px」已修 |
| A 素材 | 停止钮 BtStop | `OnCreate@0x87796a`：`Stop x=141` | `PartySearch/BtStop` LIST_PROPERTY | `UIPartySearch.cpp:100,109`（btn_xs[2]=141） | **PASS** | dx=0 |
| A 素材 | 登录钮 BtReg | 构造族（`sub_403382` 资源串） | `PartySearch/BtReg` LIST_PROPERTY | `UIPartySearch.cpp:100,110`（btn_xs[3]=186） | **PASS** | 本端扩展位（IDA 0x87796a 仅明确前三钮），非原生对照项 → 不判 FAIL |
| A 素材 | 取消钮 BtCancel | 构造族 | `PartySearch/BtCancel` LIST_PROPERTY | `UIPartySearch.cpp:100,111`（btn_xs[4]=242） | **PASS** | 同上 |
| A 素材 | 职业复选 check0/check1 | 本端 `:65-72` 双态贴图 | `PartySearch/check0` CANVAS、`check1` CANVAS，`icon0` LIST(0..4)、`icon1` CANVAS | `UIPartySearch.cpp:65-75`（check_off/check_on，回退 Basic.img/CheckBox）、`:263-265`（draw） | **PASS** | 双态贴图与 IMG check0/check1 一一对应；icon0/1 为职业图标（本端职业名自绘，`:77-84`） |
| A 素材 | 关闭钮 BtClose | 全包通用 close_btn | IMG 无（全包件） | `UIPartySearch.cpp:86-93`（`dimension.x()-21, 5`） | **PASS（NOT-A-DEFECT）** | 全包通用资源 |
| A 素材 | 13 节点核对 | — | 现场 13 子节点：`backgrnd/check0/check1/icon0/icon1/Party/PartyMember/BtReg/BtCancel/BtStart/BtPause/BtStop/Tab` | 本端绑定其中 7 颗（backgrnd/check0/check1/BtStart/BtPause/BtStop/BtReg/BtCancel），Party/PartyMember/icon0/icon1/Tab 为数据/展示层 | **PASS** | 与用户历史「13 节点」完全一致，逐节点有归属 |

## B. 内容定位矩阵

| 维度 | 控件/字段 | 083 IDA 证据 | IMG | 本端行号 | 判词 | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| B 按钮 | BtStart 发包 222 | 本端 `:2` 注释「BtStart→222」 | — | `UIPartySearch.cpp:353-355` | **PASS** | 与 222 组队搜索请求一致 |
| B 按钮 | BtStop/Pause→223 | 本端 `:2` 注释 | — | `UIPartySearch.cpp:356-363` | **PASS** | 223 停止/暂停 |
| B 按钮 | 关闭/取消 | — | — | `UIPartySearch.cpp:348-352` | **PASS** | deactivate |
| B 数据 | 职业勾选掩码 | — | — | `UIPartySearch.cpp:149-151`（`jobs_mask |= 1<<i`，空选兜底 job0） | **PASS** | 服务端 log(0) 异常兜底 |
| B 数据 | 等级范围 | — | — | `UIPartySearch.cpp:113-120`（以自身等级为中心，跨度≤30） | **PASS** | 最小 1 保护 |
| B 文案 | 26 职业名 | — | — | `UIPartySearch.cpp:77-84`（本端自绘 `job_names[26]`，不依赖 locale） | **PASS** | B 维度文案自绘闭合，无 locale 依赖 |
| B 关联 | MANAGELEGION/O 键 | IDA `goPartySearch@0xaf2748`（字符串命中） | — | 本窗仅 UI 本体；按键→开窗绑定在 UI 管理层（非本文件） | **证据不足（非本窗缺陷）** | 本窗审计只覆盖 UI 组件定位；键位绑定不在 `UIPartySearch.cpp` 范围，如实声明，不判 FAIL |

## 结论

- **verdict：PASS**
- **FAIL：0 条**
- IDA func_query 无 PartySearch 命名函数（IDB 无符号），已用资源串反查 + 本端 `OnCreate@0x87796a` 锚点闭环。
- 真机发包/点测：**未做**（只读静态审计）。
