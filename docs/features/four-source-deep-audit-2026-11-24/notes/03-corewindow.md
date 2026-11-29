# 域3 核心窗 UI + 布局样式 · 四源审计（2026-11-24）

> agent audit-corewindow 只读审计；三端 IDA health=ok 逐字反编译；未改文件/未编译/未真机/未采信截图。端口 health 实测 13337=Angel（corewindow README「13339=Angel」旧映射失效）。

## 真差异（四源 §D「核心窗已闭环」浅覆盖漏掉）

### D-1 背包整理/扩展/收起按钮三端语义分叉（P1，版本分叉，需裁决）
- 当前端 `UIItemInventory.cpp:609-614,1180-1190`：按 v83 口径 0x7D5/0x7D6/0x7D7 只留悬停文案，不发明控件。
- 三端：Angel `CUIItem::OnChildNotify@0x81d01f` 逐字——0x7D4=SP_698_ITEM_SORT / 0x7D5=SP_4501_EXPAND / 0x7D6=SP_4502_COLLAPSE / 0x7D7=SP_4504，**全是 tip 文案（非按钮）**；095 `CUIItem::OnButtonClicked@0x7CC4F0` 逐字——0x7D5/0x7D6→`Toggle()`@0x7cc51e、0x7D7→SendMigrateToShopRequest@0x7cc569，**是真实按钮**；192 SP_4502 字符串缓存 0 命中。
- 判定：v83 权威下当前端无错；但四源"主干一致"在 095 分叉处不成立。P1 高版本缺口。
- 修法：先裁决目标版本——锁 v83 保持现状+回写文档注明"0x7D5+ 在 095 是按钮、v83 是 tip"；锁高版本则补两颗 Toggle 钮+0x7D7（需 s9 MigrateToShop 后端确认）。**未裁决不改**。

### D-2 首开居中判据分裂 + KeyConfig 遗漏（P2，可修）
- 两套判据并存：`UIDragElement.h:103-119 center_if_position_unset`（判"坐标==默认⇒未拖动"，覆盖 Stat/Equip/Item/Shop/Option 等 30+）vs `LayoutPolicy::Center+center_on_screen`（QuestLog `UIQuestLog.cpp:244-249`、NpcTalk `UINpcTalk.cpp:1658-1671` 无条件居中）。QuestLog 在 1280×720 特意保留 PosQUEST 原始坐标，其它档位才居中。
- KeyConfig **没进居中名单也无"故意不居中"注释**（`UIKeyConfig.cpp:70` ctor 只 `UIDragElement<PosKEYCONFIG>()`），默认 `(144,144)`（`Configuration.h:852`）→判**遗漏非有意**。
- 三端：Angel `CUIStat::OnCreate@0x8c4c7f` 构造顺序无显式位置赋值；`CUIKeyConfig::OnButtonClicked@0x8335d0` 5 分支与居中无关。095/192 CUI* position init 未取到。
- 修法：KeyConfig ctor 加 `center_if_position_unset(dimension)` 一行；QuestLog 统一判据需裁决是否放弃 1280 特例。简单功能，可低风险修。

## closed（逐行复核属实，勿重报）
- Tooltip 星力/附加/潜力全在位：`EquipTooltip.cpp:310,394-447,690-706,894`。
- 装备槽位不变量：`UIEquipInventory.cpp:713-716` 枚举==官方 BodyPart 绝对值 + `from_wire_bodypart()` 归一化（按 MEMORY.md 不重开）。
- MapleButton 四态：`MapleButton.h:44-45`/`.cpp:55-96`（textures[4]/animations[4]、缺态回退 normal）；Angel `SetArrangeButton@0x81e3a6` 三偏移同构；`TwoSpriteButton.cpp:42-52` 二态符合原生。
- NPC 排版：`UINpcTalk.h:116-192` IDA 锚点 + `.cpp:1658-1671` reanchor 修老硬编码 + MoreTalk 全分支；Angel `CScriptMan::OnScriptMessage@0x74660A` msgtype 0/1/2/3/4/7/8/13/14，当前端 TalkType 覆盖 0/1/2/3/4/7/8/12/13，缺 5/6/9/10/14（属 B 类高版本缺口，非排版缺陷）。
- L1-L4 布局静态判定 PASS（色区/安全区/边距/兄弟对齐），L5 无核心窗原生样板 unresolved。

## unresolved
1. 三端 CUIStat/CUIEquip/CUIItem 原生 position init 默认值（Angel 精选函数不含 CUIWnd 基类构造，xref 仅 vtable 数据引用 0xb3b914）。
2. MinMS CUIItem 0x7D5+ 分支 / UINpcTalk 深分支未挂源。
3. KeyConfig 不居中是否为历史有意决策（无注释无文档，按无证据判遗漏；若 lead 有历史记录以之为准）。
