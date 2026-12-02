# 技能 Tooltip 三项几何缺陷 · 只读取证（2026-12-01）

> 约束：只读不改码。证据 = 当前端源码 + Angel v83 IDB（IDA MCP 13337）+ MinMS 源码 + orange-wz（10012）节点几何。
> **真机未验**：本轮未启动客户端、未做点测。用户所述「黑暗之矛」真机截图未落盘；工作区唯一相关图为
> `.dsh-vision-router/artifacts/turn7_skilltip_zoom.png`（2026-11-15，技能「精灵的祝福」），**早于 11-29 那批 SkillTooltip 修复 HEAD**，只能作为「同款缺陷历史形态」证据，不能证明当前端现状。

## 0. 绘制类定位（当前端）

| 项 | 结论 | 证据 |
| --- | --- | --- |
| 技能 tooltip 类 | `ms::SkillTooltip : Tooltip` | `IO/Components/SkillTooltip.h:27` |
| 入口 | `UIStateGame::show_skill()` → `sktooltip.set_skill(...)` → `tooltip = sktooltip` | `IO/UIStateGame.cpp:1114-1122` |
| 成员声明 | `SkillTooltip.h:37-51`（`height/width/icon_offset/level_offset`、`name/desc/leveldesc`、`backdrop`、`line`、`box`） | 同上 |
| 描述文本构造 | `SkillTooltip.cpp:138`：`desc = Text(A12M, LEFT, WHITE, descstr, 196)` | 同上 |
| 等级文本构造 | `SkillTooltip.cpp:139`：`leveldesc = Text(A12M, LEFT, WHITE, levelstr, 265)` | 同上 |
| 高度公式 | `SkillTooltip.cpp:141-145`：`desc_height = desc.height()+11`；`level_offset = max(desc_height,85)`；`height = icon_offset+level_offset+leveldesc.height()` | 同上 |
| 背板绘制 | `SkillTooltip.cpp:179`：`backdrop.draw(pos+(-6,-12), width+30, height+24)` — 4th 参 `lattice` 默认 false | 同上 + `TextTooltip.h:53` |
| 白线 / 等级文字 | `SkillTooltip.cpp:198-200`：`line.draw(pos+(-2,10))`；`leveldesc.draw(pos+(25,0))` | 同上 |

基类 `Tooltip` 仅虚接口 `draw`（`IO/Components/Tooltip.h:37-58`）；背板 `TooltipBackdrop` 在 `IO/Components/TextTooltip.h:47-134`（程序描边，非贴图）。

## 1. 原生对照

### 1.1 Angel v83 IDB（`E:\MXD\反编译IDA\v83\`Angel.i64`，module `` `Angel.exe``，imagebase 0x400000，Hex-Rays ready）

IDA MCP `server_health` 实测 IDB 身份如上；函数表 `func_query("*ToolTip*")` 实测（与 docs 历史记录同址，本轮重新核对）：

| 函数 | 地址 | size |
| --- | --- | --- |
| `CUIToolTip::SetToolTip_Skill` | **0x8f25d0** | 0x661 |
| `CUIToolTip::MakeLayer` | 0x8f3141 | 0x560 |
| `CUIToolTip::GetFontByType` | 0x8f36a1 | 0xdc |
| `CUIToolTip::SetToolTip_String2` | 0x8e7150 | 0x2e4 |
| `CUIToolTip::AddInfoEx` | 0x8f39e1 | 0x1e2 |
| `CUIToolTip` ctor | 0x8e49b5 | 0x215f |
| `CUIToolTip::DrawToolTip_Equip` | 0x8ed0d2 | 0x80e |

伪代码落盘：`docs/features/skilltooltip-native-audit-2026-12/evidence/*.c`。

**`SetToolTip_Skill@0x8f25d0` 关键几何（伪代码行号 = 落盘 .c 文件行号）**：
- `p_a2 = 218` — **描述换行宽度 218**（`:71`；`sub_8EF623(文本, 218, ...)` 于 `:79`）
- `SetBasicInfo(this, 7, 320, v12+v13, *v64*(fontH+4)+114)` — **框宽 320**（`:96`）
  - `v12 = maxlines*(fontH+4)+128`（`:91`）
  - `v13 = level ? 34*N+20 : 0`（`:92`）— **等级区每行 34px，额外 +20px 底边距**
- 三处描述/等级文字绘制统一走 `sub_8F4535(87, *(this+12)-20, ...)`（`:208/:249/:299`）— x=87，y=内容高−20
- `MakeLayer(..., a5=1, ...)` 生成框体（`:162`）

**`sub_8F2C31@0x8f2c31`（技能等级区/白线布局）**：
- `v5 = *(this+2) - 34*a2 - 20`（`:73`）→ **白线 Y = 总高 − 34×等级行数 − 20**
- `Canvas.Draw... (a2:10, a3:v5+1, ...)`（`:92-100`）→ 白线从 x=10 起、y=v5+1
- 等级标签 `v41 = v66-3`，`DrawTextA(nLeft:16, nTop:v41, ...)`（`:121/:124`）→ **[最高等级] 文字顶 = 白线 Y−3，即紧贴白线下方**
- `v66 = v14+15`、`v65 = v14+17`（`:135/:140`）；每行 `v66 += 34; v65 += 34`（`:258-259`）→ 等级行步进 34px
- 等级名/数值 `DrawTextA(nLeft:50, nTop:v65 / v65+12, ...)`（`:209/:243/:246`）

**`MakeLayer@0x8f3141`**：
- `CreateLayer(nLeft, nTop, uWidth=*(this+3), uHeight=*(this+2), z=210|10)`（`:63-72`）
- 边界钳制 `>799 / >599`（`:54-60`）— 原生画布尺寸由 `SetBasicInfo` 的宽度/高度直接决定

### 1.2 MinMS 同款（`E:/project/MinMS/src/client/IO/Components/SkillTooltip.cpp`）

| 项 | 值 | 行号 |
| --- | --- | --- |
| 内容宽 / 框宽 | `TIP_CONTENT_W=320` / `TIP_W=352` | :31-32 |
| 白线 | `line(318, WHITE, 1.0f)` | :65 |
| 描述 wrap | **230** | :153 |
| 等级 wrap | 330 | :154 |
| 高度公式 | `icon_offset = 4+name.height()`；`level_offset = max(desc.height(),92)+16`；`height = icon_offset+level_offset+leveldesc.height()` | :156-158 |
| 框体 | `frame.draw(pos+(176, tip_h), 320, height)`，`tip_h = height+16` | :166-169 |
| 描述落位 | `desc.draw(pos+(102,12))` | :196 |
| **白线 / 等级 Y** | `line.draw(pos+(14,4))`；`leveldesc.draw(pos+(12,12))` — **文字在白线下 8px** | :200-201 |

## 2. 当前端根因（逐条行号）

### ① 描述文字右边溢出
- 当前端 `desc` wrap = **196**（`SkillTooltip.cpp:138`），但 `desc.draw(pos+(102,15))`（`:194`）。
- 框体水平范围 = `[pos.x-6, pos.x-6+(width+30)]` = `[-6, 316]`（width=292，`:135`；`:179`）。desc 起点 x=102，**可用宽度 = 316−102 = 214**，wrap=196 本身有余量。
- 真正缺口：`leveldesc` wrap = **265**（`:139`），绘制 x=25（`:200`），可用宽度 = 316−25 = **291**，同样有余量。
- 折行实现 `GraphicsGL::createlayout`（`Graphics/GraphicsGL.cpp:941`）：`wordwidth` 逐字符累加（`:1349-1373`），断行判定 `ax + wordwidth > maxwidth`（`:1376`）——逻辑有效，**只要 maxwidth 传对，不会溢出**。
- **结论**：按当前源码数值，196/265 均小于各自可用宽度，纯代码推不出溢出；若真机仍溢出，嫌疑为 (a) 真机跑的是 11-29 前的旧 exe（截图 11-15，英文 `[Next Level 1]` 未走 locale，正是旧版特征）；(b) `Locale` 注入的 `[最高等级: 25]` 与 desc 内嵌标签叠加后超长。需要真机当前 exe SHA + 新截图定位。**不盲改。**

### ② 等级文字上间距小 / 应在白线下
- 当前端 `line.draw(pos+(-2,10))`（`SkillTooltip.cpp:198`），`leveldesc.draw(pos+(25,0))`（`:200`）。
- 两者同在 `pos.shift_y(level_offset)` 之后（`:196`）：**白线 y=+10，等级文字 y=0 → 文字画在白线上方 10px**，与用户「应在白线下」完全吻合。
- 原生：Angel `sub_8F2C31:121-124` 标签 `nTop = 白线Y−3`；MinMS `:200-201` 白线 +4 / 文字 +12。**当前端白线与文字 Y 顺序颠倒**。

### ③ 底部边框不见 / 底部无间距
- 当前端背板 `TooltipBackdrop::draw`（`TextTooltip.h:53-89`）底边：`ColorBox bottom(width,1,edge)` at `topleft+(0,height-1)`（`:68-69`）+ cream 内环 `rbottom` at `height-2`（`:83-84`）。
- `SkillTooltip.cpp:179` 调用时 `height+24`（顶底各 12 的 `TIP_VPAD`），`:145` 的 `height` 已含 `leveldesc.height()`。
- 原生底框是**独立 13px 贴图**：`UIToolTip.img/Item/Frame/bottom` = 261×13（orange-wz 实测）；Angel `SetBasicInfo` 的 `v13 = 34*N+20` 里 **+20 即为等级区底留白**；MinMS `tip_h = height+16`（`:166`）同样留 16px 底间距。
- 当前端 `height` 公式（`SkillTooltip.cpp:145`）= `icon_offset + level_offset + leveldesc.height()`，**没有原生那 +20 / +16 的底留白**；等级文字紧贴内容底，`ColorBox` 1px 细线在深色场景上几乎不可见 → 观感「底框消失 / 文字贴底」。

## 3. orange-wz 贴图几何（只读实测）

连接 `http://127.0.0.1:10012/mcp`，128B `DEFAULT_KEY` + GMS IV `TSPHKw==`，`exclusive:false`，会话内 `load_files → query → unload_all`：

| 文件 / 节点 | 类型 | 尺寸 | origin |
| --- | --- | --- | --- |
| `UI/UIToolTip.img/Item/Frame/top` | CANVAS | 261×13 | (0,0) |
| `UI/UIToolTip.img/Item/Frame/line` | CANVAS | 261×1 | (0,0) |
| `UI/UIToolTip.img/Item/Frame/dotline` | CANVAS | 261×2 | (0,0) |
| `UI/UIToolTip.img/Item/Frame/bottom` | CANVAS | **261×13** | (0,0) |
| `UI/UIToolTip.img/Item/Frame/cover` | CANVAS | 53×43 | (-3,-3) |
| `UI/UIToolTip.img/Item/ItemIcon/base` | CANVAS | 82×82 | (0,0) |
| `UI/UIWindow.img/IconBase/0` | CANVAS | 32×32 | (0,0) |
| `UI/UIWindow.img/ToolTip/*` | LIST | 仅 Equip 字符贴图（Can/Cannot/Dot/…） | — |

`UIWindow.img/ToolTip` 下**无 Frame2 / 无 Item 子节点**，印证 v83 tooltip 边框为程序描边而非贴图（与 `TextTooltip.h:30-32` 注释一致）。`ToolTip/Equip/mesos`、`cash` 均 origin(0,0)。

## 4. 修法建议（行号级，未实施）

> 以下为候选方案，需父 agent/用户确认后在**当前 HEAD 2848f525** 上改；本轮只读取证，未动任何业务代码。

### ① 描述裁剪/换行
- 若能确认真机跑当前 exe：`SkillTooltip.cpp:138` wrap 196 → 保留（理论够用）；改为在 `descstr` 拼接后加一层 `maxwidth` 守门，或按 MinMS `:153` 对齐把 desc wrap 提到 230（但起点 x=102、可用 214，**230 会重新引入 16px 溢出**，须同时把 desc 起点从 102 调到 ~86 或把框加宽到 MinMS 的 352）。推荐先拿真机截图/SHA 再定。
- 更稳的顶层方案：整体对齐 MinMS 几何（`TIP_CONTENT_W=320`、`TIP_W=352`），则 `width` 292→352、desc wrap 196→230、desc x 102→(16+82+4)=102 不变，可用 = 352−102=250 ≥ 230，彻底消除溢出。

### ② 等级 Y 下移（在白线下）
- `SkillTooltip.cpp:198` `line.draw(pos+(-2,10))` → 对齐 MinMS `:200` 改 `line.draw(pos+(-2,4))`；
- `SkillTooltip.cpp:200` `leveldesc.draw(pos+(25,0))` → 对齐 MinMS `:201` 改 `leveldesc.draw(pos+(25,12))`；
- 结果：文字顶在白线下方 8px，与 MinMS 一致（Angel 原生约 −3~+3 之间，同侧）。
- 同步修正 `:141-145` 的 `desc_height/level_offset`：把 `+11` 换成 MinMS 的 `+16` 底留白，避免文字下移后压到底框。

### ③ 底框补画 + 底间距
- `SkillTooltip.cpp:145` `height = icon_offset + level_offset + leveldesc.height()` → 加原生底留白：`+20`（Angel `v13` 的 `+20`）或 `+16`（MinMS `tip_h=height+16`）。
- `SkillTooltip.cpp:179` `backdrop.draw(..., height + 2*TIP_VPAD)` 保持顶底各 12，或统一改 `TIP_VPAD=16` 一次到位。
- `TextTooltip.h:68-69` 底边 1px `ColorBox` 在深色场景过细 → 若用户要「明显底框」，改画成与 `UIToolTip.img/Item/Frame/bottom`（261×13）同高的程序底边（13px 描边带），或干脆启用 `TooltipBackdrop::draw(..., lattice=true)` 让全边框+织纹完整呈现（SkillTooltip 当前没传 lattice，见 `SkillTooltip.cpp:179`）。
- **不要**直接裸拷 `Frame/bottom` 贴图进 live（跨端/IV/key 风险，AGENTS.md §3.1）。

## 5. 验证门禁（尚未执行）
- [ ] 重新截取**当前端**「黑暗之矛」tooltip 1x 原图，核对三项是否仍在当前 HEAD 复现。
- [ ] 记录当前 live `MapleStory.exe` SHA（登录器可能回滚，旧部署声明失效）。
- [ ] 改后隔离构建（`/p:IntDir`）+ 行号复核 + 真机点测（本轮均未做）。
- [ ] 若启用贴图底框：orange-wz `verify_canvas_formats` + 本端 `--resource-probe`。

## 6. 工具与失败记录（PUA 口径）
- 失败数 0：所有计划内证据均已取到（源码 / IDA / MinMS / orange-wz 四路）。
- 未解决项仅 1 个：用户所述「黑暗之矛」真机截图未落盘 → 描述溢出无法在当前 HEAD 上定量闭环，已如实标注，不臆造。
- 工具异常：无。IDA MCP 与 orange-wz 均为直连 HTTP（工具表未注入 `mcp__*`），已用自建只读脚本封装会话。
