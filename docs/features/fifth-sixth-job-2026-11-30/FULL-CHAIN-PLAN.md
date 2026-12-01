# 5/6转完整效果链路移植 Plan（2026-12-01，待用户拍板）

> 用户授权"按197+192权威链路做完整移植，资源不足看282"。本 Plan 是一次性完整任务计划（skill 门禁要求 Plan 模式），未写业务代码。

## 数据源突破（Phase 0 已完成，实证）
- **5转**：192 `Skill_019.wz/40001.img/skill/400011001` = 373节点（59帧召唤动画DXT5 + common 13项公式 damage=320+12*x/attackCount=6/mobCount=8 + action/weapon/req/psd）。orange-wz零IV+128B可解析。
- **6转**：282 服务端 rar `data/wz282/Skill.wz/Skill/114.img.xml` = `1141500` 完整数据（info.type=1/areaAttack=1、action=6thSpiritCaliber、common: maxLevel30/mpCon1200/mobCount15/**attackCount14**/cooltime360/damage=232+8*x）。**已提取到 evidence/tms282/skill/**。无需解析282客户端PKG1（orange-wz对其分页解析有边界）。
- 282客户端Data.wz/Packs/*.ms用AAAAAA==+128B load成功但节点全空（PKG1分片支持限制），故6转走服务端XML dump路线。

## 目标（对齐197/192权威24项清单）
A识别层：isVSkill判定+VSkill路由+vSkill标记
B资源层：effect/summon动画/common公式/action/weapon/req/psd 全套
C释放层：PlayerHandler handleSkillEffect→VSkill召唤/叠加/冷却→EffectPacket广播
D伤害层：attackCount段数+mobCount+numAttackedAndDamage解析+SUMMON_ATTACK逐段广播+afterAttack回调
E特效层：召唤动画帧驱动+ForceAtom/AreaAttack框架（本技能是召唤技，ForceAtom按需）

## 一次性任务分解（有序，含依赖）
### 1. 客户端资源层（192→083，跨key ± 零IV→GMS TSPHKw==，§3.1硬门禁）
- 1.1 从192 Skill_019.wz 提取 400011001（及每职业同类5转技能）完整子树：summon 59帧 + common + info/action/weapon/req/psd → batch_convert_key(verify:true) → 导入 live 40001.img（替换现有icon-only版本）。
- 1.2 客户端 SkillData 补 animation/effect getter；Skill.cpp 工厂对有effect节点技能生成真实 Effect（替代NoUseEffect）；is_attack() 按 hit/ball 恢复；段数 hitcount=stats.attackcount 有数据后生效。
- 1.3 （若资源体积/兼容性允许）6转1141500 从282 XML→083 img 反向构造 effect 节点（XML→IMG 工具链需确认）+ 同样的 SkillData getter。

### 2. 服务端引擎底座（s9，参照197）
- 2.1 isVSkill() 公共判定（SkillConstants/Skill/多 handler），id/10000∈40000-40005 + 6转段。
- 2.2 StatEffect.loadVSkillEffectFromCommon 扩展到6转段（114/1114/…），6转 WZ 补齐真实 common 字段（damage/attackCount14/mobCount15/cooltime360）替换空壳。
- 2.3 getAttackCount(chr)/getMobCount(chr) 叠加链（197 MapleStatEffect:1890-1989 移植）。

### 3. 释放/伤害/特效链路（两端）
- 3.1 服务端：VSkill 路由 + handleSkillEffect（召唤/叠加/冷却）+ EffectPacket.showEffect_SkillUse + SUMMON_ATTACK逐段广播 + afterAttack回调。
- 3.2 客户端：接受 SUMMON_ATTACK/EffectPacket，驱动召唤兽动画帧与伤害数字。
- 3.3 ForceAtom/AreaAttack 框架（如目标技能实际需要；400011001是召唤技不用，但体系要支持）。

### 4. 验证/产物
- 两端编译；6转/5转各抽样1技能真机发包点测（释放→召唤动画→14段/6段伤害→特效）；live SHA核对；归档 evidence/patches/文档。

## 决策点（用户已拍板 2026-12-01）
1. **范围**：全职业一次性全做（13×4个5转 + 14个6转）。
2. **6转动画帧**：用户质疑"不是在客户端资源中吗"——彻查证实用户对：282 `Data/Skill/_Canvas/_Canvas_005.wz/114.img/skill/1141500/hit/0..10/<层>` 有真PNG帧（hit/0/0=164×212 CANVAS真PNG），各职业6转id分布在_Canvas_001/003/005/021/031/043/058/078/086/092。6转原生动画帧可得，无需复用5转。
3. **DXT5**：用户拍板直接用DXT5原帧——083源码 `Util/WzRuntime.cpp:485-488/684-688` squish::kDxt5 完整支持（前序"不支持"是orange-wz硬编码名单误判），192动画帧不转格式直接导。

## 前置验证全部通过（2026-12-01）
- 5转动画帧：192 Skill_019.wz 内嵌可读（59帧DXT5）✅
- 6转动画帧：282 _Canvas_005.wz hit帧真PNG ✅
- 6转数值：282服务端rar 114.img.xml（attackCount14/mobCount15/damage=232+8*x/areaAttack）✅
- DXT5：083源码支持 ✅
- **无剩余卡点，可进入实现阶段。**

## 诚实边界
- 以上为源码/资源证据+Plan，未写业务代码、未真机。用户确认决策点后再开工。
