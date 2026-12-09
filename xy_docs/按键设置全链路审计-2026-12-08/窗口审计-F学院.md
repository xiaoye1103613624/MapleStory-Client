# 组件定位审计 — F 学院（Family）— beidou083

- 基准：IDA 端口13337；构造对象壳 `@0x8752d0`（sub_8752D0，vtable `off_B3A568`，全文无 CreateCtrl）；**真控件构造 OnCreate `@0x80862b`**（sub_80862B，220 行，落 `_xy_test_temp/keyconfig083/F_OnCreate_80862b.c`，7 颗 `虚表+32` CreateButton）；UI_Open 分发器 `@0xa05ab8`（sub_A05AB8，case 29 @`0xa0623d–0xa0628a` 构造该窗）；IMG `UIWindow.img/Family`（orange-wz，128B key + TSPHKw==，exclusive:false，isError:false，10 个直接子节点）；本端 `IO/UITypes/UIFamily.cpp`、`IO/UIStateGame.cpp:570-586`。
- 证据产物：`_xy_test_temp/keyconfig083/F_family_ctor.c`、`F_OnCreate_80862b.c`、`F_UI_Open_sub_A05AB8.c`、`wz_tree.json`、`wz_summary.py`。

## A. 组件素材定位（权威=OnCreate CreateButton 立即数 + IMG origin；≤1px 为 PASS）

IDA OnCreate @0x80862b 的调用形态：`(*(...+32))(a1:ctrl, a2:this, a3:id, a4:x, a5:y, a6:1, a7:v32)`；每颗前 `sub_406276(&a2, v31)` 的 v31 为资源名 StringPool 索引。

| 维度 | 控件 | 083 证据(id @地址 /坐标 /SP索引) | IMG(origin/尺寸/帧数) | 本端行号 | 判词 | dx/dy |
| --- | --- | --- | --- | --- | --- | --- |
| A 素材 | 背景 backgrnd | ctor `sub_9DE4D2(...312,389...)` 是壳默认非权威 | `Family/backgrnd` 224x392 origin(0,0) z=0 | :102-108 `backgrnd=Texture(root["backgrnd"])`, `dimension=backgrnd.get_dimensions()` | PASS（尺寸取 IMG 224x392） | 0/0 |
| A 素材 | 关闭钮 BtClose | OnCreate **无**（通用件）；IMG 有 `BtClose` 12x12 四态 | `Family/BtClose` 12x12 origin(0,0) | :113 `put(BtClose,"BtClose",dimension.x()-21,5)` = (203,5) | PASS（通用件按宽自适应） | 0/0 |
| A 素材 | BtJunior（同学登记） | id=2005 @`0x808705` (95,77) SP4577 | `BtJuniorEntry` 69x18 origin(0,0) | :126 `put(BtJunior,"BtJuniorEntry",95,77)` | PASS | 0/0 |
| A 素材 | BtTree（家谱） | id=2000 @`0x80878e` (164,77) SP4572 | `BtTree` 55x18 origin(0,0) | :117 `put(BtTree,"BtTree",164,77)` | PASS | 0/0 |
| A 素材 | BtLeft（特权左翻） | id=2001 @`0x808807` (15,177) SP4573 | `BtLeft` 13x13 origin(0,0) | :122 `put(BtLeft,15,177)` | PASS | 0/0 |
| A 素材 | BtRight（特权右翻） | id=2002 @`0x808883` (196,177) SP4574 | `BtRight` 13x13 origin(0,0) | :123 `put(BtRight,196,177)` | PASS | 0/0 |
| A 素材 | BtPrecept（家训） | id=2003 @`0x8088fc` (209,55) SP4575 | `BtFamilyPrecept` 11x20 origin(0,0) | :127 `put(BtPrecept,"BtFamilyPrecept",209,55)` | PASS | 0/0 |
| A 素材 | BtSpecial（使用特权） | id=2004 @`0x808988` **(152,322)** SP4576 | `BtSpecial` 57x18 origin(0,0) | :128 `put(BtSpecial,"BtSpecial",150,322)` | **FAIL** | **dx=-2 dy=0** |
| A 素材 | BtOK（确定/关闭） | id=1000 @`0x808a11` **(93,368)** SP4571 | `BtOK` normal 40x17/pressed 40x18/disabled 40x22 origin(0,0) | :114 `put(BtOK,"BtOK",92,dimension.y()-26)` = (92,366) | **FAIL** | **dx=-1 dy=-2** |
| A 素材 | RightIcon 特权图标 5 帧 | OnCreate 未建（资源层） | `RightIcon` 0-4 共3帧32x31/32x32 origin(0,32) | :130-140 `root["RightIcon"]` 读 0..4 帧 | PASS（IMG 有节点并绑定；type/0/1 为 0 帧占位，本端只画 0-4 有效帧） | 0/0 |

## B. 内容定位（文案/字段/按钮 case）

| 维度 | 控件/字段 | 083 证据 | IMG | 本端行号 | 判词 | 说明 |
| --- | --- | --- | --- | --- | --- | --- |
| B 内容 | 按钮 case 2000-2004/1000 | OnCreate id 2000/2001/2002/2003/2004/1000 | — | :420-457 `button_pressed`：`BtTree`→pedigree、BtJunior→Add、BtPrecept→Precept、BtSpecial→use_selected、BtLeft/Right→翻页、BtOK/BtClose→deactivate | PASS | 语义与六钮一一对应（id 由枚举映射，见 UIFamily.h） |
| B 内容 | 文案 family.* | OnCreate SP4571-4577（资源名）；无中文字面 | — | :152-160、:177-197 `Locale::text("family.none"/"family.junior_count"/"family.rep_value"/"family.today_value"/"family.priv_none")`；locale/zh-CN.ini:564-568 均有 key | PASS | 文案走 locale，非硬编码 |
| B 内容 | 特权字段 name/cost/limit/desc | OnCreate 无独立文本控件（特权区烘焙在 backgrnd） | backgrnd 已烘焙标题/标签 | :167-188 `priv_name_label/priv_cost_label/priv_limit_label/priv_desc_label` 从 `FamilyPrivilegeDef` 取值 | PASS | 动态值与烘焙标签分离 |
| B 内容 | 发包 `OpenFamilyPacket` | **083 case 29 开窗不发包**（详见下方争议判定） | — | UIStateGame.cpp:579 开窗前 `OpenFamilyPacket().dispatch()`；UIFamily.cpp:382 按 'O' 手动发包 | **见争议判定**（非坐标缺陷，不计入 A 类 FAIL 计数） | — |

## F 学院发包争议 — 行号级判定（上一轮遗留，钉死）

**结论：beidou083 开窗（UI_Open）构造该院前**没有**前置发包需求；本端 `UIStateGame.cpp:579` 的 `OpenFamilyPacket()` 属于本端额外逻辑，非 083 原生行为。**

证据链（全部只读、逐条挂址）：

1. `xrefs_to(0x8752d0)` 唯一代码引用 = `0xa06262`，位于 `sub_A05AB8`（UI_Open 主分发器，16KB，落 `F_UI_Open_sub_A05AB8.c`）。
2. `F_UI_Open_sub_A05AB8.c` 第 237-251 行 = **case 29**（`@0xa0623d–0xa0628a`）：
   - L240 `v64=(int*)sub_403065(dword_BF0B00, 0x640u)` @`0xa0624d` — 分配窗口对象
   - L243 `v65=sub_8752D0(v64)` @`0xa06262` — 构造 CUIFamily
   - L247 `sub_A14904(v65)` @`0xa06276` — 注册到 UI 管理
   - L248-249 `v4=*(this+13944); *(dword_BEBF9C+24)=v4` — 赋值全局状态
   - L251 `break` @`0xa0628a`
   - **整个 case 29 无任何 send/packet 调用**（对比同文件 case 26 @L177-210 有 `sub_9929DD` 发包、case 22/23 各有构造+注册，模式一致）。
3. OnCreate `F_OnCreate_80862b.c` 全文 220 行：只有 `sub_41C06C`（字符串池）、`sub_403065+sub_4258E4+sub_4284FF`（资源取帧）、虚表+32 建 7 钮、2 处 `set_state(0)` 置灰、`sub_A340B1`（刷新）：**零发包**。
4. 结论：083 开窗路径 = ctor → OnCreate（建钮/置灰）→ 注册，全程不发包。本端 `UIStateGame.cpp:574-585`（MEDALS/FAMILY case）在 `require_usable` 后、`emplace<UIFamily>` 前多发 `OpenFamilyPacket()`（:579），是本端为刷新钮语义加的"双保险"（注释 :574-575 自述），**不是 083 原生前置需求**。
   - 判定：**本端 :579 的发包与 083 不一致（083 无此前置）**；但因其属"开窗顺带请求数据"而非组件定位/渲染，方法矩阵两类维度不覆盖发包语义，故**不计入本窗 A/B 类 FAIL 条数**；如需严格还原 083，应删除 :579（或在真机确认 s9 需此包后再保留并标注为自定义扩展）。

## 判定

- **窗口 verdict：FAIL**。A 类 10 项中 2 项 FAIL（BtSpecial dx=-2、BtOK dx=-1/dy=-2），其余 8 项 PASS；B 类 4 项全 PASS。
- **FAIL 条数：2**。
- 发包争议：**083 无前置发包（case 29 @0xa0623d-0xa0628a 零发包），本端 UIStateGame.cpp:579 的 OpenFamilyPacket 为额外逻辑**，与 083 不一致，非坐标缺陷。
- 未真机验证：静态审计，未开客户端点测；坐标偏差按 ≤1px 容差判 FAIL，建议真机截图复核后再决定是否修正 ctor 坐标。
