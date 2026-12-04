# 5/6转全维度 + 自动切换分类 取证（2026-12-04）

> 用户要求：①自动切换目标分类背包 ②确认5/6转每职业技能数/等级提升/每级属性/特效动画全屏/伤害闭环。四路READ-ONLY取证，真机未验。

## 一、5/6转技能数量（纠正lead错误口径）
- **纠正**：快速转职.js FIFTH_JOB_SKILLS 实际列13职业（112/122/132/212/222/232/312/322/412/422/512/522/434），非lead说的3职业（:321-335）；SIXTH_JOB_SKILLS列14职业（:366-372）。
- **两个层级必须分层**：
  - 5转"职业专属主动技"40001~05.img：脚本每职业4个代表技（非全量）。
  - 5转"V核心技能池"VCore.img/JobSkill：每职业7-15个（hero112=10/黑骑132=8/火毒212=13/双刀434=15等），197 VCore.img.xml权威。技能等级上限25(MatrixConstants:56 GRADE_MAX=25)，核心等级上限50。
  - 6转：282 SixthJobSkillConstants.java:36-88 52条origin + :145-164派生H2(H1+3)。每职业至少H1+H2双技能，TSV每职业6行connectSkill。本端每职业仅1个H1 → **缺H2(ascent)及其余connectSkill**。
- **等级机制**：5转默认核心等级→skill level上限25，本端changeSkillLevel(25)一步满级（结果等价）；6转maxLevel=30（HexaMatrixConstants:27），Sol Erda升级，本端changeSkillLevel(30)+Hexa强化"简化不增益"（HexaMatrixService:156-166）。
- **每级属性**：StatEffect.loadVSkillEffectFromCommon:250-285 + DataTool.parseEval:156-193 按level求值，已对齐197。例400011027 damage=400+16*x（lv1=416/lv25=800），attackCount固定14。无差距。

## 二、特效/动画/全屏（关键缺口）
- 客户端施放链：Skill.cpp:68 `is_vskill=has_common_formulas && level.size()==0`；:72-75 anim_id（有summon→summoned/有hit→0）；SkillUseEffect.cpp:160-236 VSkillUseEffect逐帧校验+黑帧兜底Teleport。
- 资源实测（orange-wz）：live 40001.img 39MB完整，12个技能；400011001 summon/summoned 11帧健康；134.img/1341500/hit/0 8帧健康。**异常帧**：400011003 effect 16帧1×1、400011004 effect帧10 1×1、400011027 screen 48帧中21个1×1（其余684×268~384大帧）。
- **P0缺口**：live 134.img/1341500 **无 common 节点** → has_common_formulas=false → is_vskill=false → 6转走NoUseEffect → **6转施放特效根本不挂**（"触发普攻"根因之一）。落点 Skill.cpp:68 或给1341500补common。
- **全屏**：客户端全库无技能全屏/变暗/震屏渲染路径；400011027 screen大图只经ExtraNodeUseEffect角色锚点播放（会溢出遮挡，非全屏合成）。若要支持需新增全屏层。
- 192对照结构与live一致（导入已对齐），无需重新导入。

## 三、伤害闭环
- **NPE1（上轮已修）**：:593 monsterStatus null → StatEffect:273空EnumMap。
- **NPE2（本轮新发现P0，已修+编译）**：AbstractDealDamageHandler.java:1014 getAttackEffect(...).getFixDamage() 无null守卫，skillLevel=0/无action时崩→"发包但怪不死"。修=加null守卫，class 11:45编译过。
- **打不到怪**：range兜底已生效（SkillData.cpp:276 body-size ±80×(-60,40)、hrange=1；Skill.cpp:434/471二次兜底）。但±80盒偏小，怪稍远选不中——最可能残余根因，非"空range"。需真机抓Skill.cpp:476日志。
- **触发普攻**：静态否定skillid=0（hit节点存在→is_attack=true→正常发包skillid=400011004）。疑点转向键位绑定/召唤技表现，需真机抓包。
- DB实测：400011004/047/054/068 全level=25/masterlevel=25。

## 四、自动切换分类（已实现，编译过）
- 客户端 kind_for_item_id（UIBagWindow.cpp:83-103）用 InventoryType::by_item_id 按首位分类（1装备→0/2卷轴→1/3设置→2/4其他→3/5现金→4）。
- **服务端accepts真实口径（StorageBag.java:294-308）**：tab0装备→**恒false不收**；tab1消耗→isScrollBagAllowed；tab2设置→椅子+坐骑；tab3其他→矿石；tab4特殊→现金。
- 结论：客户端用途映射与服务端号段分类大致对齐（卷轴→1/矿石→3/现金→4），但装备→0会被服务端拒（设计如此，装备不进扩展背包，与"双击装备穿戴"配套）。

## 真机未验/待决策
1. 6转common节点缺失（特效不挂）——修Skill.cpp:68放宽条件 or 补common节点（需评估回归）。
2. 全屏/震屏是否要做——客户端无渲染路径，需新增全屏层（大工程）。
3. 5转range盒±80偏小——是否放大兜底盒（需真机确认怪物距离）。
4. 6转H2技能补齐——资源在live可补。
5. NPE2已修待重启服务端验证。
