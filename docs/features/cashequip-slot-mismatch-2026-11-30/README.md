# 现金装备双击穿错槽 —— 根因定案与修复（2026-11-30）

## 一、铁证（用户真机 + 查库 + 源码三方闭环）

用户双击"真·破灭鞋子"(1072842)，服务端日志报别的装备：
```
20:37:54  tried to equip 漂漂猪9周年T恤 into slot -107
20:37:56  tried to equip 乌鲁斯绅士连身衣 into slot -107
```
库 `beidou.inventoryitems`（characterid=1, inventorytype=1）：
| itemid | 名称 | position |
|---|---|---|
| 1049004 | 漂漂猪9周年T恤 | **45** |
| 1050388 | 乌鲁斯绅士连身衣 | **46** |
| 1072842 | 真·破灭鞋子 | **145、146** |

**名字与真实 slot 差 100** —— 双击鞋子(145) 实际取到了 slot45 的T恤。

## 二、根因（行号级，三方闭环）

**服务端 `PacketCreator.java:641-661 addItemInfo`**：
```java
short pos = item.getPosition();
if (!zeroPosition) {
    if (equip != null) {
        if (pos < 0) pos *= -1;
        p.writeShort(pos > 100 ? pos - 100 : pos);   // ← 旧实现：正 position>100 也减100
    }
}
```
- EQUIP 背包 cash 装真实 slot=145（>100）→ 下发时减100 → 客户端收到 **45**
- 普通装 slot=45 → 下发也是 45
- **两者在客户端 icons[45] 撞车**，双击看到的鞋子其实是 slot45 的 icon
- 双击发 src=45 → 服务端 `Inventory.java:285 getItem(45)` → 取到T恤 → `ItemInformationProvider.java:1998 itemName=getName(equip.getItemId())` = 漂漂猪T恤 → `:2006 log.warn` 报出用户看到的错名

**排除**（逐一证伪，非甩锅）：
- `EquipData.cpp:195/197 from_islot(Ma→TOP, So→SHOES)` 正确
- `EquipSlot.cpp:42-49 wire_bodypart` 恒等映射正确
- `InventoryManipulator.java:539 getItem(src)` 无归一化
- `ItemMoveHandler.java:44 src=p.readShort()` 无转换
- 客户端 `EquipData::is_cash()` 只对 dest 镜像位（-100）有用，与 src 无关

## 三、修复（2026-11-30）

### 服务端 PacketCreator.java:653-661
把"pos>100 一律 -100"改为**只对原本为负的 EQUIPPED 镜像槽取反后减100**：
```java
if (equip != null) {
    if (pos < 0) {
        pos *= -1;
        p.writeShort(pos > 100 ? pos - 100 : pos);  // EQUIPPED 镜像位 -107 → BP7
    } else {
        p.writeShort(pos);  // EQUIP 背包 cash 装 145 原样下发
    }
}
```
- 效果：cash 鞋 145 → 下发145 → 客户端第2页(97..192, max_full_slots=4×24=96)显示 → 双击发 src=145 → getItem(145)=鞋子 ✓
- 普通装 45 → 下发45 → 页1显示 → src=45 ✓
- EQUIPPED -107 → BP7 → 装备栏图标位置不变 ✓

### 客户端 UIItemInventory.cpp:902-904
只把注释更新为"src 直接用 UI 槽号（服务端已下发真实 slot）"，无逻辑改动（避免双重 +100）。

### 爆炸半径评估
- `addItemInfo` 调用者 :811-835 覆盖所有 modifyInventory mode（add/remove/update），改动一致生效
- 折叠态 slotrange=(1,24) 本就不显示第2页 cash 装，展开态才显示——与原生"现金装备单独区"语义相符
- 接收侧（ItemMoveHandler/InventoryManipulator）无 -100 逻辑，无需改

## 四、编译/部署状态
- 服务端 `mvn compile` EXIT=0。
- 客户端多次编译被**并行会话的中间态**阻塞（ColorBox.h/Character/Inventory/EquipSlot.h 被移动、Color::GREY 改名等），非本改动问题，等稳定后重编。
- 部署前须实时核对 live exe SHA + live jar 重建。

## 五、真机复验（未验，不宣称修复）
1. 双击 cash 鞋(1072842) → 穿上、日志不再报T恤（或报"真·破灭鞋子"）
2. 普通装(45) 双击仍正常
3. 装备栏 cash 镜像位图标位置不变
4. 展开态第2页能看到 cash 装、折叠态不显示

## 六、诚实边界
- 根因是源码+库数据+用户日志三方闭环，非推断；修复基于该根因。
- 真机未验，不宣称已修复。服务端协议改动（下发 slot）影响所有客户端，若还有其它端连同一服务端需回归。
