# 学院 / 宠物 / 坐骑 / NPC 四域逻辑全量检查（2026-11-26）

> 用户指令：「学院、宠物、坐骑、npc 的所有逻辑也检查一下」「总之就是补齐五窗中的所有逻辑」的延续。
> 口径：**以当前代码为准**（多份 docs 旧结论已被后续提交修复，逐条代码复核后才定性），区分「可客户端闭环」「需 IMG/IDA 新证据」「需服务端/真机」。

## 0. 四域源码与服务端对应

| 域 | 客户端核心 | 服务端核心（s9） |
|---|---|---|
| 学院=Family | `FamilyModel`/`UIFamily`/`UIFamilyTree`/`FamilyPackets`/`WaveAShellHandlers` | `FamilyService`/`OpenFamily*`/`FamilyAdd`/`FamilyUse`/`FamilySeparate` handlers |
| 宠物 | `Pet`/`PetLook`/`PetPackets`/`MapObjectHandlers`/`UIChatBar` 命令 | `Pet.java`/`SpawnPet`/`PetFood`/`PetChat`/`PetCommand`/`PetLoot`/`PetAutoPot`/`PetExcludeItems` handlers |
| 坐骑 | `TamingMobLook`/`Player` MONSTER_RIDING/`UseMountFoodPacket` | `Mount.java`/`UseMountFoodHandler`/`MountTirednessTask` |
| NPC | `Npc`/`MapNpcs`/`UINpcTalk`/`UIShop`/`NpcInteractionHandlers`/`NpcInteractionPackets` | `NPCTalk`/`NPCShop`/`NPCMoreTalk`/`NPCAnimation`/`ClickGuide` handlers + `NPCScriptManager` |

## 1. 复核结论：旧文档已被代码修复的项（NO-FIX，勿重复改）

| 旧文档缺口 | 当前代码实际 | 证据 |
|---|---|---|
| 宠物 uniqueId 强转 int 丢高 32 位 | 已用 `recv.read_long()` 读 int64（但传入 `add_pet` 仍 int32 形参——见 §3 需证据项） | `MapObjectHandlers.cpp:503` |
| `PET_EXCLUDE_ITEMS(172)` handler 空实现 | 已落 `UICharInfo::store_excluded_items(cid, items)` | `MapObjectHandlers.cpp:1820` |
| 坐骑 `SetTamingMobInfoHandler` 只 LOG | 已落地 levelup 提示 + CharInfo 刷新 | `WaveAShellHandlers.cpp:2470-2510` |
| 宠物命令缺本地 PetData interact 表 | 当前走「聊天文本→序号」直接发包，s9 `PetCommandHandler` 权威判定并广播动作 | `UIChatBar.cpp:64/106`、`MapObjectHandlers.cpp:1258` |
| 服务端 `FamilySetPrivilege` 位掩码错 | 已按 s9 familyBuff 真身（type/buffnr/time）重解析并消费 | `WaveAShellHandlers.cpp:2986-3015` |

## 2. 本轮实际补齐

| 缺口 | 修复 | 文件:行 |
|---|---|---|
| NPC 商店快捷键 `B`（购买）/`S`（出售）两个分支**全空** | 复用原生 `BuyState::buy()` / `SellState::sell(false)`（自带 selection/lastslot 守卫 + 数量输入/二次确认） | `UIShop.cpp:435-447` |

## 3. 需证据 / 服务端 / 真机（显式预留，不盲目补）

### 学院（Family）
- `UIFamilyTree` BtLeft/BtRight 分页 `const int pages=1` 恒不执行 —— s9 无 page 字段，`page_index` 仅本地重绘；需 >11 成员分页协议证据。
- `FamilySetPrivilegeHandler` 的 buffnr/a1/a2/time 仅 LOG —— 原生此包驱动 buff 生效（家族 bonding 类）；需 buff icon/特效 IMG 或 IDA 证据。
- 家族树铭牌颜色精确 ARGB（`get_basic_font` fType 6/0 仅枚举）—— 需 WZ 字体 UOL 解析。
- 家族树真机点验（登录同学/断绝/召唤发包）—— 前序卡客户端无窗口退出，环境问题。

### 宠物
- `SpawnPetHandler` 的 nameTag/balloon 位丢弃、`PetChatHandler` 的 balloon/act 丢弃 —— 原生宠物名牌/专用气泡落地需 IMG act 证据与专用 UI 资源。
- `add_pet` uniqueid 形参仍 int32（s9 实际 pid 高位是否超 2^31 未经真机证实）。
- PetLook 构造第 6 个无名 int32 形参丢弃 —— 需 IDA 确认语义。
- 宠物套装特效 / 完整 CActionMan（本端 `CActionMan/LoadPetAction` 0 命中）。
- 召唤兽/龙状态机简化（die1/filpL/R 不接、SUMMON_SKILL newStance 丢弃）。
- Beholder aura 充能仅 GM 命令，未自动发。

### 坐骑
- `TamingMobLook` 占位（注释「缺帧则空画/显式预留完整 CActionMan」）—— 需 TamingMob `<id>.img` 帧/锚点证据 + 真机对拍。
- `SetTamingMobInfoHandler` 的 level/exp/tired 读后丢弃 —— 需坐骑等级/疲劳 UI 落点（无现成设计）。
- 原生骑宠/孵化校验文案 SP_3818/873/874/4378、Evan SP_5454 未接。
- BtRide 骑宠技能按钮仅代码引用/节点尺寸，未像素级校准；`UICharInfo.cpp` 注释「坐骑外观未暴露：Ride 保持禁用」。

### NPC
- 头顶任务标记：当前仅 inprogress(kind=2)/available(kind=1) 两态；**可交态未落地**，且 `QuestIcon/0·1·2` 编号与 MinMS 差 1 —— 需 IMG/真机确认语义 + `end_by_npc`/`meets_complete_requirements` 移植。
- `TalkToNpc` 短包 vs Angel 083 带 x/y —— s9 `length==6` 契约，结构性分叉按 s9 保持。
- 勋章任务窗 CUIMedalQuestInfo / Quest 自动接完成态机 —— 数据/协议依赖，排期项。
- 完整 CVecCtrlNpc 多节插值（当前只吃头坐标）—— P3。
- MapleTV 贴图 + NPC 效果 SP_4419/4420、DCMark —— IMG 门禁。
- `MapNpcs::send_cursor` TODO「先找对话」—— 现有点击已能开对话，属优先级优化。
- 服务端 `NPCTalkHandler` "not coded" + `enableActions()` 是无脚本无商店 NPC 的正确降级，非缺口。

## 4. 第二轮深入排查（用户"全部都需要深入排查并解决"）

### 4.1 已修复：NPC 头顶任务标记三态编号错位（提交 a76eaf7a）
- **根因**：运行时 dump `UIWindow.img/QuestIcon/0·1·2` **均为动画帧**（0=8帧/1=4帧/2=8帧，3–9 为静态标签）；原 `Npc.cpp` 用 `quest_mark_kind=0` 表示"无标记"（`if(kind>0)` 才画），导致合法的可接帧 0 被跳过，可接错用 1、进行中错用 2、可交态完全缺失。
- **修复**：
  - `Npc.h` 增 `quest_mark_active` 独立标志，`kind=0` 现为合法"可接"帧；三态映射 0=可接/1=进行中/2=可交。
  - `QuestData` 新增 `Check.img/<id>/1/mob/<mobid>/count` 配额解析 + `meets_completion(progress)`：progress 按 s9 `QuestStatus.getProgressData()` 每相关 mob 3 位零填充拼接（权威依据 `MobRequirement.java:57/71`）。
  - `Npc.cpp` 判定优先级：可交（已接+本NPC发布+配额达标）> 进行中 > 可接。
- **局限**：物品收集类完成条件（ItemRequirement 需查 Inventory）未纳入 `meets_completion`，纯物品任务的可交标记会晚一拍（真机点 NPC 时才由服务端判定）；已在代码注释标注。

### 4.2 取证瓶颈（为何剩余项不能盲目"修"）
按你的 R1–R6 红线，涉及 img/原生的改动必须有运行时证据。本轮实测：
- orange-wz（128B GMS key）对 `E:\MXD\BeiDou-Client-xy\Data\**\*.img` **内部节点仍报 Index 越界**（私服改版 img 已知 bug），无法导出 QuestIcon/TamingMob/Pet 等 PNG 判读。
- `tools/nx_inspect.py` 只吃 `.nx` 不吃 `.img`，对部署 `UIWindow.img` 直接崩。
- Angel IDA（13339）`search_text` 大范围模式 60s 超时；`QuestIcon` 路径字符串未命中原生（原生走 `CQuestMan::GetPartyQuestIconPath` 动态拼路径），无法静态拿到 kind 语义表。
- 结论：**非代码层的视觉/动画/资源项**（宠物名牌气泡 act、坐骑 TamingMobLook 帧锚点、家族 buff icon、MapleTV 贴图）必须真机或可解析的 img PNG 才能安全落地，盲改会引入渲染 bug。这些项保持预留，等可用的 im.g PNG 来源或真机截图。

### 4.3 逐域剩余项最终定性
| 域 | 剩余项 | 定性 |
|---|---|---|
| NPC | 可交态标记 | ✅ 本轮已修（mob 配额；物品类留一拍） |
| NPC | 勋章任务窗 / 多节插值 / MapleTV 贴图 / NPC脚本更多 | 需服务端数据或 img PNG，预留 |
| 宠物 | 名牌(nameTag)/气泡(balloon) act | 需 img act PNG + 专用 UI，预留 |
| 宠物 | uniqueId int64 形参链 | s9 pid 高位是否超 2^31 未真机证实，预留 |
| 宠物 | 套装特效/召唤兽龙状态机/Beholder aura | 需 IDA 完整 CActionMan，预留 |
| 坐骑 | TamingMobLook 帧锚点 | 需 TamingMob img PNG，预留 |
| 坐骑 | 等级/疲劳 UI + BtRide | 无现成 UI 落点设计，预留 |
| 学院 | 家族树分页/buff视觉/铭牌ARGB | 需 >11 成员协议 + buff icon + WZ字体UOL，预留 |

## 5. 验证与提交

- `tools/build_smoke.bat` EXITCODE=0、GATE OK、`UIShop.cpp`/`QuestData.cpp`/`Npc.cpp` 均实际编译、无 error；部署 exe 刷新。
- 真机点验由用户自行完成（四域多含环境/数据依赖）。
