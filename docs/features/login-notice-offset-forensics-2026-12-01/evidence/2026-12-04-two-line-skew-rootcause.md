# 登录提示两行文字偏左 — 只读取证结论（2026-12-04）

## 结论一句话
`UILoginNotice.cpp:112-160` 的"墨迹并集居中"算法把两行文字合并成一个 minx/maxx 包围盒居中，
只对齐了长行；短行"请再确认一下。"按同一 text_x 落位后中心偏左约 59.5px（WZ 位图坐标）
/ 约 65px（真机截图实测），与用户"还是歪的"吻合。**不是背板 origin 补偿问题，不是取错位图。**

## 任务1 — message 枚举与文案
- 文案"现在连接的账户或正在检查服务器。请再确认一下。" = **ALREADY_LOGGED_IN**
  - 枚举值 = 17（`IO/UITypes/UILoginNotice.h:154` 起 0-based，`:171` ALREADY_LOGGED_IN）
  - 服务端 s9 reason=7 → `:96` `emplace<UILoginNotice>(Message::ALREADY_LOGGED_IN)`；选角同构 `:245`
  - 该 message **不走 localized**（`:83` 只有 WRONG_PASSWORD/UNKNOWN_ERROR）→ 走 WZ 位图墨迹扫描分支
- orange-wz 导出 `Notice/text/17`（128B key + TSPHKw==，exclusive:false）目视：**就是该中文文案**，
  221×109 canvas，两行左对齐，origin 无显式（默认 0,0）。非韩文/英文替换。
  - 对照 `text/5` = "该账号已登陆！请输入其它账号。"（印证 `UICommonCreation.cpp:1445` 注释：text/5 语义≠枚举 NAME_IN_USE=5）
  - 产物：`_xy_test_temp/login_notice_audit/text17.png` / `text5.png`

## 任务2 — 原生 IDA 反编译（Angel v83 IDB）
- `CLogin::OnCheckPasswordResult` @0x5f83ee：reason v99（Decode1）**case 7 → p_result=17 → `CLoginUtilDlg::Error(17)`**（0x5f8935 / 0x5f8a12）
- `CLoginUtilDlg::Error` @0x60f119 与 `Notice` @0x60f024 同构：
  - `Init(this, a2=5 或 4, a3=message)` → message 存 this+56
  - `CFadeWnd::CreateFadeWnd(this, 362, 219, bg_sprite, z=10, bScreenCoord=1, 0)`（0x51f9ad）
  - Error 用 `SP_1327...BACKGRND_1`；Notice 用 `SP_1326...BACKGRND_0`
- 原生**只摆背景板 362×219**，text 位图由 CFadeWnd/CWnd 通用机制按 WZ canvas origin 原样贴；
  **没有任何墨迹扫描或运行时水平居中计算**。`CLoginUtilDlg::Init`(0x60f799) 仅 SetOption+存 message。
- 背板目视：backgrnd/0 与 /1 布局一致，蘑菇印章都在左上 x≈25-75,y≈40-90（仅表情不同）→
  本端 ALREADY_LOGGED_IN 走 default 用 backgrnd/0（微笑）而非原生 Error 的 /1（X眼）只是表情差异，**不是压蘑菇根因**。
- 结论：原生不做居中；本端引入的墨迹并集居中是伪优化，制造了"歪"。

## 任务3 — 墨迹扫描复现（Python 精确复刻 cpp:112-160，text17.png 221×109）
```
bright=max(b,g,r); ink if bright<140; colcount[x]>=2
并集: minx=2 maxx=212 ink_w=211
cpp text_x=(362-211)/2-2=73 ; 墨迹中心=180 ; 背景板中心=181 → 误差 -1px（并集看似正确）
```
逐行拆开（rowcount>=2 的行带）：
| 行 | y 范围 | 墨迹 x 范围 | 宽 | 按 text_x=73 落位后中心 | 理想中心 | 偏移 |
|---|---|---|---|---|---|---|
| 第1行 | 39-52 | 2..212 | 211 | 180.0 | 181.0 | -1.0px（居中正确）|
| 第2行 | 60-72 | 10..87 | 78 | **121.5** | 181.0 | **-59.5px** |

**真机截图实测**（sha256 c09c078a... crop 454×275，深棕文字 r≈128,g≈80,b≈64）：
- 第1行 y70-84：x≈97..313，中心≈205
- 第2行 y90-103：x≈97..182，中心≈139.5
- 两行左端都 x≈97-99（左对齐）；背板/按钮中心≈191-208
- 第2行中心比第1行偏左≈65px，与 WZ 位图理论 59.5px 缩放后一致 → **理论=实测闭环**

## 任务4 — 精确改法（给 lead 决策，本次未改码）
**定性：墨迹扫描算法缺陷（应逐行居中而非整体并集），非 origin 补偿、非位图问题。**

方案A（推荐，最小改动 - 逐行墨迹居中）：
- 位置 `UILoginNotice.cpp:142-160`。现算法全图一个 minx/maxx。
- 改为：用 rowcount 找行带（相邻 rowcount>=2 的 y 连续段），对每个行带单独求该带内的 minx/maxx；
  但 sprite 只能整体一个 Point(text_x,13)（:167），**无法逐行平移同一张位图** → 单纯改 text_x 救不了第二行。
- 因此真正可行的是**方案B**。

方案B（推荐落地 - localized 自绘，复用已验证范式）：
- `UILoginNotice.cpp:83` 把 localized 条件从
  `(message == WRONG_PASSWORD) || (message == UNKNOWN_ERROR)`
  扩展为 `|| (message == ALREADY_LOGGED_IN)`
- `:87-89` key 选择增加 `ALREADY_LOGGED_IN → "login.err_already_logged_in"`
- 在 locale `zh-CN.ini` / `en-US.ini`（多个 build 目录已有 login.err_* 键，需同步新增该键）加文案：
  - zh-CN: `login.err_already_logged_in=现在连接的账户或正在检查服务器。请再确认一下。`
  - en-US: 对应英文
- `Text::Alignment::CENTER` + maxwidth=300 会**逐行独立居中**——反编译实证 `Graphics/GraphicsGL.cpp:1554-1564`：
  `case CENTER: line_x -= ax/2; ... lines.push_back(...)`，这段在**每行闭合时**执行，`ax` 是本行累计宽度，
  故每行按自身宽度居中（非整块居中）。彻底摆脱 WZ 位图左对齐排版；`draw()`（:196-202）已支持 localized Text 绘制。
- 注意：`:166-167` 的 `if(!localized) sprites.emplace_back(...)` 会自动跳过 WZ 位图，无中英重叠。
- 印章是原生美术（backgrnd/0 自带），保留不删；localized Text 居中后自然避开左缘。

方案C（不推荐 - origin 补偿/+9）：整体平移只救不了第二行（两行偏移差 58.5px），
且会把已经正确的第一行推歪。**排除**。

## 诚实边界
- 全部为源码 + IDA 反编译 + orange-wz 位图导出 + Python 像素复现的**静态证据**。
- **未真机点测、未改任何代码、未发包**。改法需 lead/用户决策后另行实现 + 真机复验。
- 产物：`_xy_test_temp/login_notice_audit/`（export.py / ink_scan.py / measure_shot.py / *.png）
