# 详细资料 19行×2列 = 38 标签逐格审计（2026-11-29）

底图权威来源：`layout_cn.json` 的 `dL_txt_N`（左列）/`dR_txt_N`（右列）真实烘焙文本。
代码映射：`IO/UITypes/UIStatsInfo.cpp` `dets[]`（row/L/R → StatLabel）+ `update_all_stats()`（StatLabel → 数据源）。

## 逐格对照（标签 ↔ 接线 ↔ 数据源 ↔ 结论）

| row | 底图标签 | 接线 StatLabel | 数据源 | 结论 |
| --- | --- | --- | --- | --- |
| L0 | 魔法攻击力 | MAD_RATE | 0x175 cps.mad_r | ✅ |
| R0 | 伤害 | DAMAGE_BONUS | 0x175 cps.dam_r | ✅ |
| L1 | 物理防御力 | DEFENSE | CharStats WDEF | ✅ |
| R1 | 额外伤害 | BLANK | — | ⚠️ 本端无独立"额外伤害"属性 |
| L2 | 魔法防御力 | MDEF_D | CharStats MDEF | ✅ |
| R2 | 最终伤害 | FINAL_DAMAGE | 0x175 cps.final_damage_percent | ✅ |
| L3 | 命中率 | ACC_D | CharStats ACC | ✅ |
| R3 | 首领伤害 | BOSS_DAMAGE | 0x175 cps.boss_dam_r | ✅ |
| L4 | 回避率 | AVOID_D | CharStats AVOID | ✅ |
| R4 | 无视防御率 | IGNORE_DEFENSE | 0x175 cps.ignore_pdr | ✅ |
| L5 | 手技 | HANDS_D | CharStats HANDS（手速，ActiveBuffs.cpp:65 注释"手速"） | ✅ 修复真实生效：Player.cpp:487 攻速公式加入 HANDS |
| R5 | 状态异常抗性 | STATUS_RESISTANCE | 0x175 cps.asr_r | ✅ |
| L6 | 攻击速度 | ATTACK_SPEED | CharStats.get_attackspeed（段值） | ✅ 归位（原误接 SPEED=移动速度） |
| R6 | 增益持续时间 | BUFF_DURATION | 0x175 cps.buff_time_r | ✅ |
| L7 | 施法速度 | CAST_SPEED | CharStats HANDS（本端=手技手速，同源不同标签位） | ✅ 修复：原 BLANK，现接 HANDS 真值 |
| R7 | 稳如泰山 | KNOCKBACK_RESISTANCE | 0x175 cps.stance_prop | ✅ |
| L8 | 移动速度 | SPEED | CharStats SPEED（默认100） | ✅ 归位（原误贴 row6"攻击速度"） |
| R8 | 道具掉落率 | ITEM_DROP_RATE | 0x175 cps.item_drop_prop | ✅ |
| L9 | 跳跃力 | JUMP | CharStats JUMP（默认100） | ✅ |
| R9 | 金币获得量 | MESOS_OBTAINED | 0x175 cps.meso_drop_prop | ✅ |
| L10 | 暴击几率 | CRITICAL_RATE | 0x175 cps.crit_rate | ✅ |
| R10 | 荣誉 | HONOR | CharStats get_honor | ✅ |
| L11 | 暴击伤害 | CRITICAL_DAMAGE | 0x175 cps.crit_dam | ✅ |
| R11 | 避免中毒 | POISON_RESIST | 0x175 extras | ✅ 框架通，源按需补 |
| L12 | 格挡率 | BLOCK_RATE | 0x175 extras | ✅ 天赋 T_BLOCK 已接源 |
| R12 | 避免致盲 | BLIND_RESIST | 0x175 extras | ✅ 框架通 |
| L13 | HP恢复 | BLANK | 客户端本地算 Stage.cpp:548-549 /10 | ⚠️ 切图需重算，暂留空（诚实） |
| R13 | 避免晕眩 | STUN_RESIST | 0x175 extras | ✅ 天赋 T_STUN_IMMUNE 已接源 |
| L14 | MP恢复 | BLANK | 同上 | ⚠️ 同 HP恢复 |
| R14 | 诅咒减免 | CURSE_RESIST | 0x175 extras | ✅ 框架通 |
| L15 | 避免流血 | BLEED_RESIST | 0x175 extras | ✅ 框架通 |
| R15 | 火焰抗性 | FIRE_RESIST | 0x175 extras | ✅ 框架通 |
| L16 | 避免点燃 | IGNITE_RESIST | 0x175 extras | ✅ 框架通 |
| R16 | 冰冷抗性 | ICE_RESIST | 0x175 extras | ✅ 框架通 |
| L17 | 避免冰缓 | SLOW_RESIST | 0x175 extras | ✅ 框架通 |
| R17 | 闪电抗性 | LIGHTNING_RESIST | 0x175 extras | ✅ 框架通 |
| L18 | 避免感电 | SHOCK_RESIST | 0x175 extras | ✅ 框架通 |
| R18 | 神圣抗性 | HOLY_RESIST | 0x175 extras | ✅ 框架通 |

## 本轮修正（2026-11-29 16:2x）

1. **手技 = 施法速度/攻速频率**：证据 `ActiveBuffs.cpp:65` 注释"命中/回避/手速"、`EquipStat.cpp:46` 老 GMS 遗留 stat 组、`Player.cpp:65` "HANDS"→EquipStat.HANDS。原 row7"施法速度"留 BLANK 是错——本端施法速度即手技(HANDS)，新增 CAST_SPEED 接 HANDS 真值。
2. **手技真实生效**：`Player.cpp:487 get_integer_attackspeed()` 原只用 attackspeed+武器速度，漏加 HANDS；本轮加入 hands（cap[0,100]）。HANDS 默认0（CharStats 未设，非 SPEED 的100），不会顶满攻速。系数取1:1 为保守可回退口径（无 REA/IDA 原生公式证据，真机验证后可调）。
3. **攻击速度/移动速度归位**（上一批 ac653305）：row6 ATTACK_SPEED、row8 SPEED，已修。

## 剩余诚实空位（非贴错，是真无源/需新机制）
- R1 额外伤害：本端无独立属性。
- L13/L14 HP·MP恢复值：客户端每10秒算一次（Stage.cpp:548-549），面板"每秒值"要 /10 且切图重算；服务端走客户端上报+autoban（HealOvertimeHandler:57），本轮暂留空，需专门做。
- 抗性格"框架通但值0"：13 extras 字段显示链接通，但部分病种天赋底图无对应格、未塞 extras（避免张冠李戴）；格挡/昏迷已有天赋源，其余按需补。

## 证据边界
全部源码级（layout_cn.json / UIStatsInfo.cpp / Player.cpp / CharStats.cpp / ActiveBuffs.cpp / EquipStat.cpp）。orange-wz MCP 本会话工具集未加载（全局已配，见 AGENTS.md），未做 IMG 词条复核。**真机未验**：手技是否真的影响攻速、施法速度是否显示，需重开客户端确认。
