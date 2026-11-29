# 天赋系统全量实现 Plan（2026-11-29，用户拍板 1A+2A）

## 目标与已确认决策
- 目标：角色通过道具/途径学习天赋→提升天赋等级→**真实**增强属性与抗性（图中初/中/高级约 40 项天赋）。
- 决策1=A：伤害加深类天赋走 0x175 下发给客户端公式算，**不改服务端伤害模型**（s9 基础 damage 来自客户端包）。
- 决策2=A：全量 40 项，分阶段实现；部分机制（免疫死亡/减MP耗/贫血流血）本轮未定位，分项如实推进。

## 解析证据要点
- 服务端已预留骨架：CombatStatSource.java:12 `TALENT`、TalentStatProvider.java:12-16 空 provide、CombatProfileService.java:32 已 register、:62 resolve 聚合。
- Modifier：CombatStatModifier.java:6-15 record(type,value,source,sourceId,priority)。
- DB 范式：AreaInfoDO.java:20-38（@Table/@Id Auto）+ AreaInfoMapper.java（extends BaseMapper）+ Flyway V1.9.x。
- 角色容器范式：Character.java:419 `Map<Skill,SkillEntry> skills`；:230 expRate；:286 combatStatProfile。
- 道具学习入口范式：SkillBookHandler.java:55-99。

## 天赋项 → 属性映射（40 项分类）
### A. 面板类（现成 CombatStatType，填 Provider 即生效，零改包）
物理强化→DAM_R；坚固意志→DAMAGE_REDUCE；持强之道→CRIT_DAM；无视防御→IGNORE_PDR；状态异常抗性(恋恋不忘/虚弱抗性)→ASR_R；天然渴望→ITEM_DROP；裂变→DAM_R；魔幻强化(魔法伤害%)→需新增 MAGIC_DAM_R 键。
### B. 非面板类（需单独通道）
- 逐病种无效(封印/黑暗/虚幻/昏迷/魅惑) → 新增抗性键 + Character.giveDebuff:2678 分支判定。
- 元素抵抗(魔法抵抗/体力抵抗) → 新增元素抗性键 + TakeDamageHandler 乘区。
- 体能锻炼(HP上限) → updateMaxHp(:577)；死丽而生(免疫死亡) → 机制待定位；精神焕发(经验) → expRate/gainExp(:3146)；痛苦训练(受伤转经验) → TakeDamageHandler:332 挂 gainExp；灵感之力(减MP耗) → 机制待定位；贫血/流血副作用 → 机制待定位。

## 任务分解
### 阶段1 — 数据层 + 面板类骨架（本次实现）
1. DB：`V1.9.13__create_talent.sql`（talent 表 id/characterid/talentid/level，UNIQUE(characterid,talentid)）+ `TalentDO.java` + `TalentMapper.java`。
2. Character：加 `Map<Integer,Integer> talentLevels` + `int talentPoints`，登录加载/变更写库（仿 skills）。
3. `TalentConfig.java`：talentId × level → (CombatStatType, value, rate) 配置表，覆盖 A 类天赋。
4. 填实 `TalentStatProvider.provide()`：读 talentLevels + TalentConfig → CombatStatModifier(TALENT, "talent:<id>:lv<lv>")。
5. 道具学习入口：仿 SkillBookHandler，道具使用 → 写表 + 内存 → refreshCombatProfile + sendCombatPanelStats。
6. 验证：`mvn -q -DskipTests compile` 通过。

### 阶段2 — 非面板类效果（后续轮次）
7. 新增 CombatStatType 键（魔法伤害%/逐病种抗性/元素抗性）+ Resolver/Profile/Caps/0x175尾部/客户端 CombatPanelStats+UIStatsInfo 全链同步。
8. 逐病种免疫挂 giveDebuff；减伤复用 TakeDamageHandler:301；经验走 gainExp；HP走 updateMaxHp；受伤转经验挂 :332。
9. 免疫死亡/减MP耗/贫血流血：先定位机制再实现（诚实标注未定位）。

### 阶段3 — 客户端天赋树 UI（后续轮次）
10. 独立 UITalent（树形节点+连线+逐级加点），资源走 Photoshop MCP（v83原生风格，1x，按 skill 门禁16），发包仿 VCore 0x3770 自造 TALENT_ACTION。
11. 客户端属性面板新显示位。

## 阶段1 进度（2026-11-29 10:56 已落地）
- ✅ Flyway `V1.9.13__create_talent.sql` + `TalentDO.java` + `TalentMapper.java` —— 服务重启后 information_schema 查 talent 表 cnt=1（已建）。
- ✅ `CharacterService`：加 `talentMapper` 字段 + 登录加载 talentLevels(:403后) + `saveTalent()` upsert。
- ✅ `Character.java`：加 `talentLevels` Map + `getTalentLevels()` + `learnTalent(id,lv)`（写缓存+落库+refreshCombatProfile+sendCombatPanelStats）。
- ✅ `TalentConfig.java`：8 项面板类天赋映射（物理强化/坚固意志/持强之道/无视防御/恋恋不忘/虚弱抗性/天然渴望/裂变 → DAM_R/DAMAGE_REDUCE/CRIT_DAM/IGNORE_PDR/ASR_R/ITEM_DROP，每级+2%，满级10）。
- ✅ `TalentStatProvider.provide()`：读 talentLevels + TalentConfig → CombatStatModifier(TALENT, "talent:<id>:lv<lv>")，已注册进 CombatProfileService。
- ✅ GM 命令 `@talent <id> <lv>`（TalentCommand.java + CommandsExecutor.java 注册）用于真机验证学习管线。
- ✅ `mvn -q -DskipTests compile` 退出码 0；服务端重启成功（10:56:50 北斗启动完成，8484 PID 278588）。

**阶段1 真机验收（待用户）**：GM 输入 `@talent 1 10`（物理强化10级）→ 角色详细属性"伤害%"应 +20%（DAM_R），证明天赋经 Provider→0x175 真实生效。面板类其余项同理。未真机验证前不宣称"属性已生效"。

## 阶段1 真机反馈与修复（2026-11-29 11:14）
用户真机 `@talent 1 10` / `@talent 4 10` 后发现**属性显示错位**（天赋确实进了 Profile，但画在错误标签旁：伤害%画到"魔法攻击力"、无视防御画到"魔法防御力"）。
根因：`UIStatsInfo.cpp` 的 v4 `dets[]` 的 L/R 列与行位**完全错乱**，与底图 `layout_cn.json` 的 dL_txt_N/dR_txt_N 标签顺序对不上（如底图 row0 L=魔法攻击力/R=伤害，旧代码 L=DAMAGE_BONUS/R=BOSS_DAMAGE）。
修复：按底图 19 行标签**完整重排** dets[]（MAD_RATE→魔法攻击力%行0、DAMAGE_BONUS→伤害行0R、DEFENSE→物防行1L、MDEF_D→魔防行2L、FINAL_DAMAGE→最终伤害行2R、ACC_D→命中行3L、BOSS_DAMAGE→首领行3R、AVOID_D→回避行4L、IGNORE_DEFENSE→无视防御行4R、HANDS_D→手技行5L、STATUS_RESISTANCE→状态抗行5R、SPEED→攻速行6L、BUFF_DURATION→增益持续行6R、KNOCKBACK_RESISTANCE→稳如行7R、ITEM_DROP_RATE→掉落行8R、JUMP→跳跃行9L、MESOS_OBTAINED→金币行9R、CRITICAL_RATE→暴击率行10L、HONOR→荣誉行10R、CRITICAL_DAMAGE→暴伤行11L，无源位用 BLANK 空串哨兵）。v4_detail_rows 同步与 dets 一致，移除无标签位的 MAGIC_D。
`build_stats_align_20261129.bat` EXITCODE=0，产物 `build-stats-align-20261129/MapleStory.exe`。
部署：用户关客户端后于 2026-11-29 12:00 执行 tools/_deploy_align.ps1。
**live exe SHA = build SHA = 5129870B9A562DC93B603C4CC7326F3FAB436B0D2028ADAB0298520482573C15**（8 秒后复核未回滚）。备份在 _backup_20261128_final/MapleStory.exe.bak6。
真机复验待用户：@talent 1 10 → 伤害% +20%（非魔法攻击力）、@talent 4 10 → 无视防御率% +20%（非魔法防御力）。

## 2026-11-29 12:10 战斗计算消费核对（用户问"初始值+增加值都参与战斗了吗"）
逐条核对面板显示源 vs 战斗公式消费点，发现并修复 3 处"显示真值但不进公式"缺口：
- 暴击率：面板 `cps.crit_rate`，但 Player.cpp:670 原用 `stats.get_critical()`（CharStats默认5%）→ 改为 synced 时用 `cps.crit_rate/100`。
- BOSS伤害：面板 `cps.boss_dam_r`，Player.cpp:691 原用 `stats.get_bossdmg()` → 改为 synced 时用 `cps.boss_dam_r/100`。
- 物理/魔法攻击力%：面板 `cps.pad_r/mad_r`，全库无消费 → Attack.h 新增 `attack_rate`、Player 按攻击类型填 pad_r/mad_r、Mob.cpp damage_rate 乘区旁加 attack_rate 乘区(1+x)。
真参与的（本来就对）：伤害%(damR→damage_rate→Mob:1127)、无视防御(ignorePDR→Mob:1055)、暴击伤害(critDam→critical_min/max→Mob:1140)、最终伤害(finalDamage→Mob:1118)；防御/命中/回避/手技走 CharStats.get_total 真参与；ASR/掉落/金币服务端结算客户端只显示。
`build_combat_20261129.bat` EXITCODE=0，产物 build-combat-20261129/MapleStory.exe。
部署：用户授权"下次直接关客户端"，CIM 查得占用进程 PID 101296（其余 Path 空的保护进程未碰），taskkill 关闭后执行 tools/_deploy_combat.ps1（备份 bak7→替换）。
**live exe SHA = build = 56DED1A249CA0D8FA158E654D1198618734BA303DAE536121B311585AACEBDF0**（8 秒后复核未回滚）。
⚠️ 双计口径：0x175(CombatStatProfile 由服务端 Potential/Flame 聚合) 与客户端 CharStats(PassiveBuffs) 是两套独立来源，synced 时用 0x175 权威覆盖、避免双计，与 damR 覆盖逻辑一致。

## 阶段2 第一批（2026-11-29 12:31）
按天赋树图逐项核对描述文字后实现/纠正：
- **逐病种免疫**（封印9/黑暗10/虚幻11/昏迷12/魅惑13）：TalentConfig.immuneDiseaseName(talentId)→病种名；Character.giveDebuff 入口遍历 talentLevels，命中则按 level×10% 概率抵抗（满级10=100%免疫）。零协议改动、服务端真实生效。
- **持强之道映射纠正**：原图文字"增加对普通怪物出现暴击的概率"→ 从 CRIT_DAM(暴伤)纠正为 CRIT_RATE(暴击概率)。
- 编译 `mvn -q -DskipTests compile` 过；服务端重启 12:31:54 启动完成、8484 PID 108860。

**数值口径（2026-11-29 12:47 用户拍板）**：底层 CombatStatModifier.value 是 int 百分比、天然支持最小 1% 粒度（封装层选择，不是底层限制）；天赋封装按**每级 +10%，满级10级=+100%**。抗性/免疫类经 cap=100 封顶（满级即100%免疫），增伤类 ADDITIVE 不封顶可超100%。TalentConfig 8 项面板类 perLevel 2→10，逐病种免疫本就是 level×10%。编译过、服务端 12:49:18 重启完成（8484 PID 78820）。
**重要认知纠正**：天赋图"魔法抵抗/体力抵抗"描述是"降低技能消耗的魔力/体力"（减消耗），**不是元素抗性**——之前按元素抗性规划是错的，已废弃该方向。
**阶段2 剩余**（挂点跨多文件/改核心结算，需分批谨慎）：HP上限(体力强化/体能锻炼/灵犀意志)、免疫死亡(死丽而生)、受伤转经验(痛苦训练)、伤害反弹(精神之甲)、减MP/HP耗(魔力削弱/贫血副作用)、掉落(坚固意志中级/天然渴望)、裂变/大宗师/精神焕发。
⚠️ 未做原因（诚实）：HP上限走 recalcLocalStats→reapplyLocalStats(Character.java:7773-7782)，涉及 transientHp 比例与 statWlock/prtLock 死锁窗口（:7844 注释明写跨角色反向锁顺序风险），硬塞增量易制造回归；减MP耗扣费点本轮未定位。这些需专门验证后再实现，不在未充分验证下盲目合入。

## 2026-11-29 13:38 阶段2闭环：0x175 尾部扩展字段序（两端强一致，钉死）
用户拍板服务端+客户端闭环做。0x175 尾部现 6 字段（itemDrop/mesoDrop/damageReduce/asrR/buffTimeR/stanceProp，s9 PacketCreator:8213-8218、客户端 CommonHandlers:100-109）。扩展 13 字段接在 stanceProp **之后**，固定序如下（服务端 writeShort 顺序 === 客户端 read_short 顺序，逐字对齐）：
| 序 | 字段 | CombatPanelStats 名 | 面板位 | 天赋源 |
| --- | --- | --- | --- | --- |
| 1 | fireResist | fire_resist | row15 R 火焰抗性 | T_FIRE_RESIST |
| 2 | iceResist | ice_resist | row16 R 冰冷抗性 | T_ICE_RESIST |
| 3 | lightningResist | lightning_resist | row17 R 闪电抗性 | T_LIGHTNING_RESIST |
| 4 | holyResist | holy_resist | row18 R 神圣抗性 | T_HOLY_RESIST |
| 5 | blockRate | block_rate | row12 L 格挡率 | T_BLOCK(20) |
| 6 | poisonResist | poison_resist | row11 R 避免中毒 | T_POISON_RESIST |
| 7 | blindResist | blind_resist | row12 R 避免致盲 | T_BLIND_RESIST |
| 8 | stunResist | stun_resist | row13 R 避免晕眩 | T_STUN_RESIST |
| 9 | curseResist | curse_resist | row14 R 诅咒减免 | T_CURSE_RESIST |
| 10 | bleedResist | bleed_resist | row15 L 避免流血 | T_BLEED_RESIST |
| 11 | igniteResist | ignite_resist | row16 L 避免点燃 | T_IGNITE_RESIST |
| 12 | slowResist | slow_resist | row17 L 避免冰缓 | T_SLOW_RESIST |
| 13 | shockResist | shock_resist | row18 L 避免感电 | T_SHOCK_RESIST |
HP/MP恢复值（row13/14 L）不占包：客户端本地算 Stage.cpp:548-549 `max*0.01*rec/10`（每秒），切图时 SetFieldHandlers 已保留0x175但本地rec需重算——显示层处理。
服务端 CombatStatProfile 用 extras Map 承载13字段（构造器只+1参，避免28参爆炸），PacketCreator 按上表固定序 writeShort；客户端 CombatPanelStats.h +13字段、CommonHandlers.cpp +13 read_short、UIStatsInfo.h/.cpp 三处同步。

## 验证门禁
-  Java 编译：mvn compile。
-  阶段1 验收：面板类天赋经 TalentStatProvider → 0x175 真下发（日志/抓包或真机属性面板变化）。
-  真机未验时如实声明；不拿旧 SHA 冒充已部署。

## 风险与回滚
-  DB 新增表为纯新增，不动既有表；Character 容器为内存缓存+写库，可回滚。
-  0x175 尾部若扩展需客户端同步，阶段1 不碰包结构（复用现有字段），风险最低。
-  天赋配置表数值需用户最终校核（本 Plan 用原生天赋树描述取值，具体每级数值待用户确认或按图 0/10 线性）。

## 产物
-  docs/features/talent-system-2026-11-29/（本 PLAN.md + 后续 evidence/notes）
