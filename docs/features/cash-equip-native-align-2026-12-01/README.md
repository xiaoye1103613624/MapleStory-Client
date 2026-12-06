# cash 装备装卸不下 —— 对照 angel v83 原生的一次性修正（2026-12-01）

前几轮在客户端"符号/偏移迷宫"里盲改（slot+100 / 取反 / 减100 三层口径搅在一起），越改越坏。本轮按 xiaoye-maple-story-dev 门禁先做 REA/IDA 原生对照，找到唯一源头，一次改对。

## 一、原生 v83 铁证（IDA 13337 `Angel.i64`，地址级）

| 机制 | 函数 | 地址 | 结论 |
|---|---|---|---|
| 穿戴决策 | `CDraggableItem::WearEquipItem` | 0x4f1c2d | `if(IsCashItem(itemid)) wire=-(BP+100); else wire=-BP;`（0x4f231b-232b） |
| 卸下发包 | `CDraggableItem::GetOffEquipItem` | 0x4f11b4 | src 传容器原值 `v71[7]`（负 wire），不还原（0x4f192f） |
| 发包 | `CWvsContext::SendChangeSlotPositionRequest` | 0xa0900a | MOVE_ITEM(71)，src/dest 原样透传 |
| 下行入库 | `CharacterData::GetItem` | 0x4282f7 | **负 slot 直接寻址**：`a4<-100` 落 cash 镜像区、`-BP` 落普通区，物理隔离；原生全程不取反减100 |

**原生模型**：容器 key 就是负 wire 本身——普通 `-BP`、cash `-(BP+100)`，两区隔离；穿戴/卸载/下行全程用负 wire，靠负号分层。cash 判定按道具 id（`CItemInfo::IsCashItem` @0x5d4a2b），不按 slot。

## 二、根因链（真机 trace + 源码 + IDA 三方闭环）

真机 trace：`cash 戒指 1112820（WZ cash=1）` → 服务端 DB `EQUIPPED position=-112`（正确镜像位）→ 下发时被压成 **12** → 客户端 key=12、`slot+100=112` 恒空 → 卸载发 wire=-12 → 服务端 `getItem(-12)` 取不到真实 key=-112 → 静默失败。

**唯一源头 = 服务端 `PacketCreator.addItemInfo:655-658`**：`if(pos<0){pos*=-1; writeShort(pos>100?pos-100:pos);}` 把原生应原样下发的 `-112` 取反减100 压成 `12`。这是早前为修"背包 cash 装 slot145 撞车"引入的，误伤了 EQUIPPED 镜像位。客户端随后三处将错就错补丁（ItemParser 取反入库、update_slot 直接读 slot、change_equip 查 +100 恒空）互相打架。

## 三、本轮修改（对齐原生，一次成型）

### 服务端（源头）
- `PacketCreator.java:655-658`：EQUIPPED 负镜像位**原样下发**（`p.writeShort(pos)`，-112 就是 -112），不再取反减100。
- EQUIP 背包正数 slot（145）分支不变（仍原样下发，修撞车那处正确）。

### 客户端（撤销临时补丁，恢复原生 +100 分层）
- `UIEquipInventory.cpp update_slot`：恢复 cash 镜像优先——先读 `slot+100`（=112），无则读 slot；POCKET 跳过（+100=133 宠装袋）。
- 双击卸载 / U·S 键卸载：cash 判定恢复为 `get_item_id(EQUIPPED, slot+100)!=0`。
- 拖拽 EquipIcon 的 cash 标志来自 update_slot，随之恢复。
- `EquipTooltip.cpp` 主取数 +100 cash 优先、`Player.cpp change_equip`、`Inventory.cpp find_equipslot` 本就是 +100 分层，保持不动。
- `InventoryPackets.h UnequipItemPacket` 发 `-(BP+100)` 与原生 0x4f192f 一致，不动。
- 清除了上一轮误加的编译错误（EquipData include / 残留 trace 变量）。

## 四、编译/部署
- 服务端 `mvn compile` EXIT=0。
- 客户端 build EXITCODE=0，SHA `2d1355a8`，已部署 live（实时核对一致）。
- **服务端必须重启**（当前 PID 180700，class 00:47 已编译含改动，但 JVM 加载旧 class）——本轮未擅自重启（断开在线玩家属高风险运维，交用户决定时机）。

## 五、真机复验（未验，不宣称修复）
1. 重启服务端后，cash 戒指/衣服/鞋子**双击能卸下**、拖拽也能卸
2. 普通装备装卸不受影响
3. cash 装外观/角标正常（change_equip +100 分层恢复后生效）
4. 宠物装备装卸不受影响
5. 之前"双击鞋报T恤"不再出现

## 六、诚实边界
- 服务端协议改动（下发 slot）影响**所有连该端的客户端**，若有多端需回归。
- 全部为源码+IDA 证据 + 编译 + 部署证据，**未真机点测**；原生对照基于 Angel v83 IDB（13337），v17.7 IDB（13338）本轮超时未取。
- 登录器仍可能回滚 exe，重验前实时核对 live SHA=2d1355a8。
