# 5/6 转技能关联逻辑汇总 + 083 移植计划（2026-11-30）

> 参照系：服务端=197 `E:\download\冒险岛TMS280\197\2026-05-16服务端带源码\server197\src\`；
> 客户端=192 IDA（注意：当前 MCP 13339 挂的是 `MapleStoryT.i64` 近似版，**非真192**，地址不可直接当192用；真192 IDB=`...怀旧岛192整合版\...\MapleStory.exe.i64` 未挂MCP）。
> 全部为源码/IDA静态证据，未真机点测/抓包。三路 subagent（job197-skillchain / job192-ida-skill / job192-mechanism）交叉印证。

## 0. 权威地基（三处矛盾已收口）
- **5/6转不改 job id**：192 `功能_快速转职.js:391-397`，5转=`forceCompleteQuest(1465)+gainVCraftCore(50000)+openUI(1130)`，无 changeJob；已是5转再点 `openUI(1130)`。192 无通用6转 changeJob（仅双刀433→434特例 :525-527）。
- **5/6转技能=V技能 `4xxxxxxx` 段**：197 `Skill.java:862-876` isVSkill → `id/10000 ∈ {40000,40001,40002,40003,40004,40005}`（如 40010000）；vcoreid=`1xxxxxxx` 段（`VCoreSkillEntry.java:119-121` getType=vcoreid/10000000-1：0技能核心/1强化核心/2特殊）。192 String/Skill 实测 316 个 `4xxxxxxx` 技能名节点。
- **`6000/15000.img` 是职业专属技能树**（KAISER=6000/幻影=15000），非冒险家5转；被否决的旧口径（Job113/114+6xxxxx）全部作废。

## 1. 技能赋予（197 铁证）
| 环节 | 证据 file:line |
|---|---|
| VCoreSkillEntry 结构 | `client/VCoreSkillEntry.java:5-16` vcoreid/level/exp/skill1/2/3/dateExpire/slot/index/lock；`:136-147` getSkill(slot) |
| 角色V核心容器 | `client/MapleCharacter.java:329` vCoreSkills；`:17175` addVCoreSkill；`:17272-17289` getVCoreSkillLevel（**slot==2 才算装备**） |
| 加载时融合技能表 | `MapleCharacter.java:1380-1395` 读vcoreskill表；`:1400-1443` 装备核心(slot==2)按extend写skills.put（type0/2满级、type1叠加）；`:1520-1526` V技能等级二次校正 |
| 外部赋予入口 | `scripting/AbstractPlayerInteraction.java:1784/1788 teachSkill`；GM加核心 `InventoryHandler.java:921-944` |
| 核心元数据 | `server/VCoreDataEntry.java:12,68-77` connectSkill；`MapleItemInformationProvider.java:613-625` 从WZ加载 |

**083简化版落点**：跳过V核心安装UI，转职时直接 `changeSkillLevel(4xxxxxxx, maxLevel)` 写满级技能进角色skills表（s9 对应 `Character.changeSkillLevel`）。不动 job。

## 2. 技能释放（197→083）
| 环节 | 197证据 | 083落点 |
|---|---|---|
| UseSkill发包 | ClientPacket SKILL_EFFECT(658)→`PlayerHandler.java:683-723 SkillEffect()` | 已有 `UseSkillPacket`（`Net/Packets/AttackAndSkillPackets.h:287`）、`SkillUseResultHandler` |
| 近战/远程/魔法 | `PlayerHandler.java:1498-1630` closeRange；`DamageParse.parseCloseRangeAttack`；ranged/magic handler 源码仅字节码注释（需decompiled补） | `Gameplay/Combat/Combat.cpp` 已有等价链路 |
| 消耗/冷却 | `MapleStatEffect.java:748-772/1330-1360` HPMPChange/calcMPChange；`DamageParse.java:243-252` applyCoolTime | 本端 `Gameplay/Combat/Skill.cpp` / `ActiveBuffs` |
| 客户端发包函数 | 192近似 `CUserLocal::DoActiveSkill_SkillUseRequest` @0x19586b0（nType=289） | 本端 `UseSkillPacket` opcode USE_SKILL |

V技能伤害**无独立分支**，走通用 DamageParse（`DamageParse.java:212` 仅 isVSkill 免反伤）。

## 3. 伤害计算
- 197 `DamageParse.java:68 applyAttack`、`:262-269 Modify_AttackCrit`、`:489/687/883 readLong(damage)`——**伤害主要客户端上报，服务端校验上限/合法性**（`maxdamage=chr.getStat().getCurrentMaxBaseDamage()` PlayerHandler.java:1529）。
- 技能damage参数 `MapleStatEffect.java:1871 getDamage`、crit系 `:2838-2852`、攻速 `SkillConstants.getAttackDelay`（DamageParse.java:255）。
- **083移植**：V技能(4xxxxxxx)复用现有攻击解析，无需新增伤害分支；只需确保 SkillFactory 能加载 4xxxxxxx 技能（WZ驱动，实测数据驱动无硬编码白名单）。

## 4. 特效/动画广播
- 197 `MaplePacketCreator.java:3060-3081 skillEffect()`（opcode SKILL_EFFECT=881，写charid/skillId/level/display/direction/speed）；`:3065` 神之子特殊分支。
- V核心特效 `VCoresPacket.java:74-84`（VCORE_ADD_SKILL_EFFECT=432）、`:45-53`（433）、`:62-72`（435）。
- 自身buff特效 `MapleStatEffect.java:3865-3867 EffectPacket.showBuffeffect`。
- 192近似客户端：`CUser::OnEffect` @0x187bc90 → `CUser::ShowSkillEffect` @0x186fab0（CAnimationDisplayer::Effect_SkillUse）；`SKILLENTRY::GetEffectUOL` @0x519050；伤害特效 `CField_Battlefield::OnDamageEffect` @0x914a80、`CMob::HITEFFECT`/`DELAYED_DAMAGE_EFFECT` @0x50f3f0~0x50f470。
- **083落点**：已有 `SkillEffectHandler`（`Net/Handlers/MapObjectHandlers.h:169`）、`SkillUseEffect.cpp`、`Char::show_skill_effect`（`Character/Char.cpp:223-258`）、`Combat.cpp:318-323`。V技能特效复用此链，只要WZ有对应 img 节点即可播放。

## 5. 状态/buff
- 197 `MapleStatEffect.java:882-906 applyTo` → `:3362+ applyBuffEffect`；`MapleBuffEffect.java:294-306 giveBuffPakcetMake`（GIVE_BUFF=115）。`isVSkill()` 强制豁免 buff 时长加成（`:1720-1730`）。
- 083有等价 buff 系统（ActiveBuffs/Stat Buff handler）；V技能buff走通用路径。

## 6. VMatrix协议（083移植的协议主体）
- 197收 opcode：`VMATRIX_MAKE_REQUEST(931)`/`VMATRIX_HELP_REQUEST(932)`/`OPEN_VCORESKILL_MENU(933)`/`MAKE_VCORE_GEM(934)`；子码 `VCoreOpcode.java:5-19`（装备0/卸下1/移动2/强化4/分解5/批量6/制作7/栏位增强9/扩展10/初始化11/锁定13/解锁14）。
- 197发 opcode：`VCORE_LIST_UPDATE(431)`/`VCORE_ADD_SKILL_EFFECT(432)`/`VCORE_SKILLEXP_RESULT(433)`/`VCORE_ADD_PIECE_RESULT(434)`/`VCORE_ADD_SKILL_RESULT(435)`/`VCORESKILL_MENU(436)`/`MAKE_VCORE_GEM(440)`。
- **字段布局** `VCoresPacket.java:101-126 writeVCoreSkillData`：核心列表 writeInt(size)，每核心[key,常数201327833,vcoreid,level,exp,slot,skill1,skill2,skill3,index,dateExpire(long),lock(byte)]；槽位列表 writeInt(size)，每槽[index,key,extend,unlock]。
- 083现状：已有 VCore 壳 `0x3771/0x3772`（`PacketSwitch.cpp:492-493/935-936`，`Net/Handlers/VCoreHandlers.cpp`），但**是否字段兼容197未验**——需真机抓包核对。

## 7. DB存储
- 197 `vcoreskill` 表（`sql/chms.sql:244261-244277`）：id/characterid/vcoreid/level/exp/skill1/2/3/dateexpire/slot/index/lock；`vmatrixslot` 表（`:251027-251035`）：characters_id/slot/extend/unlock。读写 `MapleCharacter.java:13780-13804`。
- 083若走"转职即满级"简化版，可**不建V核心表**——直接用现有 skills 存储（`character.skills` 字段）写 4xxxxxxx 满级技能；此为简化版相对197的最大裁剪。

## 8. 083 移植计划（简化形态：转职即给满级技能）
用户决策：不做完整V矩阵核心系统，转职即给满级技能。按此裁剪：

### 阶段A 地基（不改job）
1. 服务端 `快速转职.js`（s9 zh-CN）修执行层：删掉错误的 113/114 changeJob 逻辑，改为按职业派发 `4xxxxxxx` V技能满级；job 字段不动。
2. 服务端技能id来源：从 197 `wz/Skill.wz/40000.img.xml` + 192 String/Skill 的 316 个 `4xxxxxxx` 节点，按职业分组导出技能id（不臆造）。
3. 客户端技能栏：按 skill id（4xxxxxxx）显示，不依赖 job 变化；复用现有 tab，V技能归入对应转职tab或新增"V技能"tab（需用户确认UI形态）。

### 阶段B 技能赋予与下发
4. 服务端 `changeSkillLevel(4xxxxxxx, maxLevel)` 写入角色skills（复用现有API，免建vcoreskill表）。
5. 服务端 `addSkillInfo`/`updateSkill` 确认能下发 4xxxxxxx（197 MaplePacketCreator 已验证格式，s9 `PacketCreator.java:833-861/3958-3968` 复用）。
6. 客户端 `UpdateSkillHandler`（`PlayerHandlers.h:82`）确认能接收并写入本地技能表。

### 阶段C 释放/动画/伤害/特效验证
7. 复用现有 `UseSkillPacket`/`Combat.cpp` 攻击链/`SkillEffectHandler`/`SkillUseEffect`/`Char::show_skill_effect`——V技能无需新链路，只要WZ资源齐。
8. 资源：从197/192导入 4xxxxxxx 技能 img（icon/effect/spine）到083 live，走 orange-wz 跨key转换（AGENTS.md §3.1），本端 probe/短启。
9. 真机点测：转职能学技能、能释放、动画/伤害/特效正常。

### 关键裁剪与风险
- 不做：V核心安装/强化/栏位/锁定12子码、vcoreskill/vmatrixslot表、VMATRIX 931-934/431-440 全协议（083现有0x3771/0x3772壳可保留但不接）。
- 简化代价：无核心强化/被动成长，技能固定满级——用户已确认接受。
- 风险：4xxxxxxx 技能在083 WZ的 effect/action 兼容性需逐技能验证；192 IDA是近似版，真192 VMatrix地址未取（不影响简化版，因简化版不接VMatrix）。
- 真机/抓包/WZ节点存在性（192侧316个4xxxxxxx已实证）逐项标注。
