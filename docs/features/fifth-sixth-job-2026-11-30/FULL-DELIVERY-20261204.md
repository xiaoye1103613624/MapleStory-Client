# 5/6转全维度 + 自动切换分类 交付（2026-12-04 12:47）

> 用户要求：①自动切换目标分类背包 ②5/6转技能数量/等级/每级属性/特效动画全屏/伤害闭环。四路取证+四路实现，真机未验。

## 已部署
- 客户端 SHA 157fb6e3449e4aaffeef9d5dc17a892eed8e6b085b65ce8bade64a0a6326ce19，T+8s一致，备份_backup_vskill_20261204_124735。产物12:47晚于所有源码，error=0。
- 服务端 jar 640eb599e0395135（11:49打包，含NPE1 monsterStatus+NPE2 getAttackEffect双修）——**服务端重启由用户执行**。

## 一、5/6转技能数量（取证纠正）
- 纠正：5转脚本实际13职业（非lead说的3职业），每职业4个代表主动技。V核心池每职业7-15个（VCore.img权威）。6转权威每职业H1+H2，本端原只有H1。
- 等级：5转上限25、6转上限30，本端changeSkillLevel一步满级（结果等价）；每级属性parseEval按level求值已对齐197（如400011027 damage=400+16*x，lv1=416/lv25=800）。

## 二、本轮实现（四项）
1. **6转H2双技能补齐**（hexa-h2-tsv-impl）：推翻上轮"7位H2无源"（找错尾号1503）。按TSV不规则尾号(1502/1504/1505/1507/1503)，282权威源15个H2全存在。§3.1像素级重编码(非跨key字节搬运无需batch_convert_key)导入15个H2 icon/hit/effect到live(probe 15/15 OK，H1保留零回归)；服务端15职业XML补真节点(damage/AC齐全)；脚本加H2+火炮532；String名描述明文写入；**SkillBook.cpp:91-112 collect_hexaskills 改精确尾号集合{1500,1502,1503,1504,1505,1507}**(旧只认1500漏收全部H2)。
2. **6转特效不挂修复**（vskill-hexa-h2-fix）：134.img/1341500无common→Skill.cpp:68 is_vskill=false→NoUseEffect。改判定为 `no_level_tree&&(has_common||has_summon||has_vskill_hit)`，anim_id="0"→hit/0 8帧。零回归双守卫。
3. **全屏渲染层**（fullscreen-fx-impl）：IDA证192/282的screen是独立全屏场地技，本端误接ExtraNodeUseEffect落角色脚底。新增Graphics/ScreenFxLayer.{h,cpp}单例(ScreenFxLayer.cpp:27 play整个48帧LIST含21个1×1透明占位不过滤；:74-102中心锚定等比缩放scale=min(VW/800,VH/600))；新增ScreenUseEffect(SkillUseEffect.h:192-198)；Skill.cpp:272-278拦截screen分支；Stage.cpp:356 flush_scene后draw、:366 update、:148 clear；vcxproj登记。修正文档两处笔误(Constants::Constants::get、DrawArgument内部已减origin)。三档分辨率中心锚点验证PASS。
4. **5转range盒放大**（vskill-range-enlarge）：兜底盒(-80,80,-60,40)→(-690,520,-350,190)，取自同端同体系400011027真实WZ盒(本端+192双证)，非臆造；有lt/rb真值技能走真值零回归。

## 三、自动切换分类（bag-autoswitch-kind，上轮源码已含）
UIBagWindow.cpp:83-103 kind_for_item_id按by_item_id用途分类；DEPOSIT按itemId算target_kind并切tab。与服务端accepts(StorageBag.java:294-308 号段分类)大体对齐；装备→tab0会被服务端拒(设计如此，装备不进扩展背包)。

## 四、伤害闭环
- NPE1(:593 monsterStatus)上轮已修；NPE2(AbstractDealDamageHandler.java:1014 getAttackEffect NPE)本轮修复+编译(640eb599 jar)。
- 打不到怪：range兜底盒放大(见上)；触发普攻：静态否定skillid=0，疑点键位/召唤技表现，需真机抓包。

## 诚实边界/真机未验
- 客户端需重登读新exe；服务端需重启读NPE修复jar。
- BC7→DXT5重编码H2画质、全屏screen观感、特效施放、伤害数值均需真机点测。
- 1141501(282有真数据)不在TSV权威15清单未纳入；532火炮job映射需真机确认。
- 全屏层T7文档回填未做；SysOptSkillEffects关闭时不播。
- 未git commit。live SHA实时核(本次157fb6e3)。
