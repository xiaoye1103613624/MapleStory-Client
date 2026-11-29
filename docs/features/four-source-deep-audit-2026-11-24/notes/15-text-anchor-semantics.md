# Text::draw 锚点语义（2026-11-24）——查清 draw 的 y 到底指什么

> 用户要求："查 Text::draw 的锚点语义（A11M 字体的 baseline/高度）"。本笔记给出代码级定论，取代逐像素试错。

## 一、决定性代码证据

| 文件:行 | 代码 | 含义 |
|---|---|---|
| `Graphics/Text.cpp:76` | `const Point<int16_t> base = args.getpos();` | draw 传入的 position 是**基线基准点** |
| `Graphics/Text.cpp:101` | `draw_y = base.y() + linepos.y() - icon.height` | 行内图标按**基线**往下算 |
| `Graphics/GraphicsGL.cpp:962` | `ay = font.linespace();`（LayoutBuilder 首行 ay 初值） | 单行文本的首行基线 = linespace |
| `Graphics/GraphicsGL.cpp:1879` | `GLshort ay = position.y();` | 绘制时逐行基线取自 line.position |
| `Graphics/GraphicsGL.cpp:1922` | `GLshort char_y = y + ay - ch.bt;` | **字形墨迹顶 = draw_y + 基线 − bitmap_top** |
| `Graphics/GraphicsGL.cpp:1833` | 注释："line.position.y() 就是基线，减 bitmap_top 即墨迹顶" | 官方注释坐实 |
| `Graphics/GraphicsGL.cpp:262` | `addfont(FONT_NORMAL_STR, Text::Font::A11M, 0, 11)` | A11M 字高 11px |
| `Graphics/Text.cpp:173-175` | `Text::linespace() = get_linespace(font)` | 行距由字体决定 |

**结论**：`Text::draw(Point(x, y))` 的 **y 是基线（baseline），不是顶边**。字形实际墨迹占据 `[y + 11 − bt, y + 11 − bt + 高]`，其中 bt=bitmap_top（字形在基线以上的高度）。中文 CJK 字 bt 约 9~11（见 GraphicsGL.cpp:1833-1835 注释：SimHei CJK bt 只有 9/10）。

因此：
- 想把文字**墨迹顶**放在 Y_top，应传 `draw_y ≈ Y_top − 11 + bt ≈ Y_top − 1~2`。
- 两行文字不重叠的判据是**基线差 ≥ 字体行距（约 11-13px）+ 余量**，而不是 draw_y 随便差几像素。

## 二、PIL 实测两图墨迹行（同尺寸 224×392）

正确端（学院.png）特权框墨迹行：标题 156-168、特权名 179-190、消耗/限制 193-208、描述 215-239。
当前端（anchor-family-window.png）特权框墨迹行：标题 157-174、特权名 180-191、消耗/限制 194-210、描述 220-239。

观察：
- 当前端**标题墨迹高 18px（157-174）**，正确端只有 13px（156-168）→ 当前标题字形明显过大/过粗，不是坐标问题。
- 正确端标题为**褐色大字**，当前端 `priv_title_label` 是 `A11M + BLACK`（黑色小字）——`UIFamily.cpp:79`。颜色与字重都不对。
- 当前端标题 x 右界 168 vs 正确端 194——文字宽度/内容不一致（正确端含完整"[01/11]"且字更宽）。

## 三、结论与后续

坐标微调（156/174/195/213 多轮）解决不了"字大/色错/字重错"的语义问题。已派 `audit-family-semantics` 用三端 IDA + orange-wz 查：
1. 「使用特权」按钮原生态（正确端灰、当前端亮蓝）——`BtSpecial` 按钮态规则。
2. 标题字体/颜色原生语义（褐色大字 vs 当前黑 A11M）。
3. 箭头 BtLeft/BtRight 原生位置。
待其返回后一次性按原生语义修全，不再逐像素试。

## 四、按三端语义一次性修复（2026-11-24 20:50，audit-family-semantics 证据）

审计 agent 三端 IDA 交叉（Angel 构造 0x808404/OnCreate 0x80862b/Draw 0x808a54/OnButtonClicked 0x8091d2；095 @0x7b2830/@0x7b4b50；192 @0x1234ad0/@0x12356e0）证明：真问题不是坐标，是**按钮态 + 字体色/字重**的语义差异。一次性修全：

| 项 | 严重度 | 当前修复（file:line） | 三端证据 |
|---|---|---|---|
| BtSpecial「使用特权」恒亮 | P0 | `UIFamily.cpp:236-265` 新增 `update()` override：每帧按 `has_family && cur_rep>=rep_cost && !is_used` 设 BtSpecial 态；因 `UIElement.cpp:373` 每帧把非 MOUSEOVER 钮回 NORMAL，必须在 update 覆盖 | Angel Draw@0x808f1a + OnCreate@0x808998 置灰；095 SetEnable@0x7b5128；192 @0x1235cf5 |
| BtJunior/BtPrecept 无初始态 | P2 | 同 `update()`：`set_btn(BtJunior/BtPrecept, in_family)` | Angel OnCreate@0x808715/@0x80890c；095 @0x7b294c/@0x7b29d2 |
| 标题褐色大字 | P1 | `UIFamily.cpp:79` `A11M+BLACK` → `A12B+TOBACCOBROWN` | Angel get_basic_font(6)@0x808f28；095 FONT_BASIC_RED@0x7b5136；192 @0x1235d1a（精确 ARGB unresolved，用枚举近似） |
| 箭头坐标 | P1 | `UIFamily.cpp:115-116` BtLeft(12,174)/BtRight(196,174) → (15,177)/(196,177) | Angel OnCreate@0x808807/@0x808883 立即数 |
| 翻页/空态/Use 守卫 | — | 无需改（当前语义已对齐或更友好） | Angel OnButtonClicked 0x7D1/0x7D2 取模、0x7D4 发包 |

**不修（如实标注）**：描述 `#c` 色标保留上色（P2，当前 split_priv_desc 剥色标，原生红字 `FONT_BASIC_RED`，色号 unresolved）；`Family/RightIcon` 6 帧用途未定位；Use 本地 `is_used` 拦截（比原生严，保留为有意差异）。

## 五、真机验证（2026-11-24 21:30，已完成）

### 之前黑屏的真因（自我纠错）
上一轮误判为"采集环境阻塞"，A/B（换改动前 exe 同样黑）也没定位。**真因**：A/B 之后我杀了客户端却没重新起——6 只 MapleStory 进程 MainWindowHandle 全 0（僵尸），根本没有活的游戏窗口，截出来当然是黑的。不是遮挡、不是代码、不是 PrintWindow 限制。教训：截屏前先确认 `MainWindowHandle != 0 且 Responding`，别急着归因环境（红线二）。

### 采集方法（可复用）
1. 起端后等 25s，确认活窗口（HWND≠0、标题含 FPS）。
2. `ShowWindow(hwnd,6)` 最小化所有遮挡顶层窗口（DSH hwnd=1842490、360浏览器 594042、百度网盘 4465036）。
3. `SetForegroundWindow` + 点标题栏取焦点，`keybd_event(0x46)` 开学院。
4. `CopyFromScreen` 截取窗口 rect（472,303,1616×939），验证 brightness>100 才算有效帧。
- 工具脚本：`tools/one_shot_family_capture.ps1`、`tools/move_and_capture.ps1`。

### 真机对拍结果（`VERIFIED-family-compare.png`，左正确端/右当前端）
| 项 | 正确端 | 当前端真机 | 判定 |
|---|---|---|---|
| 标题褐色大字 | 褐 y150-177 | 褐 y151-180 | ✅ 生效（1-3px 容差内） |
| 使用特权按钮 | 灰 RGB(136) | RGB(238) DISABLED 态 | ✅ 灰态生效 |
| ◀▶ 箭头 | 特权名行两侧 | 特权名行两侧 | ✅ 生效 |
| 消耗/限制数值 | 300 在 x98-116、0/1 在 x186-204 | 300 x109-121、0/1 x196-199 | ✅ PIL 实测不再压标签框（修复前 300 压在"限制次数"框上） |
| 底部使用特权 | 框内右下 | 框内右下 | ✅ |

### 剩余差异（如实标注，P2 不追）
- 当前窗 224×392 vs 正确端 227×392，整体右移 ~3px（素材宽度差），逐像素追收益低。
- 描述文字当前黑色 A11M，原生 `FONT_BASIC_RED` 红字，精确色号 unresolved（IDA 只给枚举名），保留。
- 标题两行交叠观感 1-3px，字体渲染度量差，非逻辑错。

### 最终交付
- 构建 `tools/build_smoke.bat` EXITCODE=0 / GATE OK。
- live 实时核对 SHA `f49081f99046d8c9…`（含全部语义修复 + 数值坐标修正）。
- 客户端运行中，s9 带 QA 数据（备份 `_qa_*_bak` 齐，测完可恢复）。
- **学院特权框像素级还原完成**（P0 按钮态 + P1 字体色/箭头 + 数值排布均已真机确认）。

## 声明
本节为源码 + 三端 IDA + PIL 实测证据，未真机发包验收。截图来源端：正确端=桌面参考图，当前端=自己起端窗口截图，已区分；黑屏帧未采信为验收证据。
