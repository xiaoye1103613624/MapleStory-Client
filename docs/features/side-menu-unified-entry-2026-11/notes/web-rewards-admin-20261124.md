# 每日签到 / 每日礼物奖励 后台 Web 管理（2026-11-24）

> 对齐模板：魔女森林 / 突破石档位管理（WitchConfigController + BreakthroughTierDO + WitchConfigManager + breakthroughStone/index.vue）。

## 1. 目标与实现范围

将 `DailyCheckinRewards` / `DailyGiftRewards` 两个 Java 静态常量表改为「DB 权威 + Web 可配 + reload 热更」：

- 2 张 28 天配置表（每行一天），建表 SQL 落迁移目录，**未在库上执行 DDL**。
- 2 DO + 2 Mapper + 2 Manager（缓存 + reload + DB 空回退常量）+ 2 Service + 2 Controller。
- 两个 Rewards 类的公开方法改从缓存读，handler/PacketCreator 调用方零改动。
- 2 个 Vue 管理页（28 天行内编辑 + 保存 + reload + 状态条）、API ts、中英 locale、路由菜单。

**兼容语义（与 WitchConfigManager「严格 DB」相反）**：DB 表空 / 读取异常 → 回退现有 Java 常量表，保证未建表也能开服发放。这是需求明确要求，不是偷换。

## 2. 表结构（`gms-server/src/main/resources/db/migration/V1.11.27__daily_rewards_config.sql`）

| 表 | 关键列 | 说明 |
| --- | --- | --- |
| `xy_daily_checkin_reward` | `day`(1..28, UNIQUE), `icon_item_id`, `mesos`, `grants_json` | 每天图标 + 金币 + 发放列表 JSON |
| `xy_daily_gift_reward` | `day`(1..28, UNIQUE), `item_id`, `count`, `mesos` | 每天道具 + 数量 + 金币 |

- `grants_json` 格式：`[{"itemId":2000000,"qty":5}]`，由 fastjson2 反序列化为 `DailyCheckinRewards.Grant[]`，多物品发放可恢复。
- 两表各含 28 行幂等种子（`WHERE NOT EXISTS`），与升级前 Java 常量逐日一致。
- `CREATE TABLE IF NOT EXISTS`，MySQL 8 / InnoDB / utf8mb4。
- **AI 未执行 DDL**：迁移脚本仅落盘，需运维手动执行（见交接项）。

## 3. 接口（信封统一 `ResultBody` / `SubmitBody`，interceptor 自动包 requestId）

| 路由 | 方法 | 说明 |
| --- | --- | --- |
| `/dailyCheckinConfig/v1/list` | GET | 28 天列表 |
| `/dailyCheckinConfig/v1/save` | POST | 单天 upsert（按 day 业务键） |
| `/dailyCheckinConfig/v1/saveBatch` | POST | 整表批量保存（前端主用） |
| `/dailyCheckinConfig/v1/reload` | POST | 热重载 + 返回 `{dayCount, dbBacked, loaded}` |
| `/dailyGiftConfig/v1/list` | GET | 28 天列表 |
| `/dailyGiftConfig/v1/save` | POST | 单天 upsert |
| `/dailyGiftConfig/v1/saveBatch` | POST | 整表批量保存 |
| `/dailyGiftConfig/v1/reload` | POST | 热重载 + 状态反馈 |

## 4. 路由菜单（Vue）

- `src/router/routes/modules/game.ts` 新增 `dailyCheckinConfig` / `dailyGiftConfig` 两子路由（admin 角色）。
- locale key：`menu.game.dailyCheckinConfig` / `menu.game.dailyGiftConfig`，中英双语已注册到 `src/locale/{zh-CN,en-US}.ts`。
- 页面：`src/views/game/dailyCheckinConfig/index.vue`、`src/views/game/dailyGiftConfig/index.vue`；API：`src/api/dailyCheckinConfig.ts`、`src/api/dailyGiftConfig.ts`。

## 5. 改动文件清单

**新增（Java）**
- `dao/entity/DailyCheckinRewardDO.java`、`dao/entity/DailyGiftRewardDO.java`
- `dao/mapper/DailyCheckinRewardMapper.java`、`dao/mapper/DailyGiftRewardMapper.java`
- `server/daily/DailyCheckinConfigManager.java`、`server/daily/DailyGiftConfigManager.java`
- `service/DailyCheckinConfigService.java`、`service/DailyGiftConfigService.java`
- `controller/DailyCheckinConfigController.java`、`controller/DailyGiftConfigController.java`

**修改（Java）**
- `server/DailyCheckinRewards.java`：新增 `defaultReward(int)`（直读常量防递归），`iconItemId/grantDay/tooltip` 改走 `current()`→Manager
- `server/DailyGiftRewards.java`：同上，`itemId/count/mesos/grantDay` 改走缓存
- `manager/ServerManager.java`：启动后加载两个 Manager（Server.init() 之后）

**新增（前端）**
- `gms-ui/src/api/dailyCheckinConfig.ts`、`dailyGiftConfig.ts`
- `gms-ui/src/views/game/dailyCheckinConfig/{index.vue,locale/zh-CN.ts,locale/en-US.ts}`
- `gms-ui/src/views/game/dailyGiftConfig/{index.vue,locale/zh-CN.ts,locale/en-US.ts}`

**修改（前端）**
- `gms-ui/src/locale/zh-CN.ts`、`en-US.ts`（import + spread）
- `gms-ui/src/router/routes/modules/game.ts`（两菜单项）

**新增（SQL）**
- `gms-server/src/main/resources/db/migration/V1.11.27__daily_rewards_config.sql`

## 6. 验证结果（实际命令输出）

### Java 编译
```
cd /e/project/BeiDou-Server_s9 && mvn -pl gms-server -am compile -DskipTests
[INFO] gms-server ......................................... SUCCESS [ 21.767 s]
[INFO] BUILD SUCCESS
[INFO] Total time:  22.046 s
[INFO] Finished at: 2026-11-24T22:55:46+08:00
```
编译 1365 源文件，exit 0。

### 前端类型检查
```
cd /e/project/BeiDou-Server_s9/gms-ui && npm run type:check
> vue-tsc --noEmit --skipLibCheck
REAL_EXIT=2
src/views/game/file/index.vue(110,33): error TS2339: Property 'javascriptDefaults' ...
src/views/game/file/index.vue(114,33): error TS2339: Property 'javascriptDefaults' ...
src/views/game/file/index.vue(116,43): error TS2339: Property 'ScriptTarget' ...
ERRORS IN NEW/MODIFIED FILES: ZERO (grep no match)
```
- 新增/修改文件 **0 错误**（dailyCheckinConfig / dailyGiftConfig / locale / router / api 均无命中）。
- 3 条错误全部在 `src/views/game/file/index.vue:110-116`（monaco-editor deprecated API），为**本任务前就存在**的历史基线问题（git status 显示该文件未被本次修改），按最小改动原则不触碰，如实披露。

## 7. 交接项（无法由本任务闭环）

1. **DDL 需人工执行**：`V1.11.27__daily_rewards_config.sql` 需运维在目标库手动执行（或走项目既有 Flyway 流程），AI 未连生产库执行任何 DDL。
2. **服务端需重启**：新增 Controller/Service/Manager 与启动加载点改动需重启 gms-server 生效。
3. **前端需重新构建部署**：Vue 新增页面/路由/locale 需 `npm run build` 并部署静态资源后可见（本次仅做 vue-tsc 类型检查，未跑 vite build）。
4. **真机联调未验**：Web 页面对接口的实际发包、游戏内 icon/tooltip/grant 展示需在测试服实测；本任务完成的是编译 + 类型检查层闭环。
