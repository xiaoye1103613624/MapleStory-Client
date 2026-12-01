# 5/6转技能完整效果链路审计（2026-12-01，READ-ONLY）

> 用户问"各职业5、6转技能释放、特效、全屏动画、伤害、段数效果等完整链路都已实现了吧？对比高版本还有不一致的嘛？"
> 结论：**没有实现完整链路。当前只做了"赋予满级+图标+技能栏显示"，战斗核心（攻击判定/特效/段数/全屏）是空壳断链。** 三路只读审计（服务端/客户端/197权威对照）+ orange-wz 节点实证，全部源码/配置证据，真机未验。

## 决定性节点证据（orange-wz 实测）
- 083 live `40001.img/skill/400011001`：**只有 icon 一个节点**（1项）。
- 083 live `114.img/skill/1141500`：**只有 icon 一个节点**。
- 4转对照 `112.img/skill/1121008`：icon/iconMouseOver/iconDisabled/level/effect/hit/action/masterLevel（8项）。
- 192 权威 `Skill_019.wz/40001.img/skill/400011001`：19顶层项、summon 59帧动画(DXT5)、common 13项公式(damage=320+12*x, attackCount=6, mobCount=8, time=60+d(x/2)...)、action/weapon/req/psd 等——约373节点。083 缺 ~370/373（99%）。

## 逐条结论（已实现 / 空壳 / 缺口）
| 链路项 | s9/083 现状 | 197/192 权威 | 定性 |
|---|---|---|---|
| 技能赋予（满级下发） | changeSkillLevel 满级 + UPDATE_SKILLS + 5/6转tab显示 | — | ✅ 已实现（外壳） |
| 技能 icon 显示 | 40xxx/114.img 有 icon，SkillData.get_icon 可用 | icon×3 | ✅ 已实现 |
| isVSkill 身份判定 | **全局零命中** | SkillConstants.java:5719 + Skill.java:862 等十余处 | 🔴 系统性缺口 |
| 5转 effect 数据 | 40001.img.xml 有 damage/effect/data（真实数据），但**客户端img没导effect** | 192 端 effect 208节点 | 🟡 服务端数据有、客户端资源缺 |
| 6转 effect 数据 | 114.img.xml 只有 common/maxLevel=30，**无 damage/effect/attackCount/cooltime** | 197 Hexa 体系 | 🔴 纯空壳，getEffect 会 IndexOutOfBounds |
| StatEffect 公式解析 | StatEffect.java:244-265 parseEval 读13字段（仅40000-40005分支） | MapleStatEffectFactory:33-127 全字段 | 🟡 解析骨架在、6转分支缺 |
| 释放链路 | Skill.cpp:52-89 无 effect→NoUseEffect(空apply)；SkillData 无 animation/effect getter；is_attack()=false→走 UseSkillPacket 分支**不发AttackPacket** | PlayerHandler:712→VSkill:1986-2005→EffectPacket.showEffect_SkillUse | 🔴 核心断链，无伤害 |
| 段数 | Skill.cpp:398 hitcount=stats.attackcount，无level节点→0段 | MapleStatEffect:1890-1944 getAttackCount(chr) 含VCore加成 | 🔴 空壳/段数0 |
| 全屏动画/ForceAtom/AreaAttack | **全仓零命中** | ForcePacket:340-424 + userRandAreaAttackRequest:5721 | 🔴 缺口（注：400011001本身是召唤技非全屏技） |
| 特效下发 | SkillEffectHandler:46-79 白名单21老职业，5/6转落default丢弃；无SkillUseEffect.java | EffectPacket.showEffect + EffectOpcode | 🔴 缺口 |
| 伤害数字/表现 | DamageNumber通用逐位图可用 | 同 | ✅ 通用（但无伤害输入） |

## 5转技能本质（197/192权威纠正）
400011001（燃灵之剑/剑魂）**是"召唤兽型VSkill"**：192端资源是召唤兽动画帧（summoned/move/attack1/attack2/stand 59帧DXT5）+ SUMMON_ATTACK 包驱动，不是屏幕居中全屏动画。197走 applySummonEffect/applyBuffEffect。判断一致性时别把"召唤技"当"全屏动画技"。

## 与高版本不一致总表
1. 识别层：isVSkill 体系整体缺（横跨伤害/冷却/buff/特效）→ 系统性缺口。
2. 资源层：083 只有 icon，192 有完整 summon 动画+common公式 → 缺99%节点。
3. 释放层：s9 无 VSkill 路由/释放特殊处理 → 空壳。
4. 伤害层：段数0、无SUMMON_ATTACK逐段广播、attackCount(chr)叠加链缺。
5. 特效层：特效包被白名单丢弃、ForceAtom/AreaAttack全缺。
6. 6转更严重：WZ只有maxLevel，loadFromData 不进40000-40005分支→无effect对象→getEffect抛异常。

## 诚实边界
- 全部源码/XML/节点静态证据，**未真机发包点测、未抓包**。
- 本报告只审计不改代码；要补齐是"完整VSkill体系移植"级大工程（客户端资源导入59帧动画+effect节点、服务端isVSkill底座+段数链+特效下发、6转真实WZ数据），非单点修复。
- 真机验收需用户确认；声明部署前实时核live SHA（登录器回滚）。
