# 套装(SetItem)现状审计（2026-12-02）

> 用户四问：管理端归属/属性移植度/不支持属性/百分比属性。三路READ-ONLY审计(客户端+服务端+197/282权威)。真机未验。

## 一、管理端归属：服务端权威 + 客户端本地兜底(混合模型)
- **服务端权威**：DB表 `xy_set_item`(SetItemDO.java:19)，SetItemManager.java:34-36静态缓存+reload(:44-84)原子替换；玩家套装状态内存实时算(countEquippedSets:193-209扫EQUIPPED背包去重)。触发刷新：登录(PlayerLoggedinHandler:244)+换装(Character.java:2937 equipChanged→sendSetBonusPackets)+启动(ServerManager:48)+热更。进图无独立点，登录+换装已覆盖。
- **客户端**：不是"只显示"——Player.cpp:127-204 apply_set_item_bonuses 本地算属性作兜底；收到服务端0x175后 synced=true，伤害类百分比让位服务端防双计(Player.cpp:163/168/173)。协议：C→S 0x177悬停请求(SetItemPackets.h:10-18)/0x17D成长tip；S→C 0x175战斗面板(CommonHandlers.cpp:80-139)/0x176套装tier(:141-197，收后recalc_stats)。
- 代码从xy/S10分支cherry-pick移植(SetItemManager:26-31注释)，WZ数据来自TMS282(bak-tms282-20261201)。

## 二、属性移植度：数据层≈100%(938套/24种属性，仅缺incPVPDamage)
- 本端 SetItemInfo.img.xml 1.3MB/938套/37807行，24种属性；对比282(25种)只缺incPVPDamage×1；damR(10处)/nbdR(37)/incCr(5)/incCDr(5)数量≥原版。
- 全部int/short固定值，无string公式。运行时**不读XML**(SetItemManager:26以DB为唯一权威)——XML仅历史资产。
- 高版本属性全集：197 StructSetItem.java:97 17项固定值；百分比藏在Effect通用INT节点(damR/nbdR/incCr/incCDr/incMHPr/incMMPr)。197 XML实测22种、282 XML 25种。

## 三、不支持属性(关键区分"代码支持"vs"数据启用")
| 属性 | XML数据 | 代码框架 | DB实际 | 结论 |
|---|---|---|---|---|
| damR伤害% | 10处 | ✅CombatStatType:19 | 0套 | 管道通没水 |
| bdR BOSS% | 无 | ✅:20 | 0套 | 管道通没水 |
| nbdR普通怪% | 37处 | ✅:21 | 0套 | 管道通没水 |
| fdR最终伤害 | 无 | ✅:22 | 0套 | 管道通没水 |
| ignoreMobpdpR/mdR无视 | 走Option | ✅:23-24 | 0套 | 管道通没水 |
| cr暴击/cd暴伤 | incCr×5 | ✅:25-26 | 0套 | 管道通没水 |
| incMHPr/MMPr HP%/MP% | 149/147处 | ✅ | 27套 | **唯一实际生效百分比** |
| incPVPDamage | 282有1处 | ❌无key | — | **唯一真代码不支持** |
- 链路证据：Character.java:7698→:7727 CombatProfileService.resolve→SetBonusStatProvider:41-48遍历combatStats用fromKey过滤；SetItemManager:162-166发包DAMAGE/BOSS/IGNOREDEF映射齐。**DB 61套 combatStats全空→fromKey拿到0条→结算无套装加成**。
- 非空壳：SetItemBonusRequestHandler.java:15-26完整；全setitem目录TODO/FIXME=0。唯一空壳=SendOpcode.java:408 SET_SKILL_BONUS(0x17A)全服务端无发包调用点(技能+N展示包)。

## 四、现在套装会加百分比属性吗
- **会(基础HP%/MP%)**：61套中27套statsPercent配mhpR/mmpR(+10%)，Character.java:7707-7708注入，SetItemManager:158发HP_RATE/MP_RATE。例set_id=6飞侠永恒套装count6档+10%HP/MP。
- **战斗百分比(伤害/BOSS/无视/暴击)实际不会**：代码框架齐但DB combatStats全空。
- 高版本例子：197 set329伊帕娅damR=20、set442-445 7th套nbdR=2/4/6；本端XML有数据(:5720 damR=9)但运行时不读。

## 真机未验
全部源码/配置/DB静态证据，未真机穿戴点测/抓0x175/0x176。要验证damR生效需DB给某套tiers_json加combatStats.damR后热更+真机点测。
