# 组件定位审计 — K技能 — beidou083

- 基准：IDA 端口13337 `BeiDou.exe.i64`；构造对象壳 `@0x8c4842`（sub_8C4842，本文 L2-L132），**真控件构造在 OnCreate `@0x8aaa88`**（sub_8AAA88，438 行，落 `_xy_test_temp/keyconfig083/K_OnCreate_8aaa88.c`）；IMG `UIWindow.img/Skill`（orange-wz，128B key + `TSPHKw==`，exclusive:false，isError:false）；本端 `IO/UITypes/UISkillBook.cpp` + `.h`。
- 地址口径修正（方法文档 §权威源已载）：任务给的 `0x8c4842` 是 `CUISkill` 对象 ctor（vtable `off_B3B908` + 成员清零 + `sub_9DE4D2(...)` 通用资源加载），全文**无 CreateCtrl/AddButton/SP_**；控件 id/坐标/资源索引必须从 OnCreate `@0x8aaa88` 提取。此项为口径对齐，不计 FAIL。
- 证据产物：`_xy_test_temp/keyconfig083/K_skill_ctor.c`、`K_OnCreate_8aaa88.c`、`wz_tree.json`、`wz_summary.py`。

## A. 组件素材定位（权威=OnCreate 立即数 + IMG origin；≤1px 为 PASS）

| 维度 | 控件/字段 | 083 证据(id/坐标/SP) | IMG(origin/尺寸/帧数) | 本端行号 | 判词 | dx/dy |
| --- | --- | --- | --- | --- | --- | --- |
| A 素材 | 窗口背景 backgrnd | ctor `sub_9DE4D2(...176,348...)`=对象壳默认尺寸，非背景权威 | `Skill/backgrnd` 175x289 origin(0,0) | UISkillBook.cpp:185/187/247-248 `main["backgrnd"]`, `bg_dimensions=Texture().get_dimensions()`, `sprites.emplace_back(ui_backgrnd)` | PASS（用 IMG 实测尺寸，未用 ctor 壳值） | 0/0 |
| A 素材 | 技能格 skill0/skill1/line | OnCreate 资源加载 @`0x8aaccb`(0x5AC)/后续 | `skill0` 141x35、`skill1` 141x35、`line` 141x1 origin(0,0) | UISkillBook.cpp:189-192 `skilld/skille/skillb/line` 取同名节点 | PASS | 0/0 |
| A 素材 | 页签底板 2000(Tab0) | OnCreate @`0x8aac83` 虚表+8 `a3=2000,a4=1,a5=3,a6=23,a7=170,a8=0`；随后 `*(+52)=1,*(+56)=34`（页距34） | `Skill/Tab/enabled` 5帧 dims 7x12..16x12 origin(0,0)；本端页签底板取 `Item/New/Tab0/1`（经典窗） | UISkillBook.h:211 `TAB_PLATE_TOPLEFT=(3,23)`；.cpp:374 `tab_base_pos=TAB_PLATE_TOPLEFT+(TAB_PLATE_PITCH*tabid,0)` | PASS（x=3≈IDA a5=3，y=23≈IDA a6=23） | 0/0 |
| A 素材 | 宏指令按钮 2023 | OnCreate @`0x8aae32` 虚表+32 `a3=2023,a4=120,a5=265,a6=1`；资源字符串 p=4341 @`0x8aae38` | 按钮贴图取 `Basic.img/BtMacro`（不在 Skill 节点下，IMG Skill 无 BtMacro，NOT-A-DEFECT） | UISkillBook.h:228 `MACRO_BTN_TOPLEFT=Point(120,265)`；.cpp:210 `try_maple_btn(BT_MACRO, Basic.img/BtMacro, MACRO_BTN_TOPLEFT,"Skill/BtMacro")` | PASS | 0/0 |
| A 素材 | V/VI 页签 Tab5/Tab6 | OnCreate @`0x8aaa88` 全文仅 2000/2001/2023 三个 CreateButton，`Tab/enabled` 5 帧；**无第 6/7 帧** | `Skill/Tab/enabled` 5帧(0-4)、`disabled` 5帧；三端无原生 /5 /6（方法文档历史结论） | .cpp:288-352：V 用导入 `Tab5.img`、VI 用自制 `Tab6.img`，缺失时回退 art_id=4 并告警；.cpp:306-383 循环只建 0..6 的显示字形 | PASS（扩展功能，原生只 5 页不造第6/7帧；本端显式自制不伪装原生） | — |
| A 素材 | 升级钮 BtSpUp 行 | OnCreate `@0x8aaa88` 未逐颗建（Skill/BtSpUp 资源由 ctor 后资源层加载，IMG 有节点） | `Skill/BtSpUp` 四态各 1 帧 12x12 origin(0,0) | .cpp:385-407 `bt_spup=main["BtSpUp"]?...`，循环建 SPUP0..11，classic 限 4 行 | PASS（资源节点存在并绑定；本端经典模式只画4行=原生单列区，无越界） | 0/0 |
| A 素材 | 关闭钮 BtClose | IMG `Skill` 无直接 `BtClose`；原生取 Basic.img 通用关闭件（同 restart 窗口规律） | `Basic.img/BtClose2`（UiAssetResolve::close_btn() 映射，见 .cpp:48-53 注释） | .cpp:270-273 `close=basic_close_btn()`，`MapleButton(close,(bg_dimensions.x()-23,6))` = (152,6) | PASS（通用件，坐标按 bg 宽 175-23 自动对齐） | 0/0 |

## B. 内容定位（文案/字段/按钮 case）

| 维度 | 控件/字段 | 083 证据 | IMG | 本端行号 | 判词 | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| B 内容 | 按钮 case 2023 (宏) | OnCreate id=2023 @`0x8aae32` | — | .cpp:625 `case BT_MACRO:`（BT_MACRO 枚举对应 2023 槽由 `MACRO_BTN_TOPLEFT` 映射） | PASS | 点击开 Macro 编辑窗，语义一致 |
| B 内容 | 页签切换 case 2000-2004 | OnCreate id=2000..2004（Tab0-4） | `Tab/enabled` 5帧 | .cpp:740-751 `case BT_TAB0..BT_TAB6:` → `change_tab(id-BT_TAB0); ensure_tab_visible(...)` | PASS | 0-4 与原生 5 页签同语义；5/6 为扩展页 |
| B 内容 | SP 升级 case | IMG `BtSpUp` 12x12 四态 | `BtSpUp` | .cpp:753-771 `case BT_SPUP0..BT_SPUP11:` → `sp_hold_row=...; send_spup(...)` | PASS | 升级按钮发包语义落地 |
| B 内容 | 技能名/等级文案 | OnCreate p=4341 等字符串池索引（资源名/提示） | Skill 节点无文本节点 | .cpp:89-103 `data.get_name()` + levelstr，classic 用 BLACK | PASS | 文案来自 SkillData（String.img），非硬编码 |
| B 内容 | 技能数据字段 | — | — | .cpp:80-87 `SkillData::get(id).get_icon(NORMAL/DISABLED/MOUSEOVER)` | PASS | 图标三态与原生一致 |

## 判定

- **窗口 verdict：PASS**。A 类 7 项、B 类 5 项全通过，关键坐标（Tab 3/23、Macro 120/265）逐像素吻合；无 FAIL。
- 未真机验证：本次为只读源码/IDA/IMG 静态审计，未开客户端点测；结论仅限静态证据范围。
- NOT-A-DEFECT：IMG Skill 有 `recommend`/`CoolTime`/`Tab/AranButton` 等节点但 OnCreate 无对应 CreateCtrl → 原生不建，本端也未绑定，符合方法文档 §纪律。
