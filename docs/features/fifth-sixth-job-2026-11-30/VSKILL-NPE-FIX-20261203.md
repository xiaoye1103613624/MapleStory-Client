# 5/6转"伤害异常/打不死怪/触发普攻"P0根因修复（2026-12-03 22:50）

> 用户提供真机堆栈：java.lang.NullPointerException: attackEffectStati is null @ AbstractDealDamageHandler.applyAttack:593。有堆栈=确凿证据，非猜测。

## 真根因（堆栈直指）
- AbstractDealDamageHandler.java:591-593：`if(totDamage>0 && attackEffect!=null){ Map attackEffectStati=attackEffect.getMonsterStati(); if(!attackEffectStati.isEmpty())...}`
- StatEffect.getMonsterStati():2140-2142 返回 `monsterStatus` 字段(:148，引用型无默认值)。
- 正常加载器 loadFromData :535建EnumMap、:913赋值；**VSkill专用加载器 loadVSkillEffectFromCommon(250-279) 漏设 monsterStatus → null → :593 .isEmpty() NPE**。
- 与之前 moveTo 漏设(:269)同一根因模式：VSkill专用加载器漏设字段。
- 表现：5/6转技能伤害包发了但结算崩→怪不死；攻击handler异常→客户端表现像普攻。

## 修复（StatEffect.java VSkill加载器）
- `ret.monsterStatus = new EnumMap<>(MonsterStatus.class)`（对齐loadFromData:535/:913）
- 同类防御 `ret.statups = new ArrayList<>()`（statups:147同为引用型无默认值，buff applyTo时getStatups()若为null会重演NPE）
- import已存在(MonsterStatus:35/EnumMap:122/ArrayList:119)。

## 编译打包（服务端只编译打包，不启动——用户规则）
- mvn compile EXITCODE=0，StatEffect.class mtime 22:50:27。
- mvn package EXITCODE=0，jar SHA db061c0c3936f1b9，22:50:49，含BOOT-INF/classes/org/gms/server/StatEffect.class。
- **服务端重启由用户执行**——重启后NPE修复才生效。

## 真机未验/边界
堆栈是用户真机实证（NPE确定存在），但修复后是否彻底解决"打不死怪/伤害/普攻"需用户重启服务端后真机验证。可能有第二个根因（技能数量/6转只1个是技能赋予数据问题，与此NPE无关，另案）。
