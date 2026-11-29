# 装备 tooltip 对齐 192/TMS（2026-11-25）

> 用户三项决策：1a 修星之力 canvas 路径；2 只补 083 缺的 192 tooltip 词条/属性（083 已有不动、以功能与属性显示为主）；3 取 192/TMS 原生资源重画武器突破上限行。
> 状态：**代码三端闭环 + 编译/构建通过 + live 部署 SHA 实时核对一致**；**真机发包/点测/截图未做（交用户验收）**。

## 0. 取证结论（先证据）

- **原生突破行位图/素材：本地三源全部未命中**（详见 `notes/breakthrough-tooltip-resource-finding.md`）：
  - 192 CN `UI_003.wz/UIToolTip.img/Item/Equip` 无突破节点；
  - TMS282.5 `UI_000.wz`（182 img 逐查）仅 `UIWindowPL2.img/Familiar/@InfoWnd/LimitBreak`（怪物手册文本控件，非武器 tooltip）；
  - TMS280/197 服务端 wz（100,691 XML）UI tooltip 无突破 canvas，只有道具数据 `<int name="limitBreak">`822 处 + 道具说明文字。
  - 结论：**没有可"取"的原生突破行位图**；用 192 原生 `YellowNumber` canvas 字模 + Text 标签重画，不伪称逐像素还原。
- **192 tooltip 节点与 083 实现对照**（详见 `notes/` 的 tooltip-gap-audit）：083 已用别的资源实现 Disabled/Job（Can/Cannot 字模 + 硬编码排布），不动；Growth 原生进度条 083 缺（只有文字两行）；Summary/icon 已加载未绘制（死资源）。

## 1. 代码改动（逐条行号）

### 1a 星之力 canvas 路径修正
- `IO/Components/EquipTooltip.cpp:431-435`：`Star/Star0/Star` → `Star/Star0`、`Star/Star1/Star` → `Star/Star1`。
  orange-wz 实读 live/192 `UIToolTip.img`，`Star/Star0`、`Star/Star1`、`Star/Star` 本身即 CANVAS_PROPERTY（含 origin/z/_hash），旧代码多套一层 `["Star"]` 导致两态静默加载失败、走内嵌像素星回退。

### 2 补 083 缺的 192 tooltip 显示（不动 083 已有）
- `EquipTooltip.cpp:1698-1699`：`summaryIconTex`（192 `Summary/icon`，此前加载未绘制的死资源）接入 `draw_summary_arrow`，箭头后叠加，纹理缺失静默跳过。
- `EquipTooltip.cpp:251-256` 新增布局常量 `GROWTH_BAR_Y=112 / GROWTH_BAR_W=237 / GROWTH_BAR_FILL_H=3`；`:256-260` `REQ_SHIFT_GROWTH` 115→141（`height` 公式 `HEIGHT_BASE + (req_shift - REQ_SHIFT_LEGACY)` 自动跟随，见 `:1092`、`:656`）。
- `EquipTooltip.cpp:463-471` 构造期加载 192 原生 `Growth/backgrnd`(237×26) + `Growth/Guage/0/0`(1×3 填充段)。
- `EquipTooltip.cpp` 主窗 growth 绘制块（`:1930` 附近）、对比窗（`:2300` 附近）：backgrnd 按 `REQ_LABEL_X/GROWTH_BAR_Y` 绘制，填充段按 `growth_exp_pct`（itemexp 0..100）重复画 1×3 段；主/对比各自存成员 `growth_exp_pct(_preview)`（build `:1090`/`:655`，draw 只读）。
- 083 已有的文字两行「道具等级/道具经验」保留（未删），进度条为**叠加**。

### 3 用 192 原生字模重画突破上限行
- `EquipTooltip.cpp:473-479` 加载 192 原生 `YellowNumber/{0..9,%,+,-,(,)}` 为 `BoolPair<Charset> breakthroughNums`（节点在 live `UIToolTip.img/Item/Equip/YellowNumber`，实测存在）。
- `EquipTooltip.h:201-206` 新增纹理/字模/开关成员；`:237-243` 新增突破行标签/数值串成员。
- `EquipTooltip.cpp:1313-1327`（主窗 build）、`:882-893`（对比窗 build）：标签走 locale `equip.breakthrough.label`，数值/次数存串供 canvas 绘制；保留原 Text 行作回退。
- `EquipTooltip.cpp:1988-2008`（主窗 draw）、`:2340-2360`（对比窗 draw）：`has_breakthrough_nums` 时用标签 Text + YellowNumber canvas 画数值/次数；字模缺失回退原 Text 行。
- `locale/zh-CN.ini:71` / `en-US.ini:71` 新增 `equip.breakthrough.label`。

## 2. 战力评估（明确答复）
- 客户端源码（Character/IO/Net/Gameplay/Data/Util）搜索「战力/战斗力/combat power/battle power」：**0 命中**。
- s9 服务端：只有 `BATTLE_STATS_REQUEST/RESULT/PARTY`（0x3BC/0x3BD，DPS/逐队员伤害**战斗统计**），**无 CombatPower 数值/字段/公式**。
- 结论：**083 客户端与 s9 服务端均无「战力（Combat Power）」体系**。战力是高版本/Nexon 官方的数值系统，要在当前端显示需新增：服务端战力公式 + opcode + 协议字段 + 客户端容器 + UI 入口，属独立大功能（跨端），**本次不建议混入 tooltip 对齐**（会挤牙膏式扩张）。若用户要做，另立 initiative。

## 3. 未做 / 边界（如实）
- **不做**：`Job`/`Disabled`（083 已有 Can/Cannot 实现，按用户"已有不动"约束保留）；`LookAhead`/`GrowthWedding`（缺数据来源/物品判定）；逐装备火花 19 维属性（服务端有 `NirvanaFlame` 数据但**未序列化进装备包且未落 DB**，协议链最重，不在本次范围）。
- 截图里的「无视防御%+10 / 所有属性+10 / BOSS伤害」等：已在 083 潜在词条表 `locale/zh-CN.ini:1205-1255`（54 条 `equip.potline.*`）与套装面板 `SetTooltip` 显示，非本次缺口。
- **真机发包/tooltip 截图/标题点测未做**：以上全是源码 + 构建 + orange-wz 静态证据，不能当运行时实测。截图来源端若为参考端更不能当本端验收证据（见用户硬要求）。

## 4. 构建与部署证据
- 隔离 OutDir 全量构建 `EXIT=0`：`_verify_tip4/MapleStory.exe`。
  - 期间一次瞬时 LNK2001 来自并发会话「卷轴品质」半成品（ScrollQuality*/UIScrollQuality 在 18:46-18:48 正被写），文件稳定后重建通过；我的超集产物含双方改动。
- live 部署（2026-11-25 18:57:39）实时 SHA 核对：
  - live `E:\MXD\BeiDou-Client-xy\MapleStory.exe` = `a5c1b6044c568963df6229ddb7660a9a1c62202abbf2005f344728abdc227580`
  - 构建产物同 SHA；locale zh-CN/en-US 已同步（含 `equip.breakthrough.label`）。
- 服务端 Flyway 启动失败（Duplicate column）已另文修复并实测（`notes/flyway-startup-fix.md`，V1.11.30 success=1，起服日志 `Successfully applied 5 migrations`）。

## 5. 用户回归清单（真机）
1. 起服 + 客户端，用有星之力的装备悬停：两态星应用 192 canvas（亮/暗）。
2. 有成长经验道具：经验行下方出现 192 原生进度条（按百分比填充）。
3. 有突破值的武器：tooltip 显示「突破上限武器 上限 +N M」（数值用黄色原生字模）；字模缺失时回退整行文本。
4. 卷轴差值行末尾 Summary/icon 小图标出现。
5. 抓包核对 0x3730 与标题伤害上限一致；来源端必须是当前端才可作验收证据。
