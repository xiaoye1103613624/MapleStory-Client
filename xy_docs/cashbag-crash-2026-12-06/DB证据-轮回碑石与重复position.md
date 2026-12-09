# DB取证：轮回碑石与重复position（2026-12-07）

## 用户提示
用户怀疑另一会话直接改库新增轮回碑石装备导致进不去。查库证实部分属实。

## DB实查（Java+mysql-connector，root/root@localhost/beidou）
### 轮回碑石记录
`inventoryitemid=62388, characterid=1, itemid=2430023, inventorytype=2(USE), position=4, quantity=100, flag=0, expiration=-1`
- PLAN.md记载另一会话INSERT时是 qty=1、position=4"空位"——**现在qty=100，且position=4已重复**。
- 回滚SQL（PLAN.md明确给出）：`DELETE FROM inventoryitems WHERE inventoryitemid=62388;`

### USE背包重复position（严重脏数据）
- pos=1: 2630800 / 2040002 / 2070023 (3条)
- pos=2: 2630801 / 2040600 / 2872041 (3条)
- pos=3: 2630802 / 2061000 / 2380003 (3条)
- pos=4: **2430023轮回碑石** / 2060000 / 2000002 (3条)
- pos=5,7,8,9,23 也各有2条
→ 大量重复position，不是轮回碑石单独问题，是USE背包position分配整体混乱。

## 与崩溃的关系（诚实）
- trace：`inv-after-equipbag remain=3254`（EQUIP背包203件正常）→ 崩在USE/SETUP/ETC byte循环。
- 轮回碑石是USE道具(pos=4)、qty=100——崩点正在USE段，时间上也是最新变量，用户怀疑合理。
- 但**重复position本身不必然导致协议字节错位**（每条道具字段完整写读）；是否崩溃要看服务端对重复position的特殊处理。
- 我未在真机证明"删轮回碑石就能进游戏"——这是待验证假设，不是结论。

## 最小验证实验（低风险，需用户执行——按规矩不擅改DB）
`DELETE FROM inventoryitems WHERE inventoryitemid=62388;` → 重启服务端（或刷新角色数据）→ 重登角色1点开始游戏。
- 若能进游戏 → 轮回碑石(或重复position)是元凶，再决定保留形式。
- 若仍进不去 → 排除轮回碑石，回到装备字段对账(cs-r277进行中)。

## 状态
cs-r277装备字段对账子代理仍在跑。客户端trace版8f19a7b9已部署。服务端CASH过滤已生效但崩点未变。
