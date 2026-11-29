# 回归修复：退出商城后 NPC 点不了 / 商城进不去（2026-11-28 晚）

> 用户反馈：部署 `16bd385f…` 后，游戏中 NPC 点击无反应、商城进不去（在线 19 分钟持续状态）。
> 证据：live SHA `16bd385f…`（确为我上轮部署）、服务端 out.log 干净、客户端在线 PID 74856。

## 1. 根因（行号级，我上一轮引入的回归）
上一轮为解决「退出商城后 NPC/传送门消失」，我把 `UICashShop::exit_cashshop()` 里的 `PlayerLoginPacket` 换成 `ChangeMapPacket`，**并错误地认为 PlayerLoginPacket 只是换线专用**。这是误判。

完整链路（服务端一手）：
1. 进商城 `EnterCashShopHandler`：`mc.setAwayFromChannelWorld()` + `removePlayer`，玩家离开地图。
2. 退出商城发 `ChangeMapPacket()` 空包 → 服务端 `ChangeMapHandler:71 p.available()==0 → enterFromCashShop`（:188-208）：`cashShop.open(false)` + `setSessionTransitionState()` + 发 `getChannelChange`（CHANGE_CHANNEL 换线包）。
3. 客户端收 CHANGE_CHANNEL → `ChangeChannelHandler::handle`（PlayerHandlers.cpp:50）→ `parse_login` 重连新频道。
4. 新频道服 `PlayerLoggedinHandler.validateState:108` 要求 `!isLoggedIn()`，必须收到 `PlayerLoginPacket(cid)` 才把玩家加回地图、下发 SET_FIELD（NPC/Mob/传送门/可交互状态）。
5. **关键**：商城退出这条换线不经过 `UIChannel`，没有 `expect_channel_reentry()` 标记（`UIChannel.cpp:366` 才设置），所以 `LoginParser::parse_login:296 if(channel_reentry_pending)` 为 false，**不补发 PLAYER_LOGIN** → 玩家卡在 logged-out → NPC 点不动、商城进不去。

上一轮删掉 `exit_cashshop` 的 PlayerLoginPacket 后，商城退出路径再无任何地方补发 PLAYER_LOGIN（BtExit 按钮路径本来也没发，之前能退是靠别的时序侥幸），于是回归。

## 2. 修复（一次性，两处）
| # | 落点 | 改动 |
|---|---|---|
| 1 | `Net/Handlers/PlayerHandlers.cpp:81 ChangeChannelHandler::handle` | 在 `parse_login` 之前调 `LoginParser::expect_channel_reentry()`，让**所有** CHANGE_CHANNEL 回包（含商城退出换线）在 parse_login 重连后的新连接上补发 PLAYER_LOGIN。UIChannel 主动换线也设此标记，重复设 true 无害（parse_login 消费一次置 false）。 |
| 2 | `IO/UITypes/UICashShop.cpp:1790 exit_cashshop(bool)` | 保留 `ChangeMapPacket()`（触发服务端关商城+换线），明确注释 PlayerLoginPacket 必须由 ChangeChannelHandler 在新连接补发，不能在旧连接立即发。 |

- 未恢复 `exit_cashshop` 里的 `PlayerLoginPacket`：因为它在旧商城连接上立即发是错误时序；正确时序是重连后由 parse_login 补发（#1 已保证）。
- `PlayerHandlers.cpp:80` 换线完成残留清理仍传 `exit_cashshop(false)`（不发 ChangeMapPacket），保持不变。

## 3. 构建部署
- 强制真重建 + 完整链接 EXITCODE=0，无 error。产物 `build-cashshop-reentry-fix-verify/MapleStory.exe` SHA `e56431f00ec5eabbf03d9eb0a13cc747e337b1d0f5475a6052f3cf94029be6ff`。
- 部署：rename-then-replace 成功（在线玩家 PID 74856 锁 exe，rename 绕过，未杀进程）。live SHA = 产物，+10s/+5s 稳定。locale 一致 `1abf5505…`，DBG 0。
- `MapleStory.exe.locked-old` 被在线进程锁着暂不可删，无害。

## 4. 诚实边界与用户操作
- **未真机点测**（登录由用户操作），以上是源码级根因修复。
- **重要**：当前在线的玩家（PID 74856）是在旧 exe/logged-out 状态下登录的，**必须完全退出客户端并重新登录**，新逻辑才会生效；重进后 NPC/商城应恢复正常。
- 复验清单：
  1. 重新登录后 NPC 可点击、传送门可进、商城可进。
  2. 进商城再退出（EXIT/ESC/窗口X 三种），回到地图后 NPC/传送门正常、可继续交互。
  3. 主动换频道（UIChannel）仍正常（回归项，标记重复设无害）。
- 验收前实时核对 live SHA 当前 `e56431f0…`（登录器会回滚）。
