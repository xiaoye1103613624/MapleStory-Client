# 登录通知挂任务告知 UI 修复 · 完整 diff（2026-12-14，仅提案，未落地）

> 用户决议：①GM 登录保持 GM-only（无暴露）；②顺带把全体登录通告从 type3 超喇叭改成系统公告字；③补喇叭/横幅特效音效；④先看 diff 再决定。
> 本文件是**完整补丁预演**，未写入任何源码文件，未编译，未部署。真机未验。
>
> ⚠️ **2026-12-14 083 一手 IDA 校验后更新**：已直连 Angel 083 IDA（端口 13338）取一手反编译，见 [IDA-VERIFICATION.md](IDA-VERIFICATION.md)。结论：**修改 3（收包侧加音效）建议撤销** —— 083 `OnBroadcastMsg`/FloatNotice/头像喇叭收包侧均无音效，加了反而偏离原生；音效只在发端点击道具（`play_game_sound(SP2305)`，仅 docs 转述）。修改 1、2 经 083 校验无误，保留。下方修改 3 段落仅作历史留档，不再建议落地。

---

## 修改 1（核心）— GM 登录通知不再占用 QuestAlarm 槽

目标：服务端 `PlayerLoggedinHandler.java:444-445` 停止误用 `earnTitleMessage()`（= `SCRIPT_PROGRESS_MESSAGE(122)`，原生是"任务进度"专用 opcode，083 IDA `OnQuestProgressUpdated_Script@0x6ce251` 语义）。改走 GM-only 黄字系统聊天包，保持 `broadcastGMMessage` 范围不变（GM-only，`Server.java:1141-1145` → `Channel.java:323-329` 的 `isGM()` 过滤）。

文件：`E:\project\BeiDou-Server\gms-server\src\main\java\org\gms\net\server\channel\handlers\PlayerLoggedinHandler.java`

```diff
--- a/gms-server/src/main/java/org/gms/net/server/channel/handlers/PlayerLoggedinHandler.java
+++ b/gms-server/src/main/java/org/gms/net/server/channel/handlers/PlayerLoggedinHandler.java
@@ -442,9 +442,15 @@
                      */
                  if (player.isGM()) {
-                    Server.getInstance().broadcastGMMessage(c.getWorld(), PacketCreator.earnTitleMessage((player.gmLevel() < 6 ? "GM " : "Admin ") + player.getName() + " 登录了游戏"));
+                    // 2026-12-14 修复：GM 登录提示不再误用 SCRIPT_PROGRESS_MESSAGE(122)。
+                    // 122 在 083 是 CNoticeQuestProgress 任务进度专用 opcode，客户端
+                    // MessagingHandlers.cpp:928-957 ScriptProgressMessageHandler 会无条件
+                    // emplace<UIQuestAlarm>() + push_progress(3s×5 槽)，导致 GM 登录文字
+                    // 显示在任务告知面板。改走 SET_WEEK_EVENT_MESSAGE(77) 黄字聊天行，
+                    // 范围依旧 broadcastGMMessage = GM-only（不暴露给普通玩家）。
+                    Server.getInstance().broadcastGMMessage(c.getWorld(),
+                        PacketCreator.sendYellowTip((player.gmLevel() < 6 ? "GM " : "Admin ") + player.getName() + " 登录了游戏"));
                 } else {
                     if (GameConfig.getServerBoolean("use_login_notification")) {
                         String msg = I18nUtil.getMessage("Character.login.globalNotice", player.getName());
                         Server.getInstance().broadcastMessage(c.getWorld(), PacketCreator.serverNotice(3, c.getChannel(), msg));
@@ -452,6 +458,7 @@
                     }
                 }
```

客户端**不动**：`ScriptProgressMessageHandler`（`MessagingHandlers.cpp:928-957`）保持 083 任务进度语义，继续 `push_progress`；这样真正的任务进度提示行为不变。

验收点（静态）：改后 GM 登录包 opcode = `SET_WEEK_EVENT_MESSAGE(77)`，客户端 `MessagingHandlers.cpp:559-580 WeekEventMessageHandler` → `chatbar->show_message(YELLOW)`，不会 `emplace<UIQuestAlarm>()`。

---

## 修改 2 — 全体登录通告从 type3 超喇叭改成系统公告字

目标：`PlayerLoggedinHandler.java:449` 的 `serverNotice(3, channel, msg)`（超级喇叭格式：聊天 MEGAPHONE 色 + `UIFloatNotice` 浮窗）改为系统公告 type6（淡蓝字聊天），语义更贴合"登录通告"且不再伪装成玩家喇叭。范围不变（全服 `Server.broadcastMessage`，`Server.java:1135-1139`）。

文件：同上 `PlayerLoggedinHandler.java`

```diff
@@ -446,9 +446,9 @@
                     if (GameConfig.getServerBoolean("use_login_notification")) {
                         String msg = I18nUtil.getMessage("Character.login.globalNotice", player.getName());
-                        Server.getInstance().broadcastMessage(c.getWorld(), PacketCreator.serverNotice(3, c.getChannel(), msg));
+                        // 2026-12-14：登录通告走系统公告 type6（淡蓝字聊天），
+                        // 不再使用 type3 超级喇叭格式（MEGAPHONE 色 + FloatNotice）。
+                        // 范围不变：Server.broadcastMessage = 全服全部频道全部角色。
+                        Server.getInstance().broadcastMessage(c.getWorld(), PacketCreator.serverNotice(6, msg));
                     }
```

依据：
- `PacketCreator.java:1313-1315` 明确 type3=Super Megaphone、type6=Lightblue Text。
- `PacketCreator.java:1356-1357` type6 包体追加 `writeInt(0)`；客户端 `MessagingHandlers.cpp:518-525` type6 跳过 4 字节后聊天黄字（注：本端 type6 实际渲染为 YELLOW，与 docs 注释"淡蓝"有偏差，如需改色请另拍板——见下方待决项）。
- 文案 `message_zh_CN.properties:5` = `[登录通告] : 玩家 {0} 登录了 北斗冒险岛。`

客户端**不动**。

---

## 修改 3 — 喇叭 / 横幅通知加音效（特效层，保守版）

目标：喇叭（SERVERMESSAGE type2/3/8/0x0A）与全服横幅（type4）收到时播放通用通知音效，使"通知"在听感上与 083 一致，不再只有文字。

> ⚠️ 证据边界：083 `_SendConsumeCashItemUseRequest@0x5ec4b7` 的 `play_game_sound(SP2305)` 仅有 docs 转述（`chat-display-and-megaphone-full-audit-2026-12-01/README.md:81`），本仓库**无该处反编译落盘**；本端 `Sound::Name` 无专用 megaphone 音效名（`Audio/Audio.h:39-69`）。故本 diff 采用已验证存在的 `Sound::Name::DLGNOTICE`（通用通知音，`UIMiscShells.cpp` 多处调用）作为保守替代；精确 SP 需后续取 083 直读 IDA / 真机标定。

文件：`E:\project\MapleStory-Client\Net\Handlers\MessagingHandlers.cpp`

```diff
--- a/Net/Handlers/MessagingHandlers.cpp
+++ b/Net/Handlers/MessagingHandlers.cpp
@@ -23,6 +23,7 @@
 #include "../../Gameplay/Stage.h"
 #include "../../IO/UI.h"
+#include "../../Audio/Audio.h"   // 2026-12-14：喇叭/横幅通知音效
@@ -388,6 +389,11 @@
 	void ServerMessageHandler::handle(InPacket& recv) const
 	{
 		int8_t type = recv.read_byte();
+
+		// 2026-12-14：喇叭/横幅通知播放通用通知音（听感对齐 083）。
+		// 083 精确音效锚点 play_game_sound(SP2305) 仅 docs 转述、无直读 IDA；
+		// 本端无专用 megaphone 音名，暂用 DLGNOTICE，需真机标定后再换精确 SP。
+		const bool notify_sfx = (type == 2 || type == 3 || type == 4 || type == 8 || type == 0x0A);
+		if (notify_sfx) Sound(Sound::Name::DLGNOTICE).play();
@@ -497,6 +503,7 @@
 		if (type == 3)
 		{
 			// Super megaphone：channel + ear
@@ -508,6 +515,7 @@
 		else if (type == 4)
 		{
 			UI::get().set_scrollnotice(message);
+			// 横幅滚动条本身无特效帧；音效已在函数入口统一播放。
 			// 已有滚动条，不强制 FloatNotice
 		}
```

依据：`Audio.h:39-69` `Sound::Name` 枚举、`Audio.cpp:125-128 / 160-164` 构造与 `play()`；`UIStatusBar.cpp:1941` 等已验证 `Sound(Sound::Name::DLGNOTICE).play()` 用法。

**不做**（明确不臆造）：v17.7 FloatNotice 多帧动画、MapleTV TVon 帧、192 家族喇叭皮肤、lType 背景块——这些是"高版本/083 有、本端缺"的既有缺口（`chat-display...README.md:94-106`），需先 orange-wz 取节点 + 本端 probe，不在这次会话凭空补。

---

## 汇总与待决项

| # | 文件 | 改动 | 风险 |
|---|---|---|---|
| 1 | `PlayerLoggedinHandler.java:445` | `earnTitleMessage()` → `sendYellowTip()`，仍 GM-only | 低（仅 GM 收到，不暴露） |
| 2 | `PlayerLoggedinHandler.java:449` | `serverNotice(3,…)` → `serverNotice(6,…)` | 低（type6 包体带 int，客户端已处理） |
| 3 | `MessagingHandlers.cpp:18+ / :389` | 加 `#include Audio.h` + 入口播 DLGNOTICE | 中（音效锚点是通用音，非 083 精确 SP，需真机标定） |

**待决**：type6 客户端当前渲染为黄字（`MessagingHandlers.cpp:521-523`），若你要的是"淡蓝"系统字，需另改客户端 type6 颜色映射（会牵动其它 GM notice，建议单独评估）。

**未做**：未落地任何文件、未编译、未部署、未真机验收。按你的要求"先看 diff 再决定"。
