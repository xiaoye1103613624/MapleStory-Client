# 宠物拾取时序重构 + 2430010 掉落移除（2026-12-09）

## 用户决策
- A1：服务端去掉 2430010（宠物玩偶任务道具）掉落
- B：按「动态可达范围走过去拾取→到位才发包→返回→超距瞬移→有朝向」重构拾取时序

## 七问
1. 是不是问题：是。①2430010 掉落是 12-04 migration 新加的，用户"原先没有"属实；②拾取时序反了（发现即发包→道具先飞走→宠物走空位）。
2. 类型：数据（掉落配置）+ 逻辑（拾取时序）。
3. 处理：A1 migration 删 2430010 掉落；B 重构 try_pet_loot 为「设锁→走到位→发包→清锁」。
4. 关联：PetLook 引导、MapDrops 查询、Drop.cpp 拾取动画、服务端 PetLootHandler。
5. 边界：不动其它 243 道具/脚本、不动服务端 PetLootHandler、不动手动 Z 拾取。
6. 闭环：代码+构建+迁移+部署闭环；真机用户预留。
7. 历史：本会话 pet-loot-no-warp（删过头）、pet-loot-walk-smooth（发现即发包）；本轮修正时序。

## 修改点（行号级）
| 文件 | 改法 |
| --- | --- |
| `BeiDou-Server_s9/.../db/migration/V1.11.66__remove_pet_doll_2430010_drop.sql` | 新建：`DELETE FROM drop_data/drop_data_global WHERE itemid=2430010`。版本号 1.11.65 被"skill modifier"占用（12-08 已装），改用 1.11.66 |
| `Character/Look/PetLook.h/.cpp` | 加 `loot_target_reached()` 到位判据（|dx|<=20&&|dy|<=40）；到位只停下**不清目标**（交 Stage 发包后清）；过远不引导也不清目标 |
| `Gameplay/MapleMap/MapDrops.h/.cpp` | 加 `has_loot(oid)` 转发 drops.get + is_pickable，供拾取锁判断目标是否还在 |
| `Gameplay/Stage.h` | 加 `pet_loot_lock_oid[3]` + `pet_loot_lock_at[3]` 逐宠拾取锁 |
| `Gameplay/Stage.cpp::try_pet_loot` | 重构：阶段1 已锁宠→到位且目标在→发包+清锁；目标失效/5s 超时清锁；阶段2 未锁宠→选最近 drop 设锁+set_loot_target，**不发包** |

## 证据链
- 2430010 掉落来源：`V1.11.43__drop_data_highver_supplement.sql` commit `363c26b365`（2026-12-04，412 条，2% 掉率）。
- 弹窗脚本：`scripts-zh-CN/npc/2040030.js:28`（玛尔仙子全文）。
- 拾取动画：`Drop.cpp:134-135`（PICKEDUP 飞向 looter）、`:176-180`（mode=5 looter=主人）。
- IDA 判据：`TryPickUpDropByPet@0x7f7540` 框内判据 → `0x7f75f8` 才发包（`_xy_test_temp/pet192/chain_decompile.json`）。

## 验证
- 客户端构建 build-pet-loot-timing-20261209 → EXITCODE=0，零编译错误。
- 服务端 openidea build_project → isSuccess:true；重启 runId=44，日志 `Successfully applied 1 migration ... v1.11.66`；DB 查 `count(2430010)=0`（改前 412）。
- 部署：live SHA `12b4f079b3d5173b94455805eed80442b6e02f47ecbed1c69bb742b94fa2bd5a` 与新产物逐字一致（00:40:19）。
- 真机未点测。

## 待用户实测
1. 宠物走到掉落物旁才拾取（不再吸过来、不再走空位）。
2. 拾取后宠物返回跟随主人；超距才瞬移；走动有朝向。
3. 不再弹玛尔仙子玩偶对话（2430010 掉落已移除）。

## 如实声明
- 主 live exe 曾在 00:36 被某流程删除（非我所为），本轮已把新产物部署回主 live 目录。反复覆盖来源未查明。
- 以上为源码/DB/构建/部署证据，未真机发包验收。
