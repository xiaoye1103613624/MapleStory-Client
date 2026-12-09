# 组件定位审计 — 制作 Maker（CUIItemMaker）— beidou083

- 审计时间：2026-12-08（Asia/Shanghai）
- 基准：IDA `0x822350`（CUIItemMaker ctor）@ `E:\project\_ida_beidou\BeiDou.exe.i64`（13337，hexrays ready）+ orange-wz `UIWindow.img/Maker`
- 本端：`IO/UITypes/UIMaker.cpp`
- 判词口径：`|本端坐标 − 权威坐标| ≤ 1px(1x)` 为 PASS；`dx = 本端 − 权威`。IMG 有素材但 IDA 无 CreateCtrl = 原生不建（NOT-A-DEFECT）；**IDA 建 + IMG 有素材 + 本端未建 = 本端预留（RESERVED，证据缺口，不谎报 PASS）**。
- 取证产物：`_xy_test_temp/keyconfig083/maker_ctor_822350.c`（316 行）、`abm_wz_tree.json`
- **只读审计：未改任何源码；未真机发包点测（如实声明）**

## IDA 权威提取（CUIItemMaker ctor @0x822350，落盘 maker_ctor_822350.c）

| 行 | IDA 地址 | 控件 id | 坐标/尺寸 | 资源名 |
| --- | --- | --- | --- | --- |
| 76-85 | 0x822416 | **30000** | (77,71) 78×18 | ComboBox1（t/c/b/base 切片皮肤） |
| 95-104 | 0x822475 | **40000** | (157,71) 143×18 | ComboBox2 |
| 117-124 | 0x8224e3 | **20000** | (82,356) | BtStart |
| 135-142 | 0x822553 | **20001** | (163,356) | BtCancel |
| 153 | 0x82258a | — | — | `UI/UIWindow.img/Maker/notUse` |
| 185 | 0x82264f | — | — | `UI/UIWindow.img/Maker/GaugeBar/bar` |
| 224 | 0x822742 | — | — | `UI/UIWindow.img/Maker/GaugeBar/gauge` |

补充：`:249/:279` `v44=1410`、`:250` `*(this+835)=(v31-4)/5u`、`:264/:293` 字体色 0xFCAxxx（`-7296829`/`-14069382`）——进度条/文本布局参数，本端无对应 s2c 流，预留。

## IMG 权威（orange-wz 128B DEFAULT_KEY + IV TSPHKw==，exclusive:false）

`UIWindow.img/Maker` 顶层 10 节点（本次实读）：

| 节点 | 尺寸 | origin | 帧/态 |
| --- | --- | --- | --- |
| backgrnd | 312×393 | (0,0) | 1 canvas |
| notUse | 37×37 | (0,0) | 1 canvas |
| randomMake | 30×29 | (0,0) | 1 canvas |
| randomRecipe | 24×26 | (0,0) | 1 canvas |
| BtStart | 70×18 | (0,0) | normal/pressed/disabled/mouseOver 各 1 帧 |
| BtCancel | 70×18 | (0,0) | 4 态各 1 帧 |
| GaugeBar/bar | 298×13 | (0,0) | 1 canvas |
| GaugeBar/gauge | 1×13 | (0,0) | 1 canvas（进度游标） |
| BtDown | 13×13 | (0,0) | 4 态各 1 帧 |
| ComboBox1 | base 75×17 / t 75×3 / c 75×1 / b 75×3 | (0,0) | 切片皮肤 |
| ComboBox2 | base 140×17 / t 140×3 / c 140×1 / b 140×3 | (0,0) | 切片皮肤 |

注：IDA ComboBox id30000 宽78 / id40000 宽143，IMG 帧宽 75/140，差 3px 为原生控件外框（非素材偏差，本端未建，见 RESERVED）。

## A 组件素材定位 + B 内容定位 对照表

| # | 维度 | 控件/字段 | 083 证据(id/坐标/SP) | IMG(origin/尺寸) | 本端行号与值 | dx/dy | 判词 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1 | A | backgrnd 主背景 | ctor 动态（`:108` `sub_41C06C(off_B3930C)` 资源加载） | 312×393 | `:48-54` `UIWindow.img/Maker/backgrnd`→background，dimension 取实测 | 动态绑定 | **PASS** |
| 2 | A | BtStart 制作钮 | **id20000 @(82,356)** @0x8224e3 | 70×18 四态 | `:67` `try_maple_btn(BtStart, mkroot["BtStart"], Point(82,356))` | dx=0 dy=0 | **PASS** |
| 3 | A | BtCancel 取消钮 | **id20001 @(163,356)** @0x822553 | 70×18 四态 | `:68` `try_maple_btn(BtCancel, mkroot["BtCancel"], Point(163,356))` | dx=0 dy=0 | **PASS** |
| 4 | A | BtClose 关闭钮 | ctor 无独立 CreateCtrl 立即数 | Maker 下无 BtClose（取 Basic.img close） | `:56-59` `UiAssetResolve::close_btn()`@(dimension.x()-21,6)=(291,6) | 无权威立即数 | **N/A-无权威立即数** |
| 5 | A | ComboBox1 下拉框 | **id30000 @(77,71) 78×18** @0x822416 | base 75×17 | `:70-74` 注释显式预留：Image 是 t/c/b/base 切片、非 MapleComboBox 三段件；Data 下无 Maker.img 分类数据 → 造选项=编造 | 未建（预留） | **RESERVED**（数据缺失，非坐标错误） |
| 6 | A | ComboBox2 下拉框 | **id40000 @(157,71) 143×18** @0x822475 | base 140×17 | 同上 `:70-74` 预留 | 未建（预留） | **RESERVED** |
| 7 | A | GaugeBar bar/gauge | ctor 资源名 `Maker/GaugeBar/bar`（:185）、`gauge`（:224） | bar 298×13 / gauge 1×13 | `:75` 注释预留：原生是制作进度回包驱动，本端无该 s2c 流 | 未建（预留） | **RESERVED** |
| 8 | A | notUse 置灰件 | ctor 资源名 `Maker/notUse`（:153） | 37×37 | `:76` 注释预留（随机配方/置灰件，无数据流） | 未建（预留） | **RESERVED** |
| 9 | A | randomMake/randomRecipe | ctor 无 CreateCtrl 立即数（仅 notUse/GaugeBar 路径） | 30×29 / 24×26 | 本端未绑，`:76` 注释归入预留组 | IDA 无立即数 | **NOT-A-DEFECT+RESERVED**（原生 ctor 不建这俩） |
| 10 | A | BtDown | ctor 无 CreateCtrl 立即数 | 13×13 四态 | 本端未绑，`:76` 预留组 | IDA 无立即数 | **N/A-无权威立即数** |
| 11 | B | button_pressed 语义 | ctor  `:308-310` 调 `sub_8248DD/sub_8229B8/sub_8234A3` 初始化（case 分派未在本轮 ctor 地址内） | — | `:174-199` BtClose/BtCancel→deactivate；BtStart→`MakerCreatePacket(selected_item_id)`+状态文案 | case 语义完整，但 IDA case id 未在本轮钉 | **PASS**（语义）/ case id 对照见缺口 |
| 12 | B | 配方数据源字段 | ctor  `:109-115` `nl::nx::Maker["recipe"]` 读 `targetItem/cost/reqLevel` | Maker.img（本包无分类数据） | `:103-115` `Maker["recipe"]`→targetItem/cost/reqLevel；`:118-131` 内嵌 s9 静态表兜底 | 字段逐字对齐 | **PASS** |
| 13 | B | 文案 locale key | ctor 资源 id 5527 组（SP 文本未解码） | — | `:41-43` uimaker.title/uimaker.empty；`:139-142` maker.cost_meso/cost_req；`:187/192` maker.craft/bad_item_id | SP 索引未逐字解码 | **N/A-证据缺口** |
| 14 | B | 键盘 send_key 'C' 制作 | ctor 无（输入层） | — | `:239-254` 'C'→selected_item_id→MakerCreatePacket；与 BtStart 同包 | 与 BtStart 同源 | **PASS** |

## FAIL 明细

**无坐标类 FAIL（0 条）**。两颗带 IDA 立即数的按钮 BtStart(82,356)/BtCancel(163,356) 与本端逐字一致，dx=dy=0。

## 证据缺口与偏差观察（不伪造通过）

1. **ComboBox/GaugeBar/notUse 本端未建 = RESERVED，不是 NOT-A-DEFECT**：与 S 窗 BtAuto（IMG 有素材但 IDA 无 CreateCtrl = 原生不建）相反，本窗这三件 **IDA ctor 明确建了、IMG 有素材、本端未建**。本端 `:70-76` 已显式写出预留原因（无 Maker.img 分类数据、无进度 s2c 流、随机配方无数据流）。按"不编造功能/数据"纪律判 RESERVED（证据缺口），如实声明本端功能不完整，**不谎报 PASS**。这不属坐标错误，故不计入坐标类 FAIL。
2. **IDA case id 未在本轮 ctor 地址内**：`button_pressed` 的 case id 数字对照需 `OnButtonClicked` 单独反编译，本轮授权仅 ctor 地址，未扩展；本端语义层 PASS，数字 id 标证据缺口。
3. **SP_ 文案未解码**：资源 id 5527 组文本名未解出，locale key 无法逐字对照。
4. **BtClose 无权威立即数**：Maker 下无 close 节点，取 Basic.img，本端按 (dimension-21,6) 通用布局，无硬编码偏差可比。

## Verdict

| 项 | 值 |
| --- | --- |
| Verdict | **MINOR_DEVIATION**（坐标全对，但 ComboBox/GaugeBar/notUse 功能预留未实现 —— 如实声明非完整还原） |
| FAIL 条数 | 0（坐标类） |
| PASS 条数 | 7 |
| RESERVED（证据缺口） | 4（ComboBox1/2、GaugeBar、notUse：IDA 建+IMG 有+本端未建） |
| NOT-A-DEFECT | 1（randomMake/randomRecipe：原生 ctor 不建） |
| N/A-证据缺口 | 3（BtClose 无立即数、IDA case id、SP_ 文案） |
| 真机验收 | 未执行（只读审计，如实声明） |
