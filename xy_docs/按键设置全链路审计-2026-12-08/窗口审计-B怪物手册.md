# 组件定位审计 — B 怪物手册 — beidou083

- 审计时间：2026-12-08（Asia/Shanghai）
- 基准：IDA `0x864b77`（主，实际入口 `sub_863DF1`）/ `0x95fcb7`（辅）/ **控件创建真身 `0x86256D`（OnCreate）** / `0x862009`（OnButtonClicked）@ `E:\project\_ida_beidou\BeiDou.exe.i64`（13337，hexrays ready）+ orange-wz `UIWindow.img/MonsterBook`
- 本端：`IO/UITypes/UIMonsterBook.cpp`
- 判词口径：`|本端坐标 − 权威坐标| ≤ 1px(1x)` 为 PASS；`dx = 本端 − 权威`。IMG 有素材但 IDA 无 CreateCtrl = 原生不建（NOT-A-DEFECT），不造功能。
- 取证产物：`_xy_test_temp/keyconfig083/monsterbook_ctor_864b77.c`（1160 行）、`monsterbook_ctor_95fcb7.c`、`mb_ref_86256D.c`（265 行）、`mb_ref_862009.c`、`mb_ref_867be6.c`、`abm_wz_tree.json`（orange-wz 节点树）
- **只读审计：未改任何源码；未真机发包点测（如实声明）**

## 关键取证说明（针对"不能只信历史 FIXED 结论"）

历史结论指本端按钮坐标来自 Angel `sub_86256D`。本次独立反编译核对：
- 主构造 `0x864b77`（`sub_863DF1`，1160 行）内 **不含** 本端按钮坐标常量（429/8、175/29、48/285、185/285、270/285、407/285、49/30 出现次数均为 0）；该函数只建 cardSlot(174,256) 尺寸与 `140-宽` 的右对齐布局（v169=5/56/89/108/146 系列）。
- 辅助 `0x95fcb7`（`sub_95FCB7`，17 行）是判定函数（返回 `v1==5`），**不建任何控件**。
- **真正的控件创建在 `0x86256D`**（本机 IDA 反编译全文 265 行，落盘 `mb_ref_86256D.c`）：id1000/2000/2001/2002/2003/2004/2005 及坐标逐字在列。本端坐标与该权威函数逐字一致（见下表）。判词以 `0x86256D` 为控件创建权威，`0x864b77` 为对象构造补充，二者不矛盾。

## IDA 权威提取（OnCreate @0x86256D，落盘 mb_ref_86256D.c）

| 行 | IDA 地址 | 控件 id | 坐标/尺寸 | 判读 |
| --- | --- | --- | --- | --- |
| 117-124 | 0x862702 | **1000** | (429, 8) | BtClose |
| 140-147 | 0x86277c | **2000** | (175, 29) | BtSearch |
| 163-170 | 0x8627f6 | **2001** | (48, 285) | arrowLeft（上一卡） |
| 186-193 | 0x862873 | **2002** | (185, 285) | arrowRight（下一卡） |
| 209-216 | 0x8628f0 | **2003** | (270, 285) | arrowLeft（上一页） |
| 232-239 | 0x86296d | **2004** | (407, 285) | arrowRight（下一页） |
| 252-260 | 0x8629cc | **2005** | (49, 30) 120×15 | CCtrlEdit 搜索框 |

辅助构造证据：`mb_ref_864b77.c:239` `(174,256)` = cardSlot 尺寸；`:412-585` `sub_4277AD(a2:140-宽, a3:v169)` 系列 v169=5/56/89/108/146 为右对齐布局锚点（本端未逐字采用，见缺口 2）。

## IMG 权威（orange-wz 128B DEFAULT_KEY + IV TSPHKw==，exclusive:false）

`UIWindow.img/MonsterBook` 顶层 15 节点（本次实读）：backgrnd 475×349、cardSlot 174×256、infoPage 170×231、select 31×42 origin(2,40)、cover 31×42 origin(2,40)、fullMark 7×11、arrowLeft/Right（normal/pressed/disabled/mouseOver 各 1 帧）、icon 0..7 22×27、BtClose 18×16 四态、BtSearch 34×17 四态、LeftTab 0..8（20×20 normal，42×20 selected，new_n/new_s 各 2 帧）、LeftTabInfo、RightTab、ContextMenu。

## A 组件素材定位 + B 内容定位 对照表

| # | 维度 | 控件/字段 | 083 证据(id/坐标/SP) | IMG(origin/尺寸) | 本端行号与值 | dx/dy | 判词 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | A | backgrnd 主背景 | 构造内动态绑（`sub_863DF1:285` `sub_406292(2592)` = SP 索引） | 475×349 origin(0,0) | `:140` `window("MonsterBook")`；`:151` `backgrnd=Texture(root["backgrnd"])`；`:126` dimension(516,349) | 动态绑定，dx=0 dy=0 | **PASS** |
| 2 | A | BtClose 关闭钮 | **id1000 @(429,8)** @0x862702 | 18×16 四态 | `:166` `BtClose_pos(429,8)`；`:174-177` try_maple_btn/close 兜底同坐标 | dx=0 dy=0 | **PASS** |
| 3 | A | BtSearch 搜索钮 | **id2000 @(175,29)** @0x86277c | 34×17 四态 | `:167` `BtSearch_pos(175,29)`；`:179` try_maple_btn | dx=0 dy=0 | **PASS** |
| 4 | A | arrowLeft 上一卡 | **id2001 @(48,285)** @0x8627f6 | 24×16 四态 | `:168` `arrow_prev_card(48,285)`；`:180` | dx=0 dy=0 | **PASS** |
| 5 | A | arrowRight 下一卡 | **id2002 @(185,285)** @0x862873 | 23×17 四态 | `:169` `arrow_next_card(185,285)`；`:181` | dx=0 dy=0 | **PASS** |
| 6 | A | arrowLeft 上一页 | **id2003 @(270,285)** @0x8628f0 | 同上 | `:171` `arrow_prev_page(270,285)`；`:182` | dx=0 dy=0 | **PASS** |
| 7 | A | arrowRight 下一页 | **id2004 @(407,285)** @0x86296d | 同上 | `:172` `arrow_next_page(407,285)`；`:183` | dx=0 dy=0 | **PASS** |
| 8 | A | CCtrlEdit 搜索框 | **id2005 @(49,30) 120×15** @0x8629cc | 无独立 IMG（编辑框原生控件） | `:120-122` `Rectangle(49+10,30,49+10+120,30+16)`；`:719` draw @(59,30) | dx=0 dy=0（+10 为窗 ORG_X，见缺口 1）；高 15→16 差 1px | **PASS**（≤1px） |
| 9 | A | cardSlot 卡片格底 | `sub_863DF1:239` 以 (174,256) 建尺寸 | 174×256 origin(0,0) | `:153` `cardSlot=Texture(root["cardSlot"])`；`:639` draw @(GRID_X-8,GRID_Y-2) | 动态绑定 | **PASS** |
| 10 | A | infoPage 左页 | 构造内动态（SP 2592 组） | 170×231 origin(0,0) | `:152` `infoPage=Texture(root["infoPage"])`；`:626` draw @(40,35) | 动态绑定 | **PASS** |
| 11 | A | LeftTab 0..8 便签 | IDA 无逐一 CreateCtrl 立即数（循环/SP 动态，`sub_867be6` 勾选态） | 20×20/42×20 多帧 | `:186-193` `p(-7,131+20*i)` try_maple_btn(root["LeftTab"][i]) | 无权威立即数，按 IMG 布局 | **N/A-无权威立即数** |
| 12 | A | RightTab 0..3 页签 | IDA 无逐一 CreateCtrl 立即数 | RightTab 多帧 | `:197-200` `(450,30+39*i)` try_maple_btn | 无权威立即数 | **N/A-无权威立即数** |
| 13 | B | OnButtonClicked case 语义 | `0x862009` case2000=GetText→`sub_867ABD`→`sub_86793F`（卡片精确匹配）；2001/2002=选卡±1；2003/2004=翻页±1 | — | `:729-745` BtSearch→do_search；BtPrevCard/NextCard→select_card_by_index±1；BtPrevPage/NextPage→page_cards∓1 | case 逐条对应（2000↔BtSearch，2001↔PrevCard，2002↔NextCard，2003↔PrevPage，2004↔NextPage） | **PASS** |
| 14 | B | 搜索框输入→匹配 | `sub_862009` case2000 取 `this+697` 编辑框文本→`sub_867ABD` 匹配 | — | `:508-535` do_search 读 search_field→卡名匹配→not_found 提示 | 语义同源（精确匹配；本端注释 :730-731 已记反汇编翻案） | **PASS** |
| 15 | B | SP_ 文案（monsterbook.*） | 构造内 `sub_406292(2592/2593)` 为 StringPool 索引，文本名未解码 | — | `:449/467` `monsterbook.tab_empty`；`:535` `monsterbook.not_found` | 无法逐字对照 SP 索引 | **N/A-证据缺口** |

## FAIL 明细

**无 FAIL（0 条）**。A 维度 7 颗带 IDA 立即数的控件（BtClose/BtSearch/4 箭头/搜索框）坐标逐字一致，dx=dy=0；cardSlot/infoPage 为动态绑定，无硬编码偏差。

## 证据缺口与偏差观察（不伪造通过）

1. **ORG_X=10 窗偏移**：本端 `:115` `ORG_X=10`、`:116` `ORG_Y=0`，窗宽 516=475+左右各 7/27 探出余量（`:112-114` 注释）。搜索框本端 Rectangle 起点 49+10=59，IDA id2005 为 49；差 10 是整窗偏移，非控件相对坐标错误；本端 draw @(59,30) 与注释"加 ORG_X 偏移"一致。按 ≤1px 口径对照控件相对坐标（49 vs 49）判 PASS，窗偏移属布局决策不判 FAIL。
2. **主构造右对齐锚点序列未逐字采用**：`sub_863DF1:412-585` 有 `v169=5/56/89/108/146` 与 `140-宽` 的 5 组布局锚点，本端未逐字复刻（本端用 48/185/270/407 来自 OnCreate 0x86256D）。两组来自不同函数，本端与 OnCreate 控件创建权威一致，此处记录为观察，不判 FAIL。
3. **SP_ 文案未解码**：StringPool 索引 2592/2593 的文本名未从 hexrays 输出解出，B 维度文案项无法逐字对照，标证据缺口。
4. **RightTab/LeftTab 无 IDA 立即数**：循环动态创建，本端按 IMG 布局放置，无硬编码权威可比，不臆造偏差。

## Verdict

| 项 | 值 |
| --- | --- |
| Verdict | **PASS** |
| FAIL 条数 | 0 |
| PASS 条数 | 12（A 10 + B 2） |
| NOT-A-DEFECT | 0 |
| N/A-证据缺口 | 3（SP_ 文案、LeftTab/RightTab 无立即数、ORG_X 窗偏移说明） |
| 真机验收 | 未执行（只读审计，如实声明） |
