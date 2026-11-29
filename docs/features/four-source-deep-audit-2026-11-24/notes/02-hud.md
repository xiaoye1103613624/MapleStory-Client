# 域2 HUD/StatusBar/快捷栏 · 四源审计（2026-11-24）

> agent audit-hud 只读审计；三端 IDA HTTP 直连 health=ok（13337=Angel v83 权威/13338=095/13339=192）；orange-wz v1.157.49@10012 握手成功。逐条 file:line，未编译未真机。

## P1 可修（零风险，现成组件）

### D2 技能 CD 遮罩：整格二元黑 → 精确比例（建议立项）
- 当前：`UIStatusBar.cpp:3352-3366`，:3364 `ColorBox(30,30,BLACK,0.6f)` 整格覆盖（仅判 remaining>0）；:3353-3354 注释自承本端 SkillData 不解析 cooltime。
- **决定性发现（本轮交叉取证）**：
  - 本端已有精确比例组件 `IO/Components/IconCover.cpp:22-58` —— cover=ColorBox(30,30,BLACK,0.6f)，:29 scalestep=TIMESTEP/duration，:44-57 draw 按 `interheight=30*interyscale` 顶部裁切，COOLDOWN 态 yscale 1→0（:74-83）；`UICooldownList.cpp:15-18/82-89` 已在用（duration_ms）。
  - 总时长 total 已全链路下发：`Net/Handlers/PlayerHandlers.cpp:396-406` AddCooldownHandler(OP 234) 读 int skill_id + short cooltime(秒) → `Player::add_cooldown`(秒×1000 存 cooldowns[skill_id]) + `UICooldownList::add_cooldown`；`Player.cpp:972-997` 有 add_cooldown/get_cooldown_remaining/cooldowns map。
  - orange-wz 实测 live `Data/Skill/1112.img` 内 `skill/.../common/cooltime` 真实存在（type=STRING_PROPERTY）；`SkillData.cpp:293` 明确忽略的是 overlay field6 cooltime，common 路径另说。
- 判定：**数据链路 total 已全通，只差快捷栏这一处没接 IconCover**。修法：UIStatusBar.cpp:3361-3366 技能分支把整格 ColorBox 换成 `IconCover(IconCover::Type::COOLDOWN, total_ms)` 实例 draw(position)；total 优先用 234 包 cooltime 秒（避免双源冲突），不动 WZ 解析。
- MinMS 同构：`UIStatusBar.cpp:440-459`（remain/total→h=30*frac→ColorBox(30,h) 顶裁）。
- 三端：Angel v83 find_regex cooltime/CoolDown=0（v83 CD 靠 SKILLENTRY+icon 精灵帧 sub_8E0634@0x8de76b，无数值罩）；192 cooltime 字段在位（0x2450e04 等）；095 未命名。无三端统一数值罩可照抄，但 MinMS+本端 IconCover 已给出精确做法。
- **Lead 复核补充（接线面）**：本端 `Player.h:120-124` 只有 `add_cooldown/get_cooldown_remaining`，**没有 `get_cooldown_total`**（IconCover 精确比例需要 total）。故真正接线需：①Player 增 cooldown_totals map，`add_cooldown` 时同存 total；②暴露 `get_cooldown_total(skill_id)`；③UIStatusBar.cpp:3361-3366 用 `IconCover(IconCover::Type::COOLDOWN, total_ms)` 替换整格 ColorBox。仍是小改动，但非零接口——审计"zero-risk 纯接线"表述需修正为「小改动（+1 接口 +1 成员）」。
- 真机未验。

## closed（勿重报）
- D1 多分辨率居中偏离：用户锁定决策（`HudLayout.h:7-9/31/38-39/82-98`、`UIStatusBar.cpp:278-279/2288-2289`）。Angel `CUIStatusBar::SetStatusValue@0x8d82b8` 固定 800×578 左上绘（0x8d8302），MinMS `quickslot_position` 右下贴边，均无居中——但用户明确要过宽居中，非缺陷。未来要回归原生只需 `hud_center_x` 恒返回 0（单点），但会破坏当前 oracle，严禁盲改。
- D3 HP/MP/EXP 条：`UIStatusBar.cpp:3190-3208` 满级 clamp/溢出守卫已修（Wave1）；Angel sub_8D850B@0x8d850b 整数比例裁切同源。
- D4 QS 拖拽复位/ITEM 键/聊天三态：已闭环。Angel `GetShortCutIndexByPos@0x8de8d5`(a1-647/a2-427,32×32)、`SetChatType@0x8d4a6d` 三态逐字；chat-angel-calibration 2026-11-12 已实施。

## unresolved
1. 095/192 StatusBar 精确 EA（高版本 IDB 未命名 CUIStatusBar 族）——Angel 权威全函数已逐字，不阻塞。
2. Angel v83 无"精确比例黑罩"原生实现（精灵帧方案），三端无统一数值罩。
3. common/cooltime 读取路径是否别处已读未确认——但 UI 修复不需依赖 WZ（234 包已下发 total）。
