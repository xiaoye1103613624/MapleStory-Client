# 宠物 5 条死包：不接线的技术判定（2026-11-29，只读证据）

> 本轮"按推荐全改"批次中，宠物 5 条 c2s 死包**未接线**，原因不是遗漏，而是"当前端无可信输入源/服务端契约，强行接线属于想象修改"（skill 门禁 5 禁止）。此处给出逐包证据与解除预留条件。

## 判定（当前 HEAD 9a97c2bd）

| 包类 | 定义 | 当前 dispatch | 输入源 | 判定 |
|---|---|---|---|---|
| `PetChatPacket` 168 | `Net/Packets/PetPackets.h:73-85` | 无 | SoftKey `T` 分支为空壳（`IO/UITypes/UIMiscShells.cpp:6444-6446`） | **预留**：无可输入宠物说话文本的 UI |
| `PetAutoPotPacket` 171 | `PetPackets.h:119-131` | 无 | SoftKey `P` 分支为空壳（`:6450-6452`） | **预留**：无 useSlot,itemId 输入，且 `Configuration.h` 无 `pet_auto_pot` 配置 |
| `PetExcludeItemsPacket` 172 | `PetPackets.h:135-148` | 无 | SoftKey `E` 分支为空壳（`:6447-6449`） | **预留**：无逗号分隔 itemId 输入 UI |
| `DamageSummonPacket` 177 | `Net/Packets/SummonDragonPackets.h:62-73` | 无 | 召唤攻击走的是 `SummonAttackPacket`（`MapFieldMarkers.cpp:391-392`），damage/monsterId 由服务端权威裁决 | **不接**：客户端主动上报固定伤害会与 s9 服务端权威冲突 |
| `BeholderPacket` 178 | `SummonDragonPackets.h:77-88` | 无 | 注释明确"周期空报会打扰，仅包类就绪，不自动发"（`MapFieldMarkers.cpp:397-398`） | **不接**：需技能面显式触发点，空报会 spam 服务端 |

## 历史文档口径纠偏

- `docs/features/pet-summon-angel-calibration-2026-11/README.md`（2026-11-08）称 148/148 client_out 全 MATCHED、这些包有 dispatch 点（如 `UIMiscShells.cpp:6897/6908`）；当前源码这些行号已是空分支/无关代码，文档结论对本 HEAD 失效。
- 本轮不改这些包，避免"为闭环而造假包"破坏 s9 联机。

## 解除预留的条件

1. `PetChat`/`Exclude`/`AutoPot`：提供可用的 SoftKey 文本/数字输入 UI（或复用 `UITextInput`），并明确 s9 服务端字段契约后再接。
2. `DamageSummon`：确认 s9 `DamageSummonHandler` 需要客户端上报伤害（而非服务端权威），否则维持不接。
3. `Beholder`：提供暗骑凝视者技能面的显式触发入口（非周期空报）。
