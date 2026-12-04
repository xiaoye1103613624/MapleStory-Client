# 神秘之力装备级改造 · 原有装备功能影响检查（2026-12-02）

> 用户要求检查"权威数据模型纠正(Equip加arc/aut字段)是否影响原有装备功能"。READ-ONLY审计，逐列证据，真机未验。

## 总判定：安全（原有装备存档/读取/穿戴/交易全链路无回归）
最高风险的列错位不存在——61列逐列对齐。

## 六项判定
1. **INSERT列vs set索引=安全**：ItemFactory.java:59-73列清单↔:206-273 set调用，61列逐列全对齐。火花19列整体后移4位(旧39-57→新43-61)无遗漏无错位。符文4列占39-42。全库setEquipInsertParams仅2调用点(:395/:555)无第二套列清单。
2. **load顺序=安全**：全部按列名rs.getInt("arcLevel")等(:171-174)，DB实测4列DEFAULT 0已落地，老库不抛Column not found。
3. **copy()=安全(1低风险观察)**：Equip.java:181-184拷4字段；穿戴/卸下/分裂走copy()保留。**观察**：派生字段arc/aut(:111-112)未拷，但全库无消费者(getArc/getAut只有定义+赋值)，当前无回归。
4. **穿戴/卸下/交易/商城=安全**：交易Trade.java:120-121传对象引用不丢字段；商城/仓库/StorageBag全走唯一绑定器setEquipInsertParams。
5. **存档兼容=安全**：V1.11.42纯ADD COLUMN DEFAULT 0；DB实测230行存量装备arc/aut全0；recalcArcStat(:1087 n<=2)/recalcAutStat(:1101 n<=0)守卫直接return不写属性。
6. **反证=安全**：普通装备spark/soul/starForce/potential/n*字段改造diff零改动；recalc只在arcLevel>0/autLevel>0执行；ForceHandler每次recalc前有isRuneOfSystem+itemId双校验。

## 编译产物新鲜
Equip.class(09:24:34)/ItemFactory.class(09:24:37)/ForceHandler.class(09:24:40)均晚于源码(09:22:34-09:23:21)，javap确认新方法在class内。

## 2个观察点(需lead决策，非本次回归)
- **A(范围内低风险)**：派生字段arc/aut未随copy()——当前无消费者，若后续UI读getArc()需补copy。
- **B(范围外，另一特性)**：ItemInformationProvider.java:2012+新增坐骑/鞍/副手/宠装兼容校验+"需活宠物"校验，会拒绝部分此前可穿戴的普通装备(equip.wear(false))。非符文改造，是2026-12-02原生兼容位图特性改动，是否预期需lead确认。

## 真机未验
符文升级action/回包0x3781新布局/recalc属性显示均未真机点测。
