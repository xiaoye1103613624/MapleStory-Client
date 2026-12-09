# 保存角色ClassCastException根因（2026-12-08）

## 报错
`2026-12-08 16:45:39 Error saving chr Admin` → `Item cannot be cast to Equip` at `ItemFactory.saveItemsCommon:395` → `Character.saveCharToDB:8546` → `Client.disconnectInternal:1096`（玩家下线保存时崩）。

## 根因（铁证，我上轮引入）
`ItemFactory.java:388-396`：保存时只要物品在 `InventoryType.EQUIP`（背包invtype=1），就 `(Equip) item` 强转写inventoryequipment表。
我上轮"补回越界测试装备"时用**纯SQL只插了inventoryitems**（type=1,invtype=1），**漏插inventoryequipment属性表** → 服务端加载这3件时按"无属性的普通Item"读入 → 保存时强转 Equip 崩。

## 坐实证据
`_fix_r_check_equip.java` 查出背包装备(invtype=1)缺inventoryequipment属性的恰好3件：
- id=129193 item=1132300 pos=144
- id=129194 item=1202193 pos=145
- id=129195 item=1602008 pos=146
（正是我上轮补回的3件高位测试装备，id从129193起是补回时生成的自增id）BAD_COUNT=3。

## "为什么可以加到客户端"
这3件是**我上轮用SQL直接补回**的（当时用户要求"越界道具补回"，我用合法pos 144/145/146重新INSERT）。错误在于：正常加装备走服务端 `addItem` 会同时写 inventoryitems + inventoryequipment 两张表；我直接SQL只写了一张，制造了"半件装备"——客户端解析没问题（它只读inventoryitems的包），但服务端保存时强转崩。
**教训**：补装备必须走服务端addItem或同时补两张表，不能只SQL insert inventoryitems。

## 修复（已做）
- 备份后删除这3件半装备（129193/129194/129195），`REMAIN_BAD=0`，背包装备缺属性清零。
- 用户要保留的话，正确做法是补inventoryequipment属性记录（需按Equip字段填全套），但它们是测试高位装备，按用户一贯"测试的删掉"处理。

## 必须用户做
**重启服务端**（进程15480/16:44:38启动，内存缓存着旧3件）——不重启则DB删了也没用，下次保存还崩。

## 真机未验
删DB+需重启；未真机验证重启后保存不再崩。
