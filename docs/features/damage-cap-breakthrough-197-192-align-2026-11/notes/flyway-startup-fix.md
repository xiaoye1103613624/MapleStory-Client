# 服务端启动失败修复：Duplicate column name 'limitBreak'（2026-11-25）

## 症状
服务端启动报：
```
Message    : Duplicate column name 'limitBreak'
Location   : db/migration/V1.11.30__add_equip_limitbreak.sql (target\classes\db\migration\...)
```

## 根因
上一轮在用户授权下**通过 dbx 手工执行了 DDL**，把 `limitBreak/addLimitPoint/addLimitNum` 3 列加到了 `inventoryequipment` 和 `auctionequipment`。但 `V1.11.30__add_equip_limitbreak.sql` 写的是**朴素 `ALTER TABLE ... ADD COLUMN`（非幂等）**，Flyway 启动时再执行一次 → 重复列报错，且 `flyway_schema_history` 留下 `success=0` 的失败记录（installed_rank=133）。MySQL 无 DDL 事务，失败记录不会自动回滚，Flyway 拒绝带失败记录启动。

## 修复（已完成，启动实测通过）
1. **迁移脚本改幂等**：`V1.11.30__add_equip_limitbreak.sql` 按项目既有 `V1.11.15` 模式改用 `information_schema.COLUMNS` 守卫 + `PREPARE/EXECUTE/DEALLOCATE`——列存在走 `SELECT 1` 跳过，不存在才 `ADD COLUMN`。6 列（两表各 3）各自守卫。`target/classes` 已刷新（`process-resources` EXIT=0，含 7 处 information_schema）。
2. **清除失败历史行**：`DELETE FROM flyway_schema_history WHERE installed_rank=133 AND version='1.11.30' AND success=0`（用户此前已授权直接操作 BD 测试数据；此处为修复启动阻塞的等价 DML）。
3. **实测启动**：用 `_restart_qa.bat` 原样起服，日志 `_verify_flyway_start2.log` 显示：
   - `Migrating schema beidou to version "1.11.30 - add equip limitbreak"`（幂等跳过已存在列，成功）
   - `Successfully applied 5 migrations ... now at version v1.11.34`
   - `Started ServerApplication in 7.688 seconds` / `北斗 启动完成` / `已开启登录端口 8484`
   - `flyway_schema_history` 中 V1.11.30 `success=1`（复核）
4. 验证结束后无遗留 java 进程、8484 未监听（验证用进程已终止），不占用用户自行起服的端口。

## 教训
- 手工改库（dbx）与 Flyway 迁移脚本必须二选一或脚本幂等；本项目所有 `ADD COLUMN` 迁移都应按 V1.11.15 的 information_schema 守卫写。
- 用户报"服务端启动报错"时，先查 `flyway_schema_history success=0` 记录，再决定改脚本 vs repair。
