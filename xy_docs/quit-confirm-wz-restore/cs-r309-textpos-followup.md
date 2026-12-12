# 退出确认弹窗内部文字 y 坐标 — IDA 地址级补充取证（cs-r309 追加）

> 只读取证，未改任何代码/资源/配置。地址 = Angel v83 IDA MCP 13338（Angel.i64，Hex-Rays）实时反编译；行号 = 当前工作树。真机未点测。"没搜到≠不存在"口径保留。

## 一、直接结论（地址级）

**原生退出确认的文字位图（Notice/text/53）画在相对背板左上 (x=119, y=21)；原生双按钮画在 y=150。** 当前端 `text_pos.y=13`（UILoginNotice.cpp:288 / :304）比原生 y=21 **偏上 8px**；当前端 `btn_y=122`（:309-311 附近）比原生 y=150 **偏上 28px**。→ 用户"文字偏上"报告与原生坐标对比一致（y 方向）。

## 二、完整地址级证据链

### 2.1 文字 canvas 的加载（OnCreate 类虚方法）
- `sub_60F857 @ 0x60F857`（vtable `off_AF71F0` +12 槽，CLoginUtilDlg 构造 `sub_60EC5E@0x60EC92` 写入）：
  - `:0x60F891` `StringPool::GetString(..., SP_1333_UI_LOGINIMG_NOTICE_TEXT_D)` —— 取 text UOL 格式串。
  - `:0x60F896` `v74 = *(this + 224)` —— 取消息号（text 帧号，此链最终为 53）。
  - `:0x60F8A7` `ZXString::Format(&v96, format, 53)` → "…/text/53"。
  - `:0x60F90E` `IWzResMan::GetObjectA(..., "…text/53", ...)`。
  - `:0x60F91E` `GetUnknown(...)` → `:0x60F92B` `sub_41E527(&Unknown)`。
  - **raw bytes @0x60F91E（实证字段）：** `8d 8e e4 00 00 00` = `lea ecx,[esi+0xE4]` → `this+228 字节 = dword +57`，即 text canvas 存入 `*(this + 57)`。
- `sub_41E527 @ 0x41E545`：COM QueryInterface `_GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e`（= UIWzCanvas IID）→ 存入目标指针 → 确认 `+57` 是 `IWzCanvas*`。

### 2.2 文字 canvas 的绘制坐标（Draw 虚方法）
- `sub_6103EC @ 0x6103EC`（vtable `off_AF71F0` +44 槽，CLoginUtilDlg 绘制虚函数）：
  - `:0x610401` `CWnd::Draw(this, a2)` —— 画背板（362×219，由 CreateFadeWnd 设置）。
  - `:0x61040D` `if (*(this + 55) != 7)` —— 非年龄确认模式（YesNo 传 a2=0 → +55=0，走此分支）。
  - `:0x610422` `v4 = *(this + 57)` → `a4 = v12`（2.1 存进去的 text canvas）。
  - `:0x610435` `CWnd::GetCanvas(&v10)` —— 取窗口 canvas。
  - `:0x610467` `(*(*Canvas + 128))(a1=*Canvas, a2=119, a3=21, a4=v12, ...)` —— **把 text canvas 画到窗口 canvas 的 (119, 21)**。
  - **raw bytes @0x610440（实证 push 立即数）：** `... 6a 15 6a 77 53 ff 90 80 00 00 00`
    - `6a 15` = push **21 (0x15)**；`6a 77` = push **119 (0x77)**；`53` = push ebx；`ff 90 80 00 00 00` = `call dword ptr [eax+0x80]`。
    - HexRays 解析：`a2=119, a3=21`，即 canvas 绘制方法的第 2 参数 = 119、第 3 参数 = 21。
- **同族交叉证据**：`off_AF71F0` 是 `CLoginUtilDlg` 的 vtable（YesNo/YesNo2/Notice/Error 共用，均在 sub_60EC5E 构造里写入），`sub_6103EC` 为其 +44 绘制槽 → 所有 CLoginUtilDlg 弹窗共用 (119,21) 的文字绘制坐标，不是退出确认独有。

### 2.3 按钮坐标（对照项，非本题但一并给出）
- `sub_60F857` switch on `*(this+220)`（mode）各 case 调 `(*(*(ctrl)+32))`（CCtrlButton::SetPosition 类）：
  - case 0（YesNo 类，mode 0）：`:0x60FA46` Yes(ID 1000) = **(107, 150)**；`:0x60FAC3` No(ID 1001) = **(196, 150)**。
  - case 1：`:0x60FB6B` (90,150) / `:0x60FBE8` (196,150)；case 4/5：`:0x60FED4/:0x60FF7A` (162,150)；case 7：`:0x6101FC` (342,172)。
  - 原生 YesNo 按钮 y = 150；当前端 btn_y=122 → 偏上 28px（用户报的是文字，按钮此项供参考）。

## 三、语义边界与如实声明（重要）
1. **"y=21"的确切归属**：HexRays 明确 a2=119、a3=21，但对 UIWzCanvas +0x80 方法，本次未拿到其符号化签名（find_regex 查 "Notice/text"、"text/%d" 均 0 命中——格式串在 StringPool 资源表内，非明文，**没搜到≠不存在**）。按 canvas 绘制惯例 `(x, y)` 判 **y=21**；若该重载为 `(y, x)` 或其它语义则需修正。raw bytes 只钉死"参数数值 119 与 21"，参数到 x/y 的映射依赖接口约定。
2. **(119,21) 是相对窗口 canvas 还是背板**：CWnd::GetCanvas 取的是该弹窗窗口的 canvas，窗口即背板 362×219（CreateFadeWnd 创建）。故判为**相对背板左上**。x=119 与"居中"（理论 (362-221)/2≈70）不符，可能因 text/53 的 origin/排版或该字图的实际内容起点非0；用户未报左右偏，本次不下"x 错"结论。
3. **当前端绘制主体差异**：UILoginNotice.cpp:316-323 draw() 实际画的是中文 locale `Text`（`:322 confirm_text.draw(position + text_pos)`），WZ 位图 `quit_text_tex` 被 `:321 (void)quit_text_pos` 闲置。原生画的是 WZ 位图。二者字高不同（A12M≈12-16px vs 位图 56px），**y 数值对齐≠视觉对齐**，真机需按截图微调。
4. **字段来源小分歧**：文字 canvas 加载用 `*(this+224)` 取帧号（0x60F896），而 Init(0x60F799) 把 message 存 `*(this+56)`。两者是不同字段（+224 可能是模式/子类型派生值）；本次不强行断言 +224 必等于 53，但 Format 目标经 GetObjectA 加载 text 族位图这一点由 SP_1333_UI_LOGINIMG_NOTICE_TEXT_D 符号钉死。

## 四、候选修复值（行号级，未实施）
- 若以原生 y=21 为基准：`UILoginNotice.cpp:288`（quit_text_pos.y=13）与 `:304`（text_pos.y=13）改 21 → 文字下移 8px。
- 若以"当前端 Text 字高与原生位图视觉对齐"为基准：以 21 为起点，真机截图量测后微调（不建议直接套 21 就宣称对齐，见 §3.3）。
- 按钮 y：`btn_y=122`（:309-311 附近）若也要贴原生 → 150，但用户本次只报文字，列为可选。
- 真机未验：未点测，未确认用户截图对应视口/状态；以上均为候选，待 lead 决策。

## 五、纪律
只读取证，未改任何文件。地址/行号均为本次实时读取；"没搜到≠不存在"与真机未验声明保留。
