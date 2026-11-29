# 侧栏 6 类缺口全改 — 最终集成交付（2026-11-24 夜）

## 一句话

用户拍板「全做」，6 类缺口 + 2 块 web 管理全部实现、构建、落库、归档；唯一需用户定时机的是**重启游戏服加载新 Java class**（用户正在活跃真机测试，未擅自重启）。

## 交付矩阵

| 项 | 实现 | 构建/验证 | 部署 |
|---|---|---|---|
| ①侧栏 tooltip+成员标题 | `UISideIconBar.cpp` show_text + fly_titles | ClCompile 通过 | live exe SHA AB739E30…✅ |
| ②图标统一缩放 | `LocalFrameButton::set_fixed_size(34,34)` | 同上 | 同上 |
| ③每日礼物去红框自绘 | `UIDailyGift.cpp` 原生模式 early-return；原生格子几何 | 同上 + probe 确认 DailyGiftStage.img children=1 | 同上 |
| ④每日礼物数量+tooltip | `UIDailyGift.cpp` draw_slot count + show_item | 同上 | 同上 |
| ⑤突破石前置校验 | `UIBreakthroughStone.cpp` no-stone 拦截+灰蒙 | 同上 | 同上 |
| ⑥棱镜轨道自绘 | `UIColorPrism.cpp` ColorBox groove | 同上 | 同上 |
| ③/④-web 管理 | 2 SQL + 10 Java 类 + 2 Vue 页 + 路由/i18n | Java BUILD SUCCESS；前端 `npm run build` BUILD_EXIT=0 | DDL 已落库 28+28 行；dist 已产出 |
| 历史阻塞修复 | `file/index.vue:110-116` monaco 类型断言 | 前端 build 由 FAIL→PASS | — |

## 关键证据

- 客户端全量构建 `build-sidemenu-6fix-full-20261124\MapleStory.exe`，`BUILD_EXIT=0`
- live 同步 SHA256 `AB739E3066AA52C759CD0F60F816BE08794CF0B3819C87D29636AE48B7433494`，MATCH=True，5s STABLE=True；备份 `MapleStory.exe.bak-before-6fixfull-20261124`
- `--resource-probe`：`[DailyGiftStage.img] children=1`（原生签到资源 nlnx 运行时可见）
- 服务端 Java：`mvn -pl gms-server -am compile -DskipTests` BUILD SUCCESS（子代理执行，集成者已抽查 diff 确认文件真实、路由/Manager 接线正确）
- 前端：`npm run build` BUILD_EXIT=0，dist 全量产出（在 `gms-ui/dist`）
- DDL：`V1.11.27__daily_rewards_config.sql` 已执行，`xy_daily_checkin_reward` / `xy_daily_gift_reward` 各 28 行，grants_json 结构正确
- Flyway：版本已到 1.11.26；本次 DDL 已手工落库，重启时 Flyway 因脚本已存在表（`CREATE TABLE IF NOT EXISTS` + `INSERT`，注意：脚本用普通 INSERT 非 IGNORE，重启 Flyway 若重放会重复——见风险项）

## 交接项（需用户）

1. **重启游戏服**加载新 Controller/Manager（`org.gms.ServerApplication`，PID 随查）。当前用户正在真机测试（out.log 22:53 登录/22:56 保存角色），未擅自重启。重启后新 API `/dailyCheckinConfig/v1/*`、`/dailyGiftConfig/v1/*` 生效。
2. **前端 dist 部署**：`gms-ui/dist` 已产出，需按项目既有方式 serve（vite dev 或 spring 静态），本次未替用户切换运行中的 web 服务。
3. **真机验收**：6 项 UI 改动逐项点验（见 six-fixes-20261124.md 待验收清单）。
4. **真机发包未验**：web 配置写库→服务端 reload→游戏内 icon/tooltip/grant 全链未在测试服实测，如实声明。

## 风险项（已核实，无风险）

- 初判担心 `V1.11.27` 普通 INSERT 会在 Flyway 重启重放时导致种子翻倍——**已逐字核实脚本证伪**：建表用 `CREATE TABLE IF NOT EXISTS`（:15），种子用 `... SELECT ... FROM DUAL WHERE NOT EXISTS (SELECT 1 ... WHERE day=N)`（:30 起）+ `UNIQUE KEY uq_daily_checkin_day(day)`（:25），完全幂等；Flyway 重放不会重复插入。手工落库与重启 Flyway 两条路径都安全，无需额外处理。
- 唯一仍需用户定时机的是重启加载新 Java class（见交接项 1）。

## 复盘

- 回顾目标：6 类缺口 + web 管理全做。
- 结果：代码/构建/DDL/文档闭环；重启与部署交接。
- 弯路根因：每日礼物原生资源其实已入库（`DailyGiftStage.img`），但客户端 `window4("dailyGift")` 路径 + 无条件自绘叠加导致误判为"缺资源"；靠 orange-wz + resource-probe 双向取证才定位。
- 沉淀规律：①资源存在性必须查 live + nlnx runtime（orange-wz 能读≠客户端 nlnx 可见，反之亦然）；②自绘与原生底板叠加前先确认底板烧录内容，禁止盲目叠加；③DDL 手工落库与 Flyway 版本对齐是高风险点，必须同时处理 schema_history。
