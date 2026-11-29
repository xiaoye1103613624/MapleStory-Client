# 背包多页逻辑修复（跨页拖拽 / 新入边框 / 多页整理）— 2026-11-25

> 分支：`feature/dev_0.0.1`（客户端） / `feature/integration_client`（BeiDou-Server_s9）
> 用户报告：展开态（上限×2，192 格 / 2 页）三个问题，要求与原生行为一致且功能全可用。
> 状态：**代码已改、双端已编译通过；未做真机点测（不声称已实测）**。

---

## 0. 结论速览（逐条 · 代码行号级）

| # | 现象 | 根因（代码位置） | 修复 | 验证 |
| - | -- | ---------------- | ---- | ---- |
| 1 | 第 1 页装备拖到第 2 页变成"另一件装备"；跨页拖后该物品不能再拖 | `UIItemInventory.cpp:603-613` 原 `load_icons()` 无条件 `icons.clear()`；`UIStateGame.h:100` 的 `draggedicon` 是 `Optional<Icon>` **裸指针**。拖拽中滚轮翻页 → `send_scroll:1500-1504` → `change_page` → `apply_page:1512-1524` → `load_icons()` 把正在拖的 `Icon` 析构 → 悬空指针：`dragdraw` 读已释放内存（预览变成别的图标），松手 `remove_icon():278-282` 再对野指针 `reset()` → 堆损坏，后续该格图标状态错乱 | `update_slot()` 在物品 ID/数量未变时**复用原 Icon 实例**（:594-604）；`load_icons()` 改为增量 reconcile，不再 `clear()`（:622-644） | 客户端 Release x64 编译通过；真机未测 |
| 2 | 第 2 页新入背包边框和道具槽位不对应 | `draw():542` 原 `newitemslot.draw(position + get_slotpos(newslot) + …)`：`newslot` 是**服务端绝对槽**（第 2 页 97..192），而 `get_slotpos():1960-1988` 在展开态把入参当**页内相对格** `1..96`，`absslot/24` 算出 page=4 被钳到 3 → 边框画到最右一页 | 先换算相对格 `newrel = newslot - full_page_offset` 再取坐标（:547-553），并保留可见性/范围守卫 | 同上 |
| 3 | 整理背包不能让多页物品一起排序 | 服务端 `InventorySortHandler:315` 按 `getSlotLimit()`（192）全量排序 —— 排序逻辑本身是全页的；但 `PacketCreator.modifyInventory:2809` 把条目数写进**单字节**（`writeByte`），一次产生 2×N（remove+add，最多 384）条 mod，客户端 `ModifyInventoryHandler:107` 原用 `int8_t size` 读 → 128..255 变负数 → 循环一次不跑 → 客户端图标完全不刷新，看起来"整理没用"；且 `SortResultHandler` 只切按钮不回第 1 页 | 客户端按 `uint8_t` 读计数（:109-114）；服务端按每包 100 条拆分下发（`InventorySortHandler:340-348`）；`SortResultHandler/GatherResultHandler` 调 `refresh_after_sort()`（:69-70/:87）→ 展开态 `apply_page(1)` + 增量重载，折叠态 `load_icons()`（`UIItemInventory.cpp:1703-1714`） | 客户端 Release x64 + 服务端 `mvn compile` 均通过；真机未测 |

**附带同类问题一并修**（点到面）：`draw():531` 的投射物标记 `get_slotpos(bulletslot)` 与问题 2 完全同源（绝对槽传进只认相对格的坐标函数），同样改为减 `full_page_offset`（:533-540）。

---

## 1. 证据链与分析

### 1.1 拖拽悬空链（问题 1）
```
用户按下图标 → UIItemInventory::send_cursor:1300 icon->start_drag_at() + UI::drag_icon(icon)
           → UIStateGame::drag_icon:1051 draggedicon = icon（裸指针，Optional 不拥有）
拖拽中滚动滚轮 → UIStateGame::send_scroll:980 → UIItemInventory::send_scroll:1500
           → change_page → apply_page:1512 → load_icons():603（原 icons.clear()）
           → 正在拖的 Icon 被析构，draggedicon 悬空
继续拖拽 → UIStateGame::draw draggedicon->dragdraw() 读已释放内存 → 预览是"另一件"
松手 → drop_icon/remove_icon():278 对野指针 reset() → 后续该格图标无法再拖
```
修复要点：**同一槽位物品未变就不重建 Icon**（ID+数量双比对），翻页只做增量同步；这是所有"拖拽中重建图标"路径的统一兜底。

### 1.2 绝对槽 vs 相对格（问题 2 / 投射物）
展开态坐标函数 `get_slotpos(slot)` 内部 `absslot = slot - 1`，再按 `PAGE_COLS*PAGE_ROWS=24` 分到 4 个横向页组（`page_dx={0,149,298,447}`，:1970-1984）。它只接受**页内相对格 1..96**；绘制循环本身已正确用 `abs = full_page_offset + rel` 取数据、用 `rel` 取坐标（:496-497）。但 `newslot` / `bulletslot` 都是服务端绝对槽，直接传进去就会按 `abs/24` 误判页组 —— 第 2 页的 97 被算成 page=4→钳到 3，边框/标记画到最右页。

### 1.3 单字节计数溢出（问题 3）
```
服务端整理 192 格：每个物品先 REMOVE(3) 再 ADD(0) → mods ≈ 2×N
PacketCreator.modifyInventory:2809 p.writeByte(mods.size())  // 单字节，>255 回绕
客户端 ModifyInventoryHandler:107 int8_t size = recv.read_byte()  // 128..255 → 负数
→ for (i=0; i<size; i++) 一次不执行 → 图标不更新
```
双向修复：客户端按无符号读（兼容 0..255）；服务端拆包保证每包 ≤100 条（原生字段语义内）。其他 `modifyInventory` 调用点均为 2–7 条，无同类风险，已逐一核查。

---

## 2. 改动清单

**客户端（E:\project\MapleStory-Client）**
- `IO/UITypes/UIItemInventory.cpp`
  - :533-540 投射物标记绝对→相对换算
  - :547-553 新入边框绝对→相对换算
  - :594-604 `update_slot()` 物品不变时复用 Icon
  - :622-644 `load_icons()` 增量 reconcile 替代 `clear()`
  - :1703-1714 新增 `refresh_after_sort()`
- `IO/UITypes/UIItemInventory.h:58-59` 声明 `refresh_after_sort()`
- `Net/Handlers/InventoryHandlers.cpp`
  - :69-70 / :87 整理/合并结果调用 `refresh_after_sort()`
  - :109-114 条目数按 `uint8_t` 读

**服务端（E:\project\BeiDou-Server_s9\gms-server）**
- `src/main/java/.../InventorySortHandler.java:340-348` 每 100 条拆一包下发

---

## 3. 验证与产物

- 客户端：`build-inventory-multipage-20261125.bat` → `build-inventory-multipage-20261125/MapleStory.exe`
  - SHA256 `5517cc76cfce7224241c27e414dfeefd9f66320c82ebbb6c4b0d42afeca04282`
  - 日志 `build_inventory_multipage_20261125.log`；仅有既存 warning（C4005/C4100/C4701/LNK4098 等），0 error
  - **live `E:\MXD\BeiDou-Client-xy\MapleStory.exe` 未被覆盖**（SHA 仍为 `3b2e2c84…`），未部署
- 服务端：`mvn -o -q compile -DskipTests` → exit 0；`target/classes/.../InventorySortHandler.class` 已更新
- 视频取证：`evidence/screens/frame_*.png`（用户提供 `XiaoYe_2026-11-25_23-09-20.mp4`，9.07s/610×292，抽帧放大 2×）

---

## 4. 待用户真机回归（未验收项）

1. 展开态：第 1 页拖装备 → 滚轮翻到第 2 页 → 松手落到空格 → 检查落点物品正确、落点物品可再次拖动。
2. 展开态第 2 页拾取新道具 → 新入边框是否贴在正确格子（含第 2 页首格 abs=97 的边界）。
3. 多页（≥100 件）按整理/合并 → 是否全部重排到 1..N、页码回 1、图标与服务端一致。
4. 折叠态整理/合并回归（不应回页，图标仍刷新）。
5. 消耗栏投射物标记在第 2 页的位置。

> 真实客户端行为尚未点测；本文件只声明源码级与编译级结论。原生行为口径来自本仓库既有 IDA/IMG 取证（`docs/features/inventory-expand-scroll-2026-11`、`docs/features/ida-v83-083-v83-i64-inventory-2026-11`）与双端协议结构，未新增 REA/IDA 取证明细。
