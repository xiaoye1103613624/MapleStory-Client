# 组件定位审计 — S 能力 — beidou083

- 审计时间：2026-12-08（Asia/Shanghai）
- 基准：IDA `0x8c4c97` @ `E:\project\_ida_beidou\BeiDou.exe.i64`(13337, hexrays ready) + orange-wz `UIWindow.img/Stat`
- 本端：`IO/UITypes/UIStatsInfo.cpp` / `UIStatsLayoutV4.h`
- 判词口径：`|本端坐标 − 权威坐标| ≤ 1px(1x)` 为 PASS；`dx = 本端 − 权威`。IMG 有素材但 IDA 无 CreateCtrl = 原生不建（NOT-A-DEFECT），不造功能。
- 取证产物：`_xy_test_temp/keyconfig083/S_ctor.c`（IDA 反编译全文 8324B）、`wz_full.json` / `wz_tree_all.py` 输出（orange-wz 节点树）
- **只读审计：未改任何源码；未真机发包点测（如实声明）**

## IDA 权威提取（sub_8C4C7F，落盘 S_ctor.c）

| 行(S_ctor.c) | IDA 地址 | 调用/立即数 | 判定 |
| --- | --- | --- | --- |
| 53 | 0x8c4c97 | 函数入口 `sub_8C4C7F(this, a2)` | 对应口径 0x8c4c97 |
| 69 | 0x8c4cf6 | `sub_406292(a2:1955)` | StringPool 索引 SP_1955（文本名未解码，见缺口） |
| 92 | 0x8c4d9d | `v34 = 2064` | StringPool 索引 SP_2064 |
| 121 | 0x8c4e37 | `v34 = 1953` | StringPool 索引 SP_1953 |
| 111-119 | **0x8c4e2a** | 虚调用 `+32`，实参 `a3=2006, a4=124, a5=324, a6=1, a7=v42` | **唯一控件创建点：id=2006，x=124，y=324**（BtDetail） |
| 120 | 0x8c4e2f | `sub_8C5845(this)` | 后续初始化 |
| 153-215 | 0x8c508b | `do…while` 遍历 `dword_BF10AC..dword_BF10BC`（SP_1947 组）循环插入 | 批量动态控件，非硬编码坐标 |

**结论**：该构造函数中显式硬编码坐标仅一处 —— `BtDetail id=2006 @ (124,324)`。无 BtApUp/BtAuto/BtClose 的 CreateCtrl 立即数；这些控件的创建在 IDA 侧经 `sub_406276` 取字符串 + 循环动态完成，无法从立即数硬比坐标。

## IMG 权威（orange-wz 128B DEFAULT_KEY + IV TSPHKw==，exclusive:false）

| 节点 | 尺寸 | origin | 帧数/态 |
| --- | --- | --- | --- |
| `Stat/backgrnd` | 213×347 | (0,0) | 1 canvas, ARGB8888 |
| `Stat/backgrnd2` | 218×203 | (0,0) | 1 canvas |
| `Stat/basicStat` | 159×121 | (78,59) | 1 canvas |
| `Stat/BtDetail/normal/0` | 46×19 | (0,0) | 4 态(normal/pressed/disabled/mouseOver)，各 1 帧 |
| `Stat/BtApUp/normal/0` | 12×12 | (0,0) | 4 态，各 1 帧 |
| `Stat/BtAuto/normal/0` | 100×35 | (0,0) | 4 态，各 1 帧 |
| `Stat/BtAuto1/normal/0`、`BtAuto2/normal/0` | 73×17 | (0,0) | 4 态 |
| `Stat/Disabled/{STR,DEX,INT,LUK}` | 48×16 | (0,0) | 各 1 canvas |
| `Stat/Job/main/0..5` | 50/46/45/28/31×11 | (0,0) | 6 帧 + premium 6 帧 |

## A 组件素材定位 + B 内容定位 对照表

| # | 维度 | 控件/字段 | 083 证据(id/坐标/SP) | IMG(origin/尺寸) | 本端行号与值 | dx/dy | 判词 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | A | Stat/backgrnd 主背景 | 无直接 CreateCtrl（动态循环） | 213×347 origin(0,0) | `UIStatsInfo.cpp:96-97` `sprites.emplace_back(Stat["backgrnd"])`；`:110-112` `bg_probe.get_dimensions()` 动态判 `x()>=290&&y()>=380` → 本包 213<290 走 classic | 动态绑定权威，dx=0 dy=0 | **PASS** |
| 2 | A | BtDetail 详情钮落点 | **0x8c4e2a id=2006 @ (124,324)** | 46×19 origin(0,0) | `:198-203` classic `try_maple_btn(BT_DETAILOPEN, detail_open, Point(153,324),"Stat/BtDetail")` | **dx=+29, dy=0** | **FAIL** |
| 3 | A | BtApUp 属性点钮组 | IDA 无立即数（SP_ 动态） | 12×12 origin(0,0)，4态 | `:166-171` classic `(186,115)/(186,133)/(186,245)/(186,263)/(186,281)/(186,299)`；`:157-162` v4 用 `UIStatsLayoutV4::MAIN_Y_*` | 无权威立即数，origin(0,0) 与本端 position 语义一致 | **N/A-无权威立即数**（不臆造偏差） |
| 4 | A | BtAuto 自动加点点 | IDA 无 CreateCtrl（反编译仅 2006） | 100×35 origin(0,0)，4态 | `:190-195` 建 `BT_AUTO`，故典 `(106,198)` / v4 `(BTN_AUTO_X=198,BTN_AUTO_Y=176)` | 原生不建，本端建（历史增强） | **NOT-A-DEFECT**（本端注释 `:187-189` 已记录 D7 SAD=147.56 误配、原生 v83 不绘 BtAuto） |
| 5 | A | BT_CLOSE 关闭钮 | IDA 无立即数 | Stat 下无 close 节点（取 `Basic.img`） | `:143` classic `(191,5)` / v4 `(283,5)` | 无权威立即数 | **N/A-无权威立即数** |
| 6 | A | backgrnd2 详细属性板 | 无直接 CreateCtrl | 218×203 origin(0,0) | `:99` `classic_detail = Texture(Stat["backgrnd2"])`；`:218-220` 绘于窗相对 (208,144) | 动态绑定，无硬编码 | **PASS** |
| 7 | B | button_pressed 语义 | 构造函数内无 OnButtonClicked case（见缺口） | — | `:950-1008` BT_HP/MP/STR/DEX/INT/LUK → `send_apup(MapleStat::Id::*)`；`:1111-1120` BT_DETAILOPEN/CLOSE → `set_detail()` | case 语义完整 | **PASS**（语义层） |
| 8 | B | SP_1955/2064/1953 文案 | `0x8c4cf6` SP_1955；`0x8c4d9d` SP_2064；`0x8c4e37` SP_1953 | — | 本端 ctor 未直接引用对应 locale key | 无法逐字对照 | **N/A-证据缺口**（见下） |

## FAIL 明细（1 条）

| 控件 | IDA 权威 | IMG | 本端 | dx/dy | 性质 |
| --- | --- | --- | --- | --- | --- |
| BtDetail（BT_DETAILOPEN） | id=2006 @ **(124,324)** @0x8c4e2a | 46×19 origin(0,0) | **(153,324)** @`UIStatsInfo.cpp:199-203` | **dx=+29, dy=0** | 本端注释 `:197` 自述"原生 classic SAD≈(153,324)"——即以截图 SAD 覆盖了 IDA 权威 124；按门禁 18（IDA 为权威、截图仅备选）判 FAIL |

## 证据缺口与偏差观察（不伪造通过）

1. **SP_ 文案未解码**：IDA `sub_406292(1955)`、`v34=2064/1953` 的 StringPool 文本名未从 hexrays 输出解出；本端 ctor 未直接引用对应 locale key。B 维度文案项无法逐字对照，标证据缺口，不判 PASS 也不判 FAIL。
2. **历史注释尺寸偏差**：本端 `:88` 注释写 "backgrnd（208x347）"，本次 orange-wz 实读 **213×347**（宽差 5px）；`:94` 注释 "live Stat/backgrnd 300×392" 对应 v4 分支，本包 `custom_v4=false`（213<290）不可达。代码为动态读取，运行时无偏差，仅注释过时——记录不判 FAIL。
3. **OnButtonClicked 未钉**：本窗构造函数不含 case 分派，按口径 B3 的 case id 需 `OnButtonClicked` 单独反编译；本轮仅 ctor 地址授权范围，未扩展。本端 `button_pressed` 语义层 PASS，case id 数字对齐标证据缺口。

## Verdict

| 项 | 值 |
| --- | --- |
| Verdict | **MINOR_DEVIATION** |
| FAIL 条数 | 1（BtDetail 坐标 dx=+29） |
| NOT-A-DEFECT | 1（BtAuto 原生不建） |
| N/A-证据缺口 | 2（SP_ 文案、OnButtonClicked case id） |
| 真机验收 | 未执行（只读审计，如实声明） |
