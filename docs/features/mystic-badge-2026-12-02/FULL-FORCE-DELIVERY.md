# 神秘之力/奥术之力全量补全（2026-12-02 09:46）

> 用户纠正"神秘徽章宝珠一直都有(神秘河5转)"→取证坐实282/197/官方有完整ARC/AUT装备级系统，上轮"官方没有"的口径错误正式纠正。按新准则：483行文档+补证附录→四路实现→验证。真机未验。

## 已部署
- 客户端：SHA `e4223d09f1a968ebca88f6b196f852c7b1114aba8994e0f67fc8cbebfa97d0a6`，live T+8s一致，备份 `_backup_fullforce_20261202_094515`。
- 服务端：package+重启完成（端口8484 OPEN），Flyway V1.11.41 arcane force level + V1.11.42 arcane force equip columns 均success=1；inventoryequipment新增arcLevel/arcExp/autLevel/autExp四列(默认0兼容老存档)。

## 权威证据（纠正口径）
- 282/197/官方都有ARC(1712000-1712006)+AUT(1713000-1713005+1714000-1714001)装备级系统，2016 V矩阵神秘河5转推出。
- 197 ItemConstants.java:757-763号段判定、ItemScrollHandler升级、EquipSymbol(282)费用表：ARC EXP=l²+11/金币查表，AUT EXP=9l²+20l/金币公式，1714豪华符文费用表在EquipSymbol.java:tms282MesoCost(推翻旧default口径)。
- 本端原是角色级4int假数值(固定+10/+100)——数据模型错误，非数值偏差。

## 四路实现
1. **资源**(force-assets)：15道具name/desc明文写live String/Eqp.img(繁中原值，1712000无desc不臆造)+5图标(1713003-5/1714000-1)跨key导入live Character/AuthenticForce(尺寸/格式逐ID:1713004=38×37非正方/1714001=ARGB8888)，probe ALL_PASS零回归。
2. **服务端模型**(force-srv-model)：Equip.java加arcLevel/arcExp/autLevel/autExp字段+getter/setter+recalcArcStat/recalcAutStat(职业分支)，ItemFactory存档兼容(老库读0不崩)，新ArcaneForceConfig权威费用表(验算100%吻合282)，copy()拷4字段。
3. **服务端协议**(force-srv-proto)：ForceHandler mode10-13装备级action(融合/喂符文)，mode1/2扩dst/itemId，upgradeByMeso/fuseRune/feedRunes服务端二次校验(号段/满级ARC20/AUT11/金币/EXP)，回包前24B旧字段+装备级摘要(N×{slotBodypart,itemId,lv,exp,int64 needMeso})。needMeso int64防1714000满级37亿溢出。
4. **客户端UI**(force-cli-ui)：UIForce per-slot显示"符文名Lv.X(ExpY/Z)消耗N金币"，ForceHandlers解析追加段(available守卫/needMeso read_long)，ForcePacks装备级发包，UIMysticBadge BtEnchant按槽符文转发装备级升级。

## 协议字节表
C→S 0x3780: mode0/3=4B查询，mode1/2新=12B(mode+dst+itemId，旧4B角色级零回归)，mode10-13=12B(融合src/dst|喂itemId/count)。
S→C 0x3781: 前24B=6×int32旧字段，+int32 slotCount + N×24B{slotBodypart,itemId,lv,exp,int64 needMeso}。

## 诚实边界
- 真机未验：per-slot呈现/符文升级/扣费/喂符文/tooltip未点测。
- 属性重算职业分支：s9未登记的几个职业id保守走dex(注释依据)，符合"公式复杂先框架不臆造"。
- arc/aut力值是内存派生字段不入库，读档后需recalc重建(level才是权威存档)。
- 官方192无"神秘徽章宝珠"命名，照的是197/282的ARC/AUT装备级系统。
- 并发会话覆盖live exe，验收实时核SHA(本次e4223d09)。未git commit。
