# 五页签真机校验与闭环（2026-11-25）

> 用户指令：组队、好友、家族、家族联盟、拒绝列表真机校验并闭环。选路径 1（开 Computer Use 真机点验）。

## 0. 真机环境探查（证据）
| 项 | 实测 | 结论 |
|---|---|---|
| live exe | `E:/MXD/BeiDou-Client-xy/MapleStory.exe` SHA `e16fd031...`、5,805,056B、12:47:49 | **早于**社交修复 commit（13:24/13:45）→ live 不含五页签最新修复 |
| 客户端进程 | 6 × MapleStory.exe 在跑 | 部署前需关客户端 |
| 服务端 | java(228924) + mysqld 活，7575/8484 LISTENING | 真机服务端就绪 |
| 抓包日志 | packet_dump.log 停 11:23:35，仅登录/进场 | 需真机点验时产生新日志 |
| 桌面控制 | Computer Use OFF、windows-mcp 0 bridged | **需用户在 composer 左上角开启** |

## 1. 正确构建的待部署产物
- 用主工作树当前状态（含我全部社交修复 + 并行工作流 BattleStats/布局等 102 改动）独立输出构建：
  `tools/_fulllive_build_out/MapleStory.exe` 5,814,272B SHA `ea75e784...` RC=0/0 error。
- 干净 HEAD worktree 版（`_stage_build_out`，5,699,072B）**不要用**——缺并行改动，会回退。

## 2. 抓包日志交叉验证（2 字节小端 opcode，已纠正单字节误判）
- `BUDDY(63)` mode 0x07 ×168 → `BuddyHandlers.cpp:56 case 7` 写 BuddyListModel ✓
- `GUILD(65)` mode 0x1A ×16 → `GuildHandlers.cpp:58 case 0x1A` 写 GuildModel ✓
- PARTY/ALLIANCE 本日志 0 命中（未开页签），handler 全链路静态核对完整：
  PartyHandlers.cpp:117/131/161，AllianceHandlers.cpp:107-274。
- 拒绝列表：Angel `CConfig::LoadBlackList@0x49e303`（BlackListCnt + BlackList0..25，上限26）本地持久化；
  当前端 `UIUserList.cpp` `blacklist_names` **仅内存、重连即丢** → 真缺口（待闭环项）。

## 3. 真机点验清单（开 Computer Use 后执行）
1. 关旧客户端（6 进程）→ 部署 `_fulllive_build_out/MapleStory.exe` 到 live → 实时核对 SHA==`ea75e784...`（登录器会回滚，必须核）。
2. 登录测试号（日志中账号 Admin，需确认是否有公会/联盟数据；无则需含数据的号）。
3. 逐页签：组队（邀请/拒绝/搜索三态 Start/Hold/Stop）、好友（列表/分组/密语）、家族（成员/职位灰显——会长号可点管理、普通号应灰）、家族联盟（公会块/职位）、拒绝列表（添加/删除/重连保留）。
4. 每步看 UI 表现 + packet_dump.log 新封包 + setfield_trace.log，记录证据。
5. 发现问题回到源码修 → 重构建 → 重部署 → 重验，闭环。

## 4. 待闭环真缺口
- 拒绝列表持久化（对齐 Angel CConfig）：当前端内存态重连丢失。闭环方式：加 Setting Entry 落盘（Configuration.h/cpp + locale），或确认为"服务端下发即重建"则不需本地持久化——需真机确认 s9 是否下发黑名单。
