# 突破上限词条不显示 · RCA（2026-12-10）· 逐环验证

## 用户问
"1号角色武器上次不是说造突破上限数据的吗？有突破了，为什么两个词条不显示？"

## 逐环验证（红军工时——未验证归因不甩锅）
| 环节 | 验证方法 | 结果 |
|---|---|---|
| DB数据 | dbx只读SELECT inventoryequipment | **全库324件装备 limitBreak/addLimitPoint/addLimitNum 全为0**（lb_pos=0/alp_pos=0/aln_pos=0/max=0）→ 断点在这 |
| 1号武器 | 查characterid=1武器行 | id=154020 itemid=1432095 pos=-11(WEAPON主武器)、其余pos11/12/-12，三字段全0 |
| 运行服务端下发 | 读运行进程PID21948 classpath下的PacketCreator.class字节码 | **含getLimitBreak/getAddLimitPoint/getAddLimitNum各1次**（class 15:12编译）→ 下发链路通 |
| 服务端源码 | PacketCreator.java:782-786 | writeLong(limitBreak)+writeLong(addLimitPoint)+writeInt(addLimitNum) ✓ |
| 客户端解析 | ItemParser.cpp:179-189 | recv.length()>=20 门控读三字段 ✓ |
| 客户端显示门控 | EquipTooltip.cpp:1488 | `has_breakthrough_line=(get_total_limit_break()>0)` = limitBreak+addLimitPoint>0 ✓ |

## 结论（铁证）
**不是服务端版本问题（推翻上轮静态推断）、不是客户端bug——就是DB数据全0。**
"造了突破上限数据"这件事没有落到 live 库：全库324件装备三字段都是默认0。客户端门控 `>0` 永远不满足，词条当然不显示。

上轮subagent"服务端版本分歧"结论是静态推断（未验DB/运行class），本轮用dbx实测+运行class字节码推翻——按红线二自我纠正，不拿未验证推断当结论。

## 修复（需用户授权DML）
给1号角色主武器写入突破字段（示例）：
```sql
UPDATE inventoryequipment SET limitBreak=?, addLimitPoint=?, addLimitNum=1 WHERE inventoryitemid=154020;
```
- limitBreak/addLimitPoint 具体值需用户定（文案"突破上限 +N"的N=两者之和）。
- **未经用户明确同意禁止DML**——先问授权，不擅写。
- 写完需重启服务端或让角色重新登录（Character重载装备）才能生效。

## 真机未验
DB/字节码/源码均为只读实测；改DB后词条是否显示需真机重新登录验证。

## 备注
用户记忆里"造了数据"可能是在别的库/被回滚/写失败——本轮只陈述live库实测事实，不揣测原因。
