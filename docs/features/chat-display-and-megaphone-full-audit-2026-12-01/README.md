# 聊天历史展示 + 各喇叭分发层级 · 全链路查证总结（防逻辑丢失）

2026-12-01 三路只读取证：当前端源码 + 083 原生（Angel IDB + MinMS 源码）+ 高版本（v17.7 / 192 资源 + 源码）。
**目的：彻底查证并总结，防止逻辑丢失；本轮不改代码。全部为静态证据，真机未验。**

---

## 一、服务端 type 语义全集（BeiDou-Server_s9）

### 1.1 SERVERMESSAGE type 表（PacketCreator.java）

| type | 语义 | 构造入口 | 客户端落点 |
|---|---|---|---|
| 0 | Notice 普通通知 | serverNotice(0) :1546 | ChatChannel::SYSTEM |
| 1 | Popup 弹窗 | serverNotice(1) | MessageType::RED |
| 2 | Megaphone 喇叭 | serverNotice(2) :1547 | SYSTEM + FloatNotice |
| 3 | Super Megaphone 超级喇叭 | serverNotice(3,ch,ear) :1577 | MEGAPHONE + SM + FloatNotice |
| 4 | Scrolling 顶部滚动 | serverMessage() :1539 | ScrollingNotice 滚动动画 |
| 5 | Pink→客户端红字 | serverNotice(5) :1548 | MessageType::RED |
| 6 | Lightblue→客户端黄字 | serverNotice(6) :1548 | MessageType::YELLOW (skip int) |
| 7 | NPC 广播 | serverNotice(7,npc) :1586 | [NPC n] + YELLOW |
| 8 | itemMegaphone 道具喇叭 | itemMegaphone() :6750 | MEGAPHONE + FloatNotice + 图标(预留) |
| 0x0A | Multi 三行喇叭 | getMultiMegaphone() :6989 | MEGAPHONE + FloatNotice |
| 0x0B | Gachapon 绿色提示 | gachaponMessage() :1663 | — |

字节结构（PacketCreator:1594-1619）：`byte type; [serverMessage时 byte 1]; msg(zh-CN 强制 GBK); type==3→byte(ch-1)+bool ear; type==6→int0; type==7→int npc`。

### 1.2 各喇叭分发（UseCashItemHandler.java，全内嵌 USE_CASH_ITEM itemType==507）

| 喇叭 | 号段 | case | type/opcode | 广播范围 |
|---|---|---|---|---|
| 普通 | 5071 | :297 | type2 | **本频道** |
| 超级 | 5072 | :305 | type3 | 全服 |
| MapleTV | 5075 | :308 | type3+特效 | 全服 |
| 道具 | 5076 | :348 | type8 | 全服 |
| 三行 | 5077 | :363 | type0x0A | 全服 |
| 头像/情景 | 539 | :503 | SET_AVATAR_MEGAPHONE(111)+10s CLEAR(112) | 全服 |
| **5070/5073/5074** | — | **无** | **:377 吞道具零广播（P1）** | — |

---

## 二、客户端频道/颜色/背景/字体体系（当前端）

### 2.1 ChatChannel 枚举（UIChatBar.h:92-104，10 个）
ALL / WHISPER / PARTY / GUILD / BUDDY / ALLIANCE / SPOUSE / MEGAPHONE / SYSTEM / GM

### 2.2 channel_color（UIChatBar.cpp:2369-2391）
ALL=WHITE、WHISPER=WHITE、PARTY=MEDIUMBLUE、GUILD=WHITE、BUDDY=MEDIUMBLUE、ALLIANCE=WHITE、SPOUSE=WHITE、**MEGAPHONE=SUPERNOVA**、SYSTEM=WHITE、GM=WHITE。
（注释 :2371-2376：对齐 MinMS 6 LineType；MEGAPHONE 的 SUPERNOVA 是本端自定色，MinMS 不产生喇叭聊天行。）

### 2.3 MessageType（UIChatBar.h:80-88）
UNK0/WHITE/RED/BLUE/YELLOW/GM → show_message(msg,MessageType) :2328-2356 映射颜色。

### 2.4 字体/背景（关键——防丢失）
- **字体统一 `Text::Font::A11M`、LEFT**（:2349/:2410/:2424）。
- **无逐频道背景色块**：classic 展开态整框一个 `ColorBox(566,h,黑0.5)`（:583-584），输入态上半透明（:614-615）；逐行只有 `text.draw()`（:596-598）。
- **无时间前缀、无频道标签**（标签由 handler 拼进字符串，如 `[Ch.N]`）。
- 历史上限 CAP=200（:2362-2367）。

---

## 三、三种呈现落点

| 落点 | UI | 定位 | 触发 |
|---|---|---|---|
| 1 聊天历史 | UIChatBar | 折叠态最新1条/classic黑底多行/modern位图框 | 所有 show_message |
| 2 中间/顶部广播 | ScrollingNotice(:22-76 黑底黄字滚动动画) + UIFloatNotice(UIMiscShells:6888，center_on_screen 居中偏上) | 顶部/居中 | type4→滚动；喇叭 push_fn |
| 3 高级喇叭动画 | UIAvatarMegaphone(UIMegaphone.cpp:77-117) | 独立窗，10s | itemType539→SET(111) |

UIStatusMessenger（右下角飘字，UIStatusMessenger.cpp:149）属"右下角状态飘字"，非严格右上。

---

## 四、三版本对照（防丢失核心）

### 4.1 083 原生（Angel IDB @13337 + MinMS 源码）——"多种展示方式"的权威
- **核心：`ChatLogDraw@0x8dbb93` 里 `lType ∈ {14,15,17,18,19,20,21}` 且 `v291[5]!=0` → 走"带背景色块 + 名字前缀分段绘制"分支**（原函数 L522-529）；type18/19 额外宽度(+39，L582-586)；颜色取 `CUIStatusBar+4*lType+3040` 的 DWORD；行高13px。
  → **这就是"有的字体不同、有的背景色不同"的实现：普通行纯文字，特定 lType 带背景块+名字加粗分段。**
- `OnBroadcastMsg@0xa22785` 分发 type 0-13：case0→CHATLOG_ADD(10)；case2→13(+8)；case3/8/9/10→SP_14/15/职业色；case4→CSlideNotice::SetMsg（滚动）；case7→CUtilDlgEx 弹窗；case11→19(gacha)/18。
- 头像喇叭 `HelloAvatarMegaphone@0x45b2b9` 尾部 `ChatLogAdd(lType:17...)` → **type17 同时有独立动画 UI(CAvatarMegaphone) + 聊天历史背景块**。
- 喇叭输入/发包：`CItemSpeakerDlg@0x5eb36d`、`CSpeakerWorldDlgEx@0x7e0c06`、`_SendConsumeCashItemUseRequest@0x5ec4b7`（opcode 0x4F：Encode2(type)+Encode4(itemid)+EncodeStr+Encode1(flags/whisper)+[whisper时 Encode4×2]+Encode4(tick)，`play_game_sound`(SP2305)，限流500ms）。
- MinMS 源码侧：UIChatBar 只有 6 LineType（WHITE/RED/BLUE/YELLOW/GREY，BLUE=#00BFFF），`send_line`(UIChatBar.cpp:506-538) 纯文字无背景块；**收包 type3 处 `recv.read_bool(); // megaphone` 直接丢弃标记**(MessagingHandlers.cpp:805)；无喇叭发包类、无 507x/539 itemid → **当前 MinMS 端喇叭退化为普通聊天行**。

### 4.2 高版本（v17.7 / 192 资源 + 源码）
- 192 `UIWindow2.img.xml`：Megaphone 有 **6 种背景**（backgrnd/super/guild/cake/pie/reserve）+ ch0~ch3 + chETC + chETC_noWhisper + Num_NoWhisper（禁密语变体）→ 家族喇叭、多背景皮肤、无密语喇叭是演化增量。
- v17.7 `UIWindow.img/FloatNotice` 有 `0~11+` 多项、每项 `0/1/2` 画布 + y(INT) = **多条纵向浮动通知带动画**；当前端 `UIMiscShells.h:1111-1123` 只有单 backgrnd+tip_label → **未接多条帧**。
- v17.7 `MapleTV.img` 有 `TVon/0~13+` 每帧 240×90 delay=150ms = **屏幕动画**；当前端 `UIMapleTV.cpp:17-45` 仅静态背景，**TVon 帧零命中** → **动画丢失**。
- V17.7 字体池 Tahoma/Arial Narrow；频道色无权威 RGB（Angel AddChatText 只确认 nIdx→{1,6,11,13}）。

---

## 五、缺口清单（防丢失——这些是"曾有多版本有、当前端丢"的逻辑）

| # | 缺口 | 证据 | 优先级 |
|---|---|---|---|
| 1 | **逐行背景色块 + 名字分段展示缺失**：当前端无任何 lType 走背景块分支；083 ChatLogDraw lType14/15/17/18/19/20/21 有 | 083 IDA 0x8dbb93 L522-529 vs 当前端 UIChatBar.cpp:596-598 | P1 |
| 2 | **普通喇叭(type2)走 SYSTEM 而非专属展示**：当前端 :539-546 走 ChatChannel::SYSTEM；083 case2→lType13 背景块分支 | MessagingHandlers.cpp:539 vs Angel 0xa22785 | P1 |
| 3 | **CLEAR_AVATAR_MEGAPHONE 复用隐患**：3 opcode 全 emplace 到 AvatarMegaphoneHandler；CLEAR 包只 writeByte(1)，handler read_int 读不足→复活动画+多一条聊天行 | PacketSwitch.cpp:601-603 / PacketCreator:1649 / WaveAShellHandlers.cpp:1059 | P1(潜在BUG) |
| 4 | **5070/5073/5074 吞道具零广播** | UseCashItemHandler.java:377 | P1 |
| 5 | **道具喇叭图标未展示**（type8 预留） | MessagingHandlers.cpp:411 注释 | P2 |
| 6 | **MapleTV TVon 帧动画未接** | UIMapleTV.cpp:17-45 vs v17.7 MapleTV.img | P2 |
| 7 | **FloatNotice 多条编号帧未接**（只有单帧） | UIMiscShells.h:1111-1123 vs v17.7 FloatNotice 0~11+ | P2 |
| 8 | **192 家族喇叭/多背景皮肤/noWhisper 变体未接** | 192 UIWindow2.img.xml:53977 | P2 |
| 9 | **无时间前缀**（083/高版本是否有待真机确认） | 当前端全文件无 strftime | P3 |
| 10 | **空壳 opcode** AVATAR_MEGAPHONE_RESULT(0x6E)/MAPLE_TV_USE_RES(0x6D)；无喇叭日志 | SendOpcode.java:136-137 | P3 |
| 11 | **无音效/动画特效**（当前端喇叭特效=文字色+弹条+飘字） | 全域无 megaphone Sound/Effect | P2 |

---

## 六、防丢失判据（供后续复查）
1. 当前端"逐行背景色块"若要补，锚点是 083 `ChatLogDraw@0x8dbb93` L522-529 的 lType 集合 {14,15,17,18,19,20,21}，不是新建机制。
2. 服务端新增喇叭 type 必须同步三处：SendOpcode.java 定义 + PacketCreator 构造 + MessagingHandlers.cpp 分支。
3. 任何喇叭"进聊天历史"和"独立动画"可并存（头像喇叭 type17 就是两者都有），不要二选一。
4. 高版本多条 FloatNotice 帧 / MapleTV TVon 帧是"动画丢失"参照，补动画前先 orange-wz 核对节点。
5. opcode 复用（CLEAR/SET 共 handler）必须按包体长度/字段区分，否则清除包会复活动画。

---

## 七、诚实边界
- 全部为源码 + IDA(IDB) + orange-wz 资源树静态证据，**未真机发包、未点测、未截图**。
- 083 itemid 号段静态命中经甄别为 StringPool 索引巧合，未确认；颜色 RGB 存实例数组未取到具体值；服务端 CField/CUser encode 未验（MinMS 无服务端源码、IDA 仅客户端）。
- "282"= round 编号（r282 MapleTV），非版本号；"192"为 UI 资源版本；"197"未找到独立目录。
- 本轮未改任何代码/配置；临时取证脚本为只读副产物。
