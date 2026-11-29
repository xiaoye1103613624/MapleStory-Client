# 装备继承移植证据与真机测试指引（2026-11-26）

## 权威依据
- 197 `ItemScrollHandler.java:547-550`(mode2 触发) / `:579-597`(inheritEquip：源装备消失、目标不可交易、modifyInventory+equipChanged)
- 197 `Equip.java:332-380`(inherit 全字段) / `:392-401`(copyPotential)
- 192 `UI_004.wz/UIWindow3.img/Inheritance`（backgrnd 503×258 / backgrnd2 492×245 / backgrnd3 257×241 / backgrndcn 492×245 + Bt_X/CheckBox0/Complete/Notice）

## 已实现（双端）
- 服务端（提交 `416f69d240`）：`Equip.inherit(src, decBefore)` 全字段照搬；`InheritHandler` CP `0x3797`（mode0 开窗校验 / mode1 执行）；`PacketCreator.inheritResult` + `SendOpcode.INHERIT_RESULT(0x3798)`；卷轴硬校验 2538000、src/dec 均 Equip、幸存目标=src 槽获全部属性+UNTRADEABLE、属性来源=dec 槽消失、卷轴扣 1。
- 客户端（提交 `6d9ab7ba`）：`UIInheritance`/`InheritState`/`InheritPackets(0x3797)`/`InheritHandlers(0x3798)`；双击 2538000 发 open 校验→回包 code0 开窗；拖放或 SoftKey 1/2 选 src/dec；Complete/Enter 发 execute；192 UI 原生窗已导入 live。
- 原生 UI 已导入 live `Data/UI/UIWindow3.img`（100025 B，GMS key），读回 `Inheritance/backgrnd`=503×258，短启 8 秒无堆损坏。
- 协议 opcode：C→S `0x3797` / S→C `0x3798`（空闲段确认）。

## 数据（DB，已写）
- 角色 1：传承卷轴 2538000 ×5（USE pos33）
- 测试装备：主武器 1432240(pos-11, limitBreak=50000/addLimitPoint=10000/addLimitNum=1)、戒指 1113339(pos-53)、1113341(pos-12) 均有强化数据

## 待用户操作
1. **重启服务端**（当前进程 18:07 早于 InheritHandler class 18:35，需重启加载新 handler/opcode）
2. 上游戏角色 1，双击 USE 栏传承卷轴（pos33）→ 应开继承窗（192 原生背景）
3. 拖/选 源装备（提供属性，将消失）= 背包里一件 EQUIP 装备；目标装备（幸存，获全部属性）= 另一件 EQUIP
4. Complete → 服务端回 mode1 code0，目标获源全部强化潜能/星/突破/火花/宝珠、变不可交易；源消失；卷轴 -1
5. 悬停目标看 tooltip 强化行（突破行应显示源的值）

## 边界
- 未真机发包/点击验收；以上为源码+编译+节点+短启证据。
- 197 部分 s9 无字段（durability/addvicious/platinumHammer/charmExp/pvpDamage/incSkill/addLimitInfo/sealed/socket/equipAddFlag）按注释跳过；bossDamage/ignorePDR/totalDamage/allStat 由 NirvanaFlame 容器覆盖。
- 僵尸进程（Threads=0）无法结束但也不持有新文件句柄；新建 UIWindow3.img 写入成功、短启通过。
