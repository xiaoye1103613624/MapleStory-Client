# 聊天区各来源消息展示 + 点击/右击发送人交互 全链路查证（2026-12-01）

只读取证（当前端源码 + MinMS + Angel v83 IDA），**真机未点测**。承接 `chat-display-and-megaphone-full-audit-2026-12-01`（色块/字体/喇叭），本轮补"各来源落地"与"名字点击交互"两盲区。

## 一、各来源消息展示——逐条闭环清单

渲染底座：`channel_color`(UIChatBar.cpp:2369-2391) 10 频道色；`show_message(msg,MessageType)`(:2328-2356) 6 类型色；字体统一 A11M；**无逐频道背景色块**（Message 结构无背景字段，绘制只按 MessageGroup 过滤）。

| 来源 | Handler:行号 | opcode注册 | 投递 | 颜色 | 判定 |
|---|---|---|---|---|---|
| 普通/GM | MessagingHandlers.cpp:577-609 | CHAT_RECEIVED@862 | gm?GM:ALL (:597) | WHITE | ✅ 正确；584 白标记弃用强转，修得对 |
| 好友 mode0 | MessagingHandlers.cpp:751-810 | MULTICHAT@616 | BUDDY (:802) | MEDIUMBLUE | ✅ [Buddy]前缀 |
| 组队 mode1 | 同上 | 同上 | PARTY (:803) | MEDIUMBLUE | ✅ [Party]前缀 |
| 家族 mode2 | 同上 | 同上 | GUILD (:804) | WHITE | ✅ 公会窗在场走 set_notice 分流 |
| 联盟 mode3 | 同上 | 同上 | ALLIANCE (:805) | WHITE | ✅ 联盟窗在场分流 |
| 密语 | MessagingHandlers.cpp:812-887 | WHISPER@617 | WHISPER(:840)/回执(:854)/失败RED(:856)/查找WHITE(:881) | WHITE/RED | ✅ 4分支齐全 |
| 夫妻 | MessagingHandlers.cpp:889-918 | SPOUSE_CHAT@618 | SPOUSE (:914/916) | WHITE | ✅ 婚礼窗分流 |
| 广播/通知 | PartyHandlers/GuildHandlers/AllianceHandlers/BuddyHandlers/MessengerHandlers 各 `ensure_sm` | *_OPERATION 等 | MessageType(非ChatChannel)→归组ALL | RED/WHITE/YELLOW | ✅ 功能在，但无统一 handler（设计选择） |
| 系统公告各type | MessagingHandlers.cpp:382-552 | SERVER_MESSAGE@864 | type0/2→SYSTEM; 3/8/0x0A→MEGAPHONE; 4滚动; 5RED;6YELLOW;7NPC黄 | 见上 | ✅ 分支齐；⚠️type0/2 注释"蓝/黄"与实现 WHITE 不符 |
| 表情/上线/假GM | ChatEmoticon/FamilyNotify/FakeGmNotice | 各自 | 头像/窗/黄字 | — | ✅ 均有归属 |
| **CHATTEXT1** | WaveAShellHandlers.cpp:4704-4728 | CHATTEXT1@816 | `static_cast<MessageType>(type)` (:4723) | type越界→RED+debug | 🔴 **P1：把 ChatReceivedHandler 已修的 type 强转 bug 又犯一遍** |

## 二、点击/右击发送人交互链

### 2.1 可点击名字（左键）——源码级闭环
- `show_message(prefix,speaker,msg,ch)` UIChatBar.cpp:2419-2438：`clickable=!speaker.empty()`(:2427)，`name_x_off/name_w` 用 Text.width 实时测(:2431-2432)。
- 命中 send_cursor(:1085-1135)：名字热区矩形(:1122) contains → `open_name_menu`(:1127)。
- 菜单 3 项(UIChatBar.h:510-516)：NM_WHISPER / NM_CHARINFO / NM_BUDDY。
  - 密语 `set_whisper_target`(:2491-2493→2546-2570)：只预填 `/w name ` + 聚焦，真正发包在后续 Enter→WhisperPacket(MessagingPackets.h:76-86, opcode120)。
  - 查角色 `find_character_id(name)`(:2497)，cid>0 才 CharInfoRequestPacket(opcode97)+UICharInfo，**依赖该角色本地地图已加载**（条件性空壳）。
  - 加好友 BuddyAddPacket(opcode130)(:2510)。

### 2.2 谁可点（speaker 传参核对）
- ✅ 可点：普通聊天(MessagingHandlers.cpp:607)、组队/好友/家族/联盟(:809)、密语(:840)、夫妻(:916)、自身回显(UIChat.cpp:52/ChatBar:3197)。
  - ⚠️ 普通聊天 speaker 取不到角色时走 2 参(:605)→不可点（条件性）；密语 speaker 带 `(chN)` 后缀，查角色用整串可能失败。
- ⚠️ 不可点（符合设计）：喇叭、系统/公会/联盟通知（全 2 参）。

### 2.3 右击——❌ 缺口
- UIChatBar 未 override rightclick（grep 0），落 UIElement.h:398 空默认 ⇒ 右键点聊天栏无反应。
- **"右击查看发送人"本端不存在**。

### 2.4 083 原生对照（语义偏差）
- MinMS 也无名字点击（UIChatBar.cpp:425-503 send_cursor 只吃点击），非权威来源。
- Angel v83 IDA：原生 ContextMenu 由**右击地图玩家身体**触发（`CUserLocal::HandleRButtonClk@0x95028f`→`sub_9726EA`→`CUIContextMenu@0x996570`），菜单 **8 项**：Info/Save/Trade/Whisper/Party/Guild/Claim/Family；Save=复制名字(非加好友)、Trade/Party/Guild/Claim/Family 各有发包。
- **偏差**：本端聊天菜单 3 项 vs 原生 8 项；"加好友"非原生项（原生=复制名字）；缺交易/组队/公会/家族/举报/复制名字 6 项。
- 证据边界：IDA 只坐实"右击地图玩家"，**未找到原生"点聊天栏名字"的反编译证据**，本端 3 项更像自研，非 1:1 还原。

## 三、缺口清单

| 等级 | 缺口 | 证据 |
|---|---|---|
| 🔴P1 | CHATTEXT1 type 强转 bug 重犯（越界→颜色丢失） | WaveAShellHandlers.cpp:4723 vs MessagingHandlers.cpp:593-596 |
| ⚠️P2 | 右击发送人链路缺失（UIChatBar 无 rightclick） | UIChatBar h/cpp grep 0 |
| ⚠️P2 | 菜单仅 3 项 vs 原生 8 项；"加好友"非原生项；缺交易/组队/公会/家族/复制名字 | UIChatBar.h:510-516 vs Angel 0x9967fb |
| ⚠️P2 | 查角色依赖本地 oid（条件性空壳） | UIChatBar.cpp:2497 |
| ⚠️P2 | 普通聊天/密语 speaker 取不到或带后缀→不可点/查角色失败 | MessagingHandlers.cpp:605/829 |
| ℹ️P3 | SERVER_MESSAGE type0/2 注释"蓝/黄"与实现 WHITE 不符 | MessagingHandlers.cpp:534 vs :542/2387 |
| ℹ️P3 | 名字热区 y 坐标口径源码自相矛盾（真机未验） | UIChatBar.cpp:1092/1122/1147 |
| ℹ️P3 | 无逐频道背景色块（设计现状，非 bug） | UIChatBar.h:236-252 |

## 四、诚实边界
全部源码/IDA 静态证据，未真机点测（未验证菜单可见性、实际发包、热区命中、颜色真机表现）。Angel IDA 只覆盖"右击地图玩家"，原生"点聊天名字"行为无反编译证据，不据此宣称原生行为。本轮未改任何代码。
