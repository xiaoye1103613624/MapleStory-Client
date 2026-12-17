# 083 原生 IDA 完整校验：聊天历史背景 / 喇叭 / 横幅（2026-12-14）

> 用户指令：「ida 验证的原生可直接接受，聊天历史记录背景、喇叭、横幅建议还是完整校验一下」。
> 本轮**直连 Angel 083 IDA MCP**（端口 **13338**，`server_health` 返回 `E:\MXD\反编译IDA\v83\`Angel.i64`，imagebase 0x400000，hexrays ready，strings 1281）取**一手 Hex-Rays 反编译**。
> 文档里写的 13339 已失效（无监听）；当前 Angel 083 实际挂 13338，BeiDou V17.7 挂 13337（PID 41960）。已用 `server_health` 逐端口确认 IDB，未把 095/V17.7 当 083。
> 反编译产物落盘：`tools/_v83_ChatLogDraw.c`、`tools/_v83_ChatLogAdd.c`、`tools/_v83_out/{OnBroadcastMsg,SlideNotice_SetMsg,SlideNotice_OnCreate,FloatNotice_Create,UIStatusBar_FloatNotice,AvatarMegaphone_OnCreate}.c`。
> **真机未发包、未点测、未截图**；未改任何源码；未声明任何部署。

## 0. 权威函数地址（本轮 func_query / lookup_funcs 一手取得）

| 函数 | 地址 | size | 来源 |
|---|---|---|---|
| `CUIStatusBar::ChatLogDraw` | `0x8dbb93` | — | `angel-gap-feature-ea.json:818-820` + 本轮 decompile |
| `CUIStatusBar::ChatLogAdd` | `0x8db070` | — | 同上 :808-810 + 本轮 decompile |
| `CWvsContext::OnBroadcastMsg` | `0xa22785` | 0xf4e | 本轮 `func_query`（`?OnBroadcastMsg@CWvsContext@@QAEXAAVCInPacket@@@Z`） |
| `CSlideNotice::SetMsg` | `0x7e16fe` | 0x793 | 本轮 func_query |
| `CSlideNotice::OnCreate` | `0x7e1686` | 0x78 | 本轮 func_query |
| `CFloatNotice::CreateFloatNotice` | `0x58c53b` | 0x776 | 本轮 func_query |
| `CUIStatusBar::FloatNotice` | `0x8d5acd` | 0x5e | 本轮 func_query |
| `CUIAvatarMegaphone::OnCreate` | `0x7f1196` | 0x2d8 | 本轮 func_query |

---

## 1. 聊天历史背景块 —— ✅ 083 原生确认，当前端**部分实现**

### 083 一手证据（`tools/_v83_ChatLogDraw.c`）
- **背景块分支条件**（`:522-529`）：
  ```
  lType ∈ {14,15,20,21,17,18,19}  AND  v291[5] != 0
  ```
  与 docs 转述的 `{14,15,17,18,19,20,21}` 完全一致 —— 现由一手反编译坐实。
- **颜色表**（`:476` / `:575`）：`v28 + 4 * lType + 3040` 取 DWORD 作字体色（`sub_4284A5`），docs 描述正确。
- **名字分段**：`:532` `ZXString::Find(58)` 即找冒号 `:`，`:533` `Left()` 取冒号前一段作名字，`:537-563` 按 lType 18/19 决定名字宽度补白；`:582-586` 18/19 额外宽度 `+39`（`v289=39`）。即"带背景块 + 名字前缀分段绘制"。
- **行高**：`:515` `13 * (-1 - v284)`，与 docs 的 13px 行高一致。

### 当前端（`IO/UITypes/UIChatBar.h:238-256` / `UIChatBar.cpp:626-631,658-663,2470,2489`）
- `Message` 结构**有** `has_bg` / `bg_color`（`:249-250`，注释 2026-12-08 GM 发言灰白背景标记）。
- 但仅 `ch == ChatChannel::GM` 时置 `has_bg=true, bg_color=LIGHTGREY`（`:2470/:2489`）。
- 绘制处 `:627-629` / `:658-660` 画 `ColorBox(566, LOG_LINE_H, LIGHTGREY, 1.0f)` —— **只有 GM 一种灰白背景**。

### 差异结论
- 083 的背景块是按 **lType 7 种 + 颜色表 + 名字分段** 的多形态展示；当前端只有 **GM 一种灰白背景**，喇叭/系统/家族等 lType 背景块缺失。
- ⚠️ 注意：083 的 lType 是 `CUIStatusBar::ChatLogAdd` 的第 3 参数；当前端 `SERVER_MESSAGE` handler（`MessagingHandlers.cpp:384-557`）调用 `show_message()` 时**没有传 lType 等价物**，只有 `MessageType`/`ChatChannel`。要 1:1 补齐需给 `Message` 增加 lType/背景色字段并在 handler 按 SERVERMESSAGE 的各 type 映射——这是**独立的中等改动**，不在本次登录通知修复范围。

---

## 2. 喇叭 —— ✅ 083 一手确认，当前端**语义大体对齐但音效/图标缺失**

### 083 一手证据（`tools/_v83_out/OnBroadcastMsg.c`）
- **type2**（`:309-368`）：`CHATLOG_ADD(nType: 0xDu)` = lType 13（`0xD`）；`:362` `CHATLOG_ADD(nType: 8)`。即普通喇叭进聊天历史背景块分支之前置 lType13 —— docs 说"case2→lType13 背景块分支"**坐实**。
- **type3/8/9/0x0A**（`:369-470`）：共用一支，`:436-449` 按职业/频道选 `SP_14_BOWMAN` / `SP_15_THIEF` / `v49=((v143==-1)+18)`，`:462-469` `CUIStatusBar::ChatLogAdd(lType: v49, ...)` 带职业色进历史。
- **type 3 无独立 FloatNotice/弹窗**：`OnBroadcastMsg` **全文无 FloatNotice / CreateFloatNotice / play_game_sound 调用**（grep 0 命中）—— 收包侧只有聊天历史，没有右上角浮窗、没有音效。
- **头像喇叭独立 UI**：`CUIAvatarMegaphone::OnCreate@0x7f1196`（`:28-29` 取 `SP_3974_UI_UIWINDOWIMG_AVATARMEGAPHONE` 贴图建窗）；**OnCreate 内无音效调用**。
- **发端音效**（docs 转述 `_SendConsumeCashItemUseRequest@0x5ec4b7` 的 `play_game_sound(SP2305)`）：本轮未在收包/UI 侧找到；属**发包方**点击使用道具时的音，不在 `OnBroadcastMsg`。`xrefs_to CFloatNotice::CreateFloatNotice` → 仅 `CUIStatusBar::FloatNotice`/`SetProblem`；`xrefs_to CUIStatusBar::FloatNotice` → 仅 `CField::BlowWeather`（天气）与 `CWvsContext::OnEnterField`（进图），**与广播/喇叭无关**。

### 当前端（`Net/Handlers/MessagingHandlers.cpp:384-557`）
- type2 → `ChatChannel::MEGAPHONE` + `push_fn()`（FloatNotice）；type3/8/0x0A → `push_mega_line()`（MEGAPHONE 色 + FloatNotice + `[Ch.N]`）；头像喇叭 → `UIAvatarMegaphone`（10s 独立窗）。
- 差异：当前端**多加了 FloatNotice 右上角浮窗**（083 收包侧没有，083 的 FloatNotice 只用于天气/进图）；**没有音效**；**没有逐行背景块/职业色块**（见 §1）；道具喇叭图标未展示（`MessagingHandlers.cpp:413-417` 仅 drain）。

### 差异结论
当前端喇叭"聊天色 + 浮窗"是**本端演化**，非 083 原生 1:1。若严格按 083，收包侧应去掉喇叭的 FloatNotice、只进聊天历史并补 lType 背景块——但这是观感取舍，需你拍板（见末尾建议）。

---

## 3. 横幅（全服滚动广播）—— ✅ 083 一手确认，当前端**机制对齐、素材简化**

### 083 一手证据
- `OnBroadcastMsg case4`（`:608-626`）：`v144 && a2 && *a2 != 0` 时 `TSingleton<CSlideNotice>::CreateInstance()` → `CSlideNotice::SetMsg(v113)`；空串时 `CWnd::Destroy(dword_BF0DF4)` 关闭。即"有字滚动、空字关窗"——当前端 `set_scrollnotice("")` 停滚动语义一致。
- `CSlideNotice::SetMsg@0x7e16fe`（`tools/_v83_out/SlideNotice_SetMsg.c`）：`:183` 取 `SP_956_CANVAS` 作底图 canvas，`:203-214` `IWzCanvas::Stretch` 类调用（a3=23 高度），`:240-247` `DrawTextA(nTop:5)` 文字绘在底图上。**无音效、无特效帧调用**。

### 当前端（`IO/Components/ScrollingNotice.cpp:22-76`）
- 用 `ColorBox(800,23,BLACK,0.535f)` 黑底 + `Text(A12M,YELLOW)`，`:64` 每帧 `xpos -= 0.5` 左滚，`:73-74` 文字滚出后 `active=false`（有"Welcome to Scania 永久黑条"修复注释 `:68-72`）。
- 机制（滚动、23px 高、空串停）与 083 一致；差异是 083 用 `SP_956_CANVAS` 贴图画底，当前端用纯色 ColorBox —— **素材简化，非逻辑缺失**。

### 差异结论
横幅主链**贯通、无逻辑差异**；仅底图素材从 canvas 简化为黑块，属观感差异。083 横幅**无音效/特效**。

---

## 4. 综合裁定（对 PROPOSED-DIFF 的修正）

| 项 | 083 一手结论 | 对修复的影响 |
|---|---|---|
| GM 登录挂 QuestAlarm | 083 `SCRIPT_PROGRESS_MESSAGE(122)` 是任务进度专用；GM 登录通知非 083 原生行为 | **修改 1 保留**：`earnTitleMessage()` → GM-only 聊天行，正确 |
| 全体登录通告 type3→type6 | 083 type3=超级喇叭（`OnBroadcastMsg` case3/8/9/0x0A 职业色历史行） | **修改 2 保留**：登录通告本就不该伪装成喇叭，改 type6 系统字合理 |
| 收包侧播音效（修改 3） | 083 `OnBroadcastMsg` / FloatNotice / AvatarMegaphone 收包侧**均无音效**；音效只在发端点击道具（`play_game_sound(SP2305)`，docs 转述未直读） | 🔴 **建议撤销修改 3**：给收包加 DLGNOTICE 会偏离 083 原生；若要有音效，应另做"发端点击喇叭"音效并先直读 `0x5ec4b7` 取 SP 锚点 |
| 聊天背景块 / 喇叭职业色块 | 083 有 lType 7 形态 + 颜色表 + 名字分段；当前端只有 GM 灰白一种 | 独立中等改动，需新增 lType 字段与 handler 映射；**不在本次登录通知修复范围**，建议另立任务 |

## 5. 建议最终落地范围（待你拍板）
1. **落地修改 1 + 修改 2**（登录通知两处，已 083 校验无误）。
2. **撤销修改 3**（收包音效）——083 收包侧无音效，避免画蛇添足。
3. 聊天历史背景块 / 喇叭职业色块、发端音效 —— 另立任务，先直读 `0x5ec4b7` 与补 lType 字段后再做，不混入本次。

> 本文件只读取证 + 提案，未改源码、未编译、未部署、真机未验。
