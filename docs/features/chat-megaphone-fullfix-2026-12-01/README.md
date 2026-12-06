# 聊天/喇叭全缺口补全（2026-12-01）

承接 `chat-sources-and-name-click-audit` + `chat-display-and-megaphone-full-audit` 两份审计，按 angel v83 原生证据补齐**有确凿证据**的缺口。原则：不偏差、不残缺；证据不足项显式暂缓，不硬造。

## 一、已实现（全部双端编译通过 + 部署）

### 服务端（BeiDou-Server_s9，10:48 重启生效）
- **P1-C 5070/5073/5074 吞道具零广播**：`UseCashItemHandler.java:376-386` switch 加 `default` 分支——心形/骷髅高质地/廉价喇叭按超级喇叭 type3 全服广播，按 available 守卫读包避免错位，补审计日志。杜绝"道具消失、屏幕无反应"。

### 客户端（SHA `0f14a2e5`）
- **P1-A CHATTEXT1 type 强转 bug**：`WaveAShellHandlers.cpp:4713-4745` 对齐 ChatReceivedHandler:593-607——不再 `static_cast<MessageType>(type)`（越界→RED 颜色丢失），改走 gm→GM/否则 ALL 频道白字；保存 gm 变量；speaker 可点。
- **P1-B CLEAR_AVATAR_MEGAPHONE 复用隐患**：新增 `AvatarMegaphoneClearHandler`（WaveAShellHandlers.h/cpp），CLEAR(112) 注册到它——只 `UI::remove(AVATARMEGAPHONE)` 关窗，不解析 SET 包体、不弹窗、不加聊天行。断掉"清除包复用 SET handler 整包错位→复活动画+多一条聊天行"。
- **P1-D 普通喇叭 type2 专属展示**：`MessagingHandlers.cpp:532-548` type2 走 `ChatChannel::MEGAPHONE`（SUPERNOVA 色）而非 SYSTEM 白字，与 type3/8/0x0A 口径统一，FloatNotice 保留。
- **P2-A 右击发送人**：`UIChatBar` 加 `rightclick` override（h/cpp），复用 send_cursor 名字命中弹菜单。
- **P2-B 名字菜单对齐原生 8 项**：枚举改 6 项（INFO/COPYNAME/TRADE/WHISPER/PARTY/GUILD），对照 angel v83 ContextMenu 8 项（去掉本端无系统的 Claim/Family，不做空壳）。发包：查角色 CharInfoRequest、复制名字 setclipboard（原生 Save 语义，替换原"加好友"）、交易 TradeInvitePacket(cid)、密语 set_whisper_target、组队 PartyInvitePacket(name)、公会 GuildInvitePacket(name)。
- **P2-C 查角色**：依赖本地 oid（服务端 CharInfoRequestHandler:37 仅支持同地图），菜单中 give 明确提示——不虚构全服查角色协议。
- **P2-D speaker 传参**：`MessagingHandlers.cpp:832-843` 密语 speaker 用纯 sender、频道标记放 prefix，避免整串 "name (chN)" 查角色失败。

## 二、暂缓（证据不足，硬做会偏差/残缺——按用户"不要偏差残缺"原则）

| 项 | 为何暂缓 | 补做前提 |
|---|---|---|
| P2-E 逐行背景色块+名字分段 | 083 `ChatLogDraw@0x8dbb93` 的颜色存 `CUIStatusBar+4*lType+3040` 实例数组，静态 IDB 未取到具体 RGB；当前端无 lType 概念。凭空定色=偏差 | 真机截图取原生色值，或提供可解析的原生色表 |
| P2-F 道具喇叭图标 | type8 `addItemInfo` 解析+图标渲染要动 UIChatBar 渲染层，原生图标呈现契约未取到 | 原生道具喇叭截图/资源定位 |
| P2-G MapleTV TVon 帧 / FloatNotice 多条帧 / 192 家族喇叭 | v17.7 资源树已知节点，但需跨版本 key 转换（192 零 IV→本端 GMS）且真机观感未验 | 按 AGENTS.md 密钥门禁 batch_convert_key 后真机短启 |
| P3 时间前缀 | 083/高版本是否有时间前缀未静态确认 | 真机确认原生聊天行是否带时间 |

**这些不是"忘了"，是证据门槛未达。按 skill 门禁 5/18「禁止想象修改」，不做半成品。**

## 三、部署与验证
- 服务端 `mvn compile` EXIT=0，客户端 build EXITCODE=0。
- live / 回滚源 build-eight-issues / build-nxcache-perf 三处 SHA 统一 `0f14a2e5`（B 方案防回滚）。
- 服务端 PID 65244，10:48 启动（晚于 10:13 class 编译）→ 服务端改动已生效。
- **未真机点测**，不宣称已修复。

## 四、真机复验清单
1. 启动后核对 live SHA 仍为 `0f14a2e5`（回滚机制是否根治）
2. 5073/5074/5070 喇叭：使用后全服广播，不再吞道具无反应
3. 普通喇叭 type2：聊天栏洋红字（MEGAPHONE 色），不再是白字
4. 头像喇叭：使用→出现动画窗；10s 后自动消失（CLEAR 生效），不再复活动画+多一条聊天行
5. CHATTEXT1：颜色不丢（不再异常红字）
6. 聊天名字：左击/右击都弹菜单；6 项（查看角色/复制名字/交易/密语/组队/公会）；复制名字进剪贴板；组队/公会邀请发包
7. 密语：名字可点、查角色用纯名字
8. 暂缓项（背景色块/道具图标/动画）：本版未做，符合预期

## 五、诚实边界
- 服务端协议改动影响所有连该端客户端，多端需回归。
- 暂缓项缺精确原生证据，未硬做；用户若提供色值/资源/真机对照，按 083 权威实现继续补。
- 全程未真机点测；登录器回滚只做"三处统一"缓解，未找到触发源。
