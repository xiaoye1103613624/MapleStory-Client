# 5/6转完整效果链路移植交付（2026-12-01 11:41）

> 用户授权"按197+192权威链路完整移植，资源不足看282"，拍板全职业一次性+DXT5直用+282原生动画帧。本交付为源码+资源+部署闭环，**真机未验**。

## 已部署
- 客户端：全量Rebuild EXITCODE=0，产物 `e712e48a0c531874d8bd431e48120dbb4ba4072f256f83992ef23769cc34c3bf`，live SHA T+8s一致，备份 `_backup_fullvskill_20261201_114048\`。
- 服务端：mvn compile+package EXITCODE=0，jar `2ce4f2d7…`，重启完成（33.593s，端口8484/8686 OPEN，无异常）。

## 资源（66/66全成功，§3.1硬门禁）
- 3路并行：full-resource-export 导出52个5转（192 Skill_019~023.wz，208MB）+14个6转（282 _Canvas分卷，50MB），全部 create_img_file(GMS)+copy_paste+save_as+batch_convert_key(verify:true)，probe抽样真PNG（400011001 summon/summoned/0=52×176 DXT5、1141500 hit/0/0=164×212 DXT5、common damage=320+12*x）。
- lead 合并成19个标准namespace img（40001~40005.img/skill/<id>、114/124/...img/skill/<id>），probe结构+像素通过后导入live（备份 `_bak_fullvskill_20261201_113312\`）。

## 三路引擎改动
### 服务端（full-engine-srv，详见 BeiDou-Server_s9/docs/features/vskill-6th-2026-12-01/README.md）
- isVSkill：Skill.java:97/101 + HexaMatrixConstants.java:608-615（516个6转ID精确集合）。
- 6转WZ：51个img分卷XML，1141500权威字段（attackCount14/mobCount15/damage232+8*x/areaAttack/action6thSpiritCaliber）从282 XML复制；其余49职业框架(maxLevel30)。
- StatEffect/Factor.loadVSkillEffectFromCommon 覆盖6转；getAttackCount(chr)/getMobCount(chr) 叠加链（197口径，VCore加成点返回0因s9无数据源）。
- 释放路由：SkillEffectHandler:87 VSkill不丢弃 + showEffect_SkillUse(PacketCreator:3917)；碰撞沿用damage handler避免双冷却。

### 客户端（full-engine-cli）
- SkillData.h:147-156 getter + cpp:50公式求值/248-275 common→Stats合成(修段数0)/571现场查根(5转summon/6转hit)。
- Skill.cpp:53-81 VSkill判定 / :104-112 VSkillUseEffect挂NoUseEffect兜底位(零回归) / :425-437 hitcount强制取attackCount。
- SkillUseEffect.h:106-113 / cpp:134-147 实施放特效（5转summoned帧/6转hit帧）。
- 召唤渲染/伤害数字/6转hit帧：MapSummon.cpp:41-52、MapObjectHandlers.cpp:1443-1678、Combat.cpp:702/740、SingleHitEffect.cpp:24 历史已通，未改。
- 蓝军自检修复：VSkillUseEffect 无条件覆盖会误伤带summon/hit的经典技能，已加 has_common_formulas+无level 守卫并挂兜底位。

## 诚实的剩余缺口（未做，非"都实现了"）
1. **49职业6转真实数值**：282 evidence仅114/1114两职业完整XML，其余无权威源→框架可用但伤害默认100/段数1，需补权威WZ才生效（禁臆造）。
2. **SUMMON_ATTACK逐段广播**：s9的SummonAttackEntry是单段结构，无197 AttackPair多段→召唤类6转逐段广播未实现。
3. **VCore段数加成**：s9无attackCount/targetPlus数据源，扩展点返回0。
4. **全屏/ForceAtom/AreaAttack**：本批5转是召唤技不需，但体系未接（服务端单独项）。
5. **真机未验**：全部源码/资源/编译证据，未发包点测/抓包——释放→召唤动画→段数伤害→特效需用户当前端验收。
6. 并发会话可能覆盖live exe，验收时实时核SHA（本次 e712e48a）。

## 复盘
弯路：多次"没查全就说没有"（BtBag/扩展背包UI/6转动画帧），每次都是用户质疑后彻查才发现资源就在参考包。规律：资源存在性必须查live全目录+所有分卷，下钻到叶子节点（如hit/0/0双层），不能看顶层节点类型就下结论。
