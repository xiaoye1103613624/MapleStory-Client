# 组件定位审计 — I 道具 — beidou083

- 审计时间：2026-12-08（Asia/Shanghai）
- 基准：IDA `0x81c6df` @ `E:\project\_ida_beidou\BeiDou.exe.i64`(13337, hexrays ready) + orange-wz `UIWindow.img/Item`
- 本端：`IO/UITypes/UIItemInventory.cpp` / `UIItemInventory.h`
- 判词口径：`|本端 − 权威| ≤ 1px(1x)` = PASS；`dx = 本端 − 权威`。IDA 五组 CreateCtrl 硬坐标可硬比。
- 取证产物：`_xy_test_temp/keyconfig083/I_ctor.c`（IDA 反编译全文 18502B）、`wz_full.json` / `wz_tree_all.py`、`sub_81E3A6` 反编译
- **只读审计：未改任何源码；未真机发包点测（如实声明）**

## IDA 权威提取（sub_81C6C9，落盘 I_ctor.c）

控件创建形态：`(*(...+32))(a1:vtbl, a2:this, a3:控件id, a4/a5:态参数, a6:x, a7:y, …)`。逐组提取：

| 行(I_ctor.c) | IDA 地址 | 实参 (a3=id, a4..a7) | 提取 |
| --- | --- | --- | --- |
| 218-226 | **0x81c978** | `a3=2000, a4=1, a5=3, a6=23, a7=170` | id2000 @ **(23,170)**（槽位/格子系控件） |
| 369-378 | **0x81cccf** | `a3=2001, a4=1, a5=3, a6=152, a7=51` | id2001 @ **(152,51)** |
| 401-408 | **0x81cd74** | `a3=2002, a4=7, a5=266, a6=0, a7=v97` | id2002 @ **(7,266)**（BtCoin，坐标形态 x=7,y=266） |
| 450-457 | **0x81ce69** | `a3=(this+1540)!=0?2005, a4=this+1424-30, a5=6, a6=0` | id2005 @ **(x-30,6)**（右对齐动态） |
| 483-490 | **0x81cf0e** | `a3=2007, a4=495, a5=266, a6=0, a7=v97` | id2007 @ **(495,266)**（BtCashshop） |
| 109 | 0x81c6df | `v3 = *(this+1540)==0` | 折叠/展开态开关（决定 2005/2007 走哪支） |
| 114/121 | 0x81c71c/0x81c6fb | `sub_406276(4499)/(4498)` | StringPool SP_4499/4498（态文本） |
| 387 | 0x81cd0a | `sub_406276(1848)` | SP_1848 |

**结论**：I 构造函数是三窗中唯一带多组硬坐标的，可直接硬比。id2002=(7,266)、id2007=(495,266) 对应本端 BtCoin 与 BtCashshop。

## IMG 权威（orange-wz 128B DEFAULT_KEY + IV TSPHKw==，exclusive:false）

| 节点 | 尺寸 | origin | 帧数/态 |
| --- | --- | --- | --- |
| `Item/backgrnd` | **175×289** | (0,0) | 1 canvas ARGB8888 |
| `Item/FullBackgrnd` | 603×502 | (0,0) | 1 canvas ARGB4444（展开态） |
| `Item/BtCoin/normal/0` | 14×14 | (0,0) | 4 态，mouseOver 4 帧 |
| `Item/BtGather/normal/0` | 12×12 | (6,6) | 4 态各 1 帧 |
| `Item/BtSort/normal/0` | 12×12 | (6,6) | 4 态各 1 帧 |
| `Item/BtFull/normal/0`、`BtSmall/normal/0` | 12×12 | (6,6) | 各 4 态 |
| `Item/BtCashshop/normal/0` | 93×18 | (46,8) | 4 态各 1 帧 |
| `Item/Tab/enabled/0..4` | 27×16/15 | (0,0) | 5 帧；disabled 5 帧 |
| `Item/activeIcon` | 36×36 | (2,2) | 1 canvas |
| `Item/disabled` | 32×32 | (0,0) | 1 canvas |

## A 组件素材定位 + B 内容定位 对照表

| # | 维度 | 控件/字段 | 083 证据(id/坐标/SP) | IMG(origin/尺寸) | 本端行号与值 | dx/dy | 判词 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | A | BtCoin 点券钮 | **0x81cd74 id2002 @ (7,266)** | 14×14 origin(0,0) | `:323` `try_maple_btn(BT_COIN, Item["BtCoin"], Point(7,266))` | dx=0 dy=0 | **PASS** |
| 2 | A | BtCashshop 商城钮 | **0x81cf0e id2007 @ (495,266)** | 93×18 origin(46,8) | `:337` `Point(bg_full_dimensions.x()-113, 266)`；`bg_full_dimensions = FullBackgrnd.get_dimensions()`(`:252`) = **603×502** → 603-113=**490** | **dx=−5, dy=0** | **FAIL** |
| 3 | A | Item/backgrnd 主背景 | 无直接 CreateCtrl（资源加载在别处） | 175×289 origin(0,0) | `:243` `backgrnd = Item["productionBackgrnd"] ?: Item["backgrnd"]`；`:251` 动态 get_dimensions() | 动态绑定权威 | **PASS**（资源同源） |
| 4 | A | BtFull/BtSmall 展开/缩放钮 | **0x81ce69 id2005 @ (x-30, 6)**（右对齐动态，x=this+1424 运行时值） | 12×12 origin(6,6) | `:333-334` `Point(W-47,4)`，W=bg_dimensions.x()=175 → (128,4) | 权威 x 依赖运行时 `this+1424`，非固定值；y: 6 vs 4（dy=−2），但权威 x 不可静态确定 | **N/A-权威动态**（y 差 2px 记录，因 x 不可比不判 FAIL） |
| 5 | A | BtGather/BtSort 整理/排序钮 | IDA 无独立 CreateCtrl（在 SetArrangeButton 分支切换） | 12×12 origin(6,6) | `:335-336` `Point(W-31,4)` → (144,4)；`:1847-1866` set_arrange 按 nState 切 BtGather/BtSort | 4 态齐全，origin(6,6) 与本端 `try_maple_btn` origin 补偿一致 | **PASS**（资源语义层，无硬坐标权威） |
| 6 | A | Tab 页签组 | 无 CreateCtrl 立即数（本端 TwoSpriteButton 自建） | 27×16 origin(0,0)，5 帧 | `:284-285` `TwoSpriteButton(tabplate_dis, tabplate_en, tab_plate_pos(i))`；`:166-168` `tab_plate_pos=(5+i*34,24)` | IDA 无对应硬坐标 | **N/A-无权威立即数** |
| 7 | A | activeIcon 投射物图标 | 无 CreateCtrl 立即数 | 36×36 origin(2,2) | `:259` `projectile = Item["activeIcon"]` | 动态绑定 | **PASS**（资源同源） |
| 8 | B | SetArrangeButton SP_ 语义 | `sub_81E3A6@0x81e3a6`：`SP_1852`(0x81e401) / `SP_1851`(0x81e49b) 分支 | — | `:1849-1852` 注释 Angel 083 `SetArrangeButton(nTI,nState)@0x81e3a6`，nState=0→BtGather(0x7D3)/nState=1→SP_1852=BtSort(0x7D4)；`:1866` `set_active(act)` | SP_1852 与 IDA 0x81e401 对齐；0x7D3/0x7D4 = 2003/2004 | **PASS**（语义层） |
| 9 | B | button_pressed case 语义 | 构造函数无 OnButtonClicked case（见缺口） | — | `:712-737` BT_TAB_* → `change_tab`；`:748-755` BT_GATHER/SORT → `set_sort`；`:760-766` BT_FULL/SMALL → `set_full` | case 语义完整 | **PASS**（语义层） |

## FAIL 明细（1 条）

| 控件 | IDA 权威 | IMG | 本端 | dx/dy | 性质 |
| --- | --- | --- | --- | --- | --- |
| BtCashshop（BT_CASHSHOP） | id2007 @ **(495,266)** @0x81cf0e | 93×18 origin(46,8) | **(490,266)** @`UIItemInventory.cpp:337`（`bg_full_dimensions.x()-113`，FullBackgrnd 实读 603） | **dx=−5, dy=0** | 本端按展开底图宽 603 反推 490，IDA 权威为 495；差 5px 落在 1px 容差外，判 FAIL |

## 证据缺口与偏差观察（不伪造通过）

1. **BtFull/BtSmall y 差 2px**：IDA id2005 y=6（0x81ce69 a5=6），本端 y=4（`:333-334`）。因权威 x 依赖运行时 `this+1424`（非固定值），无法构成完整静态坐标对，故不判 FAIL，仅记录 dy=−2 的候选偏差供真机 SAD 复核。
2. **BtCashshop 基准选择**：本端用 `bg_full_dimensions`（展开 603×502，`FullBackgrnd`）；IDA 权威 495 可能对应另一基准。本轮按权威 495 直接判 FAIL；若要改基准须另起真机验证，本审计只读不改。
3. **OnButtonClicked case id 未钉**：本窗构造函数不含 case 分派；本端 `button_pressed` 语义层 PASS，case 数字 id 未逐值对齐（本端枚举从 0 递增，与 083 的 2000+ 系不同源）。标证据缺口。
4. **I 源编码**：`UIItemInventory.cpp` 含 GBK 中文注释（UTF-8/GB18030 解码失败），本审计用 `errors=replace` 容错提取行号与坐标立即数；中文注释为乱码但代码数值准确。

## Verdict

| 项 | 值 |
| --- | --- |
| Verdict | **MINOR_DEVIATION** |
| FAIL 条数 | 1（BtCashshop dx=−5） |
| PASS 条数 | 5（BtCoin / backgrnd / BtGather-Sort / activeIcon / B-SetArrange+button_pressed） |
| NOT-A-DEFECT | 0 |
| N/A-证据缺口 | 3（BtFull/Small 权威动态、Tab 无硬坐标、OnButtonClicked case id） |
| 真机验收 | 未执行（只读审计，如实声明） |
