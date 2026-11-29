# 域4 技能战斗/特效 · 四源审计（2026-11-24）

> agent audit-skill 只读审计；三端 IDA HTTP 直连 health=ok hexrays=true（13337=Angel v83 权威 / 13338=095 / 13339=192）。逐条 file:line，未编译未真机。

## 候选差异

### 1. keydown/charge 蓄力状态机缺失（P2，可代码级修）
- 当前端：`Attack.h:135 charge=0` 全库零赋值；`AttackAndSkillPackets.h:79-80/185-202/307-308` 发包管道已通、注释自承无 keydown 状态机；`UI.cpp:343-349` 只有 one-shot 守卫，无 keyup→charge。
- 三端 IDA：083 `is_keydown_skill@0x4fb08f`（硬编码技能白名单）、`OnKey@0x94c856` keyup→`OnKeyDownSkillEnd`（:94cdec）、`OnKeyDownSkillEnd@0x95bedf`（:95bf2d charge=get_update_time()-start，clamp 30..上限 :95bf30/:95bf4a，分支 TryDoingMelee/MagicAttack 传 a7/a4=charge，失败 SendSkillCancelRequest@0x96d873）、`DrawKeyDownBar@0x95c3e3`（蓄力条 canvas）。
- s9：`AbstractDealDamageHandler.java:710-714` 九技能 `ret.charge=p.readInt()`，与当前端 `has_charge_field` 表一致（无 opcode92 但 charge 字段在位）。
- MinMS 蓝本：`SkillMacros.cpp:59-94` is_keydown_skill、`Stage.cpp:1665-1682` down/up、`Combat.cpp:1294-1326 start_keydown / :1328-1360 stop_keydown(charge_ms→apply_attack_cast) / :1258-1292 update_keydown(100ms 节流)`。
- 修法：移植 MinMS keydown 结构；Stage SKILL 分支 down→start / up→stop；stop 写 Attack::charge；蓄力条复用 DrawKeyDownBar 语义。只做本地表现+charge 赋值，不碰 opcode。属中等功能，真机手感待验。

### 2. special/tile 多段技能特效落点降级（P2，可修但需真机）
- 当前端：`Skill.cpp:185-186` 注释降级为原地动画，`:190` extra_nodes 含 special/tile，`:200-201` 取 extra["0"] 挂 ExtraNodeUseEffect；`SkillUseEffect.h:45-48` apply 无落点参数。
- MinMS：`Character/Skill.cpp:452-464 apply_tile_area_effects`、`Combat.cpp:2380-2430 apply_special_area_vfx`（splash/cast_range+怪 body pos 算 rel_at，顶50/底170，delay_ms）。
- 三端 IDA 一手落点函数本轮未命中（unresolved）。
- 修法：ExtraNodeUseEffect 加区域播放变体，落点从 AttackResult mob oid→body pos 取（对齐 MinMS rel_at）。中等渲染改动。

## 已闭环/真缺确认（closed）
- receiver/finish 三端真缺：083/095 find_regex n=0；192 n=13 全为 UI 任务词非技能特效。维持 finish 挂接无源自动跳过、receiver 不接。
- 暴击倍率 1.2/1.5 正确：083 `PDamage@0x78df87` 常量 dbl_AF29E0=100.0/dbl_AF82A0=10.0（get_bytes 实证），三端同结构；MinMS 1.5~1.75 属自研偏离，勿重开。
- A1 元素克制 / A2 finish 挂接（已修，源码仍在）。

## unresolved
1. special/tile 三端落点物理精确函数地址/数值时序（需从 show_attack_effect xref 反查）。
2. keyup→charge 的 wire 值是否需换算（MinMS 用原值，s9 只读 int 不校验；无真机抓包）。
