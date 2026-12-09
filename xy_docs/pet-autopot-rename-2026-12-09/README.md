# 宠物自动补血 + 改名 UI 入口（2026-12-09）

## 来源
用户确认 P 自动补血"和宠物装备/装备区槽位上的药水联动"、改名"是宠物装备改名吧"；并要求"可以补上"。查证后确认：
- 自动补血：MinMS `Stage.cpp:1108-1164`，绑定药水 id 存在 Player(`auto_hp_potion_id`)，本端等价 `Setting<AutoHpPotItem/AutoMpPotItem>`（已由 UIKeyConfig.cpp:1015-1016 / PlayerHandlers.cpp:471/492 save）。
- 改名：CASH 道具 itemType=517，服务端 `UseCashItemHandler:418-435` 已实现；双击 517 道具已打开 `UIUtilDlgExPet`（UIItemInventory.cpp:1257-1258），只差输入名字发包。

## 修改点（行号级）
| 文件 | 改法 |
| --- | --- |
| `Gameplay/Stage.h` | 加 `try_pet_auto_pot()` 声明 + `pet_autopot_cd_` 节流字段 |
| `Gameplay/Stage.cpp` | 实现 `try_pet_auto_pot()`：HP/MP 低于 `SysOptHpWarn/MpWarn`(阈值默认52%) → `AutoHpPotItem/AutoMpPotItem` 绑定 id → `find_item(USE,id)` 找槽 → `PetAutoPotPacket(slot,id)`；至少一只宠物召唤；1s 节流。update 里递减 cd + 调用 |
| `IO/UITypes/UIMiscShells.cpp` | `UIUtilDlgExPet::send_key` 的 R/N 分支：找 CASH 栏 517xxxxx 改名道具 → 弹 UISoftKey 输入新名 → `UsePetNameTagPacket(cash_slot, name_item_id, text)` |

## 关键纠错
- 初次按 MinMS 3 参数写 `PetAutoPotPacket(pet_slot, slot, id)` 编译报错 C2440；核对 s9 `PetAutoPotHandler:35-42` 协议=(byte,long,int,short slot,int itemId) 无 pet_slot，本端包类 2 参数正确 → 改回 `PetAutoPotPacket(slot,id)`。**未凭想象改协议，按服务端 handler 校准**。

## E 排除道具可编辑（已完成）
- `IO/UITypes/UICharInfo.h`：加 `send_icon()` override 声明。
- `IO/UITypes/UICharInfo.cpp`：加 PetPackets.h + `<algorithm>` include；实现 `send_icon()`——EXCLUDE 子窗激活 + 拖入真实道具图标（itemId>0, tab!=NONE）+ 命中自己(target_cid==self)、取首只宠物 uid → 去重后 `PetExcludeItemsPacket(pet_uid, list).dispatch()` + 本地 `store_excluded_items` 回显。走 UIStateGame::drop_icon:329-333 的 get_front→send_icon 默认路由，无需改 UIStateGame。
- 链路：服务端 `PetExcludeItemsHandler:40-72` 收完整列表 → updatePetExcludedItems+commit；拾取时 `PetLootHandler:68-87` 过滤。原生 MinMS 是 UIEquipInventory.cpp:486-493 点屏添加，本端改为个人情报子窗拖入。

## 验证
- 构建 build-pet-native-20261209 → EXITCODE=0，零编译错误（最终产物 SHA `38c95959…`）。
- 部署：用户授权结束 PID 43352 → 备份 `.bak-pet-pre-20261209`（部署前 `341a9049…`）→ 覆盖；live SHA `38c95959…` 与新产物逐字一致。
- **重新部署（2026-12-09 12:12）**：30 分钟后实时核对发现 live 已被外部流程覆盖（先 `45e85030…` 11:46，再 `b98fe702…`），我上轮声明失效。用户选 A 重新部署 → 备份 `.bak-b98fe702-20261209` → 覆盖；双次核对（立即 + 5 秒后）live SHA 均为 `38c959597b6e1fc92beeab84009f8d7c4c9a6ad9c47a8148c7dacdf8590b7f6a`，与目标一致。覆盖源仍未查明，用户已知 live 可能被再次回滚。

## 声明
源码静态 + 构建证据，未真机发包验收。真机需验证：HP/MP 低于阈值自动用绑定药水；双击 517 道具开窗按 R 改名生效。
