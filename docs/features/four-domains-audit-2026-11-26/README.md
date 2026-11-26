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

### 4.2 【重大纠正】orange-wz 解析"bug"实为密钥传错
按 R1–R6 红线复核取证工具链，推翻此前"orange-wz 对私服 img 内部节点有 bug"的结论：
- **根因**：之前用 `none` key（`ivBase64=userKeyBase64='AAAAAA=='`，解出仅 3–4 字节）加载部署 img。`WzMutableKey.getTrimmedUserKey()` 硬循环 `i=0..112` 取 `userKey[i]`，4 字节数组在 i=16 越界 → "Index 16 out of bounds for length 4"。**不是解析器 bug，是 key 太短**。
- **正确做法**：传完整 128B GMS key（IV `4D 23 C7 2B` + `WzAESConstant.DEFAULT_KEY`，base64 172 字符）。实测 `wz_probe_questicon2.ps1`：加载 `BeiDou-Client-xy\Data\UI` 后 `get_node_tree_json('UIWindow.img/QuestIcon')` **完全成功**，0/1/2 三态帧、3–9 静态标签全读出，`pngFormat=ARGB8888`，`includePng=true` 可导出 PNG。（`list_children(img)` 仍返回空属工具实现，但 tree/detail 正常。）
- **三个默认密钥真相**（`WzKeyStorage.initialFile`）：1=国际低版本(GMS IV)、2=亚洲低版本(CMS IV)、3=新版本(LATEST IV 全0)，三者**共用同一 128B DEFAULT_KEY**，只 IV 不同。部署 083 img 用完整 GMS key 可解；192/095 客户端 UI.wz（75MB）三默认 key 加载后 children 全空 → 私服自定义 key，DEFAULT_KEY 不匹配。
- **影响**：此前列为"需 img PNG 证据"的预留项现在**可以取证**了（宠物名牌/气泡 act、坐骑 TamingMobLook 帧锚点、家族 buff icon、MapleTV 贴图）。`tools/nx_inspect.py` 仍只吃 .nx 不吃 .img，但 orange-wz 已能导出这些 PNG。下一轮用 `includePng=true` 逐项取证落地。

### 4.2b 本轮 PNG 实证落地（orange-wz 完整 key）
用 `wz_export_nodes.ps1` + 128B GMS key 导出部署 img 的实际 PNG 判读：
- **QuestIcon 三态**（`UIWindow.img/QuestIcon/0·1·2`）导 PNG 肉眼判读：
  - `0` = 白色问号对话气泡 → 可接任务
  - `1` = 粉/肉色对话气泡（4 帧轻微动画）→ 普通对话/进行中
  - `2` = 棕色书本/卷轴气泡 → 任务相关
  - `3..9` = 奖励类型标签（如 `8`=红字"经验值"+剑图标），**非状态标记**。
  - 印证修复方向正确（0 是合法帧，原代码 `kind>0` 判断使其被跳过）；1/2 的精确语义仍需真机点验（PNG 本身不足以区分"进行中"与"可交"）。
- **宠物名牌/气泡**：`NameTag.img` 是通用玩家/勋章名牌（按 itemid 分 w/c/e 九切片 + clr），`PetLook` 已有 `namelabel.draw()`（NAMETAG 底）；`ChatBalloon.img` 已由 `Char::chatballoon` 使用。**真正的缺口是宠物说话画在主人头上** → 本轮落地（提交 a5c4a80a）：`PetLook` 加 `ChatBalloon` + `speak()`，`Char::pet_speak(index,line)` 转发，`PetChatHandler` 按 index 定位宠物画气泡。服务端 `petChat(playerId,index,0,act,text,balloon)` 字段序已核对无误。
- **坐骑外观**：实测 `Data/TamingMob/` **只有 0001–0010.img 且仅含 `info/{speed,jump,fs,swim,fatigue}` 能力参数，无任何 190xxxx 坐骑外观动画帧**。→ `TamingMobLook` 的 stand/walk 动画在这批部署数据里根本无资源可画，"坐骑渲染占位"是**数据缺失**而非代码缺陷，无法靠客户端补齐（除非补入 190xxxx.img 资源）。
- **家族 buff**：`FamilySetPrivilegeHandler` 解析正确（s9 familyBuff 真身），buffnr 是技能 id；客户端 buff 系统按 `Buffstat::Id` 驱动、实际数值由服务端 STAT_CHANGED 下发，此包只负责 UI 图标倒计时 → 家族 buff 图标栏无现成落点，需 UI 设计，不硬造。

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

## 5. 接续续作：CodeBuddy 会话取证翻案（2026-11-26）

> 承接 CodeBuddy 会话 `ce9cf29f9cd94d3da60fd51d85b4c189`（「切换dsh会话权限」）。
> 按用户要求用三端（Angel v83 / 192 / 095）IDA + orange-wz IMG + MinMS + s9 源码取证，
> **推翻本文档 §3/§4 的两项旧结论**。完整证据见 `notes/resume-evidence-2026-11-26.md`。

- **翻案 A — 宠物 uniqueId int64 全链是伪缺口（NO-FIX）**：wire 8B（`read_long()`）与三端原生/s9 `writeLong` 一致；但 s9 `Pet.uniqueid` 是 Java `int`、`CashIdGenerator.generateCashId()` 返回 int，值域恒 <2³¹，MinMS 全链本就 int32_t 强转。§3「add_pet uniqueid 形参仍 int32」不是缺口，已把误导注释改为证伪结论 + 「勿再 widening」。
- **翻案 B — 坐骑外观不是数据缺失，是路径 bug（已修）**：外观真身在 live `Data/Character/TamingMob/01902xxx.img`（2807 个、8 位补零，`01902000.img` 含 walk1=4/stand1=6/tired/jump/rope/fly 完整帧）；旧会话只搜了 `Data/TamingMob/0001-0010.img` 属性桩。修复 `TamingMobLook.cpp:24-52` 改走 `nl::nx::Character["TamingMob"][extend_id(iid,8)+".img"]` 并补帧名兜底。
- **家族 buff（真缺口但显式预留）**：三端原生确有 `CTemporaryStatView` nType=4 图标+倒计时，当前端只 LOG；但 s9 `buffnr` 是特权枚举（2–10）非技能 id，live `BuffIcon.img` 与 17 个客户端均无家族特权图标 —— 不可把枚举当 skillid 传 `add_buff`（想象修复，已回退）。需先补图标资源 + 落 nType=4 通道方可闭环。
- **翻案 C — Ride/疲劳条 UI 也不是缺失，是布局 bug（已修）**：先前「全端 0 命中、需 Photoshop 出图」为误判——资源代理只搜字面 `BtRide`/`Fatigue` 节点，漏了原生实际命名。orange-wz 实读 live `UIWindow.img/UserInfo`：
  - `BtTamingShow`/`BtTamingHide`（47×17，normal+pressed，贴图自带「骑宠▼/▲」）即 Ride 按钮；`UICharInfo.cpp:96` 已加载。
  - `backgrnd5`（275×361）底部已烘焙 种类/等级（x6-53）/经验值/疲劳度（x138-185）四标签。
  - 真 bug：`UICharInfo.cpp` 旧代码把「种类+等级」「经验+疲劳」各拼一行、且都画在 x=110（压在标签/空白分界）。改为四格拆分并按原生列对齐：种类/等级值 x≈56、经验/疲劳值 x≈188（178-185 标签右缘）。原生 PNG 与 4x 放大对照见 `evidence/`。
  - 结论：不需出图；Photoshop MCP 已连通（ping 成功）但本项无需使用。
- **其余**：勋章窗/MapleTV/dcMark live 已有；SP_4419/4420 全端 0 命中；家族 buff 仍是真缺口（见上，需图标资产 + nType=4 通道）。

## 5b. NPC 头顶任务标记「只有灯泡 + 位置过低」修复（2026-11-26 晚）

用户反馈：NPC 头顶现在只有灯泡显示，且灯泡位置很低挡住 NPC。三端+MinMS+live 取证后定位为**两个独立 bug**，均非资源问题：

- **「只有灯泡」根因 A — 交付 NPC 没解析**：当前端 `QuestData.cpp` 只读 `Check/<id>/0/npc`（发布 NPC），而私服多数任务**交付 NPC 不同**（orange-wz 实读 `Check.img/1000`：发布=2101 / 交付 `1/npc`=2100；1001 交付=2101）。已接任务在交付点走不到 `completeable`/`inprogress` 判定，只能落到 `available`→kind0 灯泡。修复：`QuestData` 新增 `end_npc`（`Check/<id>/1/npc`，缺省回退发布 NPC）+ `get_end_npc()`，`Npc.cpp` 用 `at_start=发布NPC`、`at_end=交付NPC` 分别判定；优先级对齐 MinMS `raise`：可交(2)>可接(0)>进行中(1)。
- **「只有灯泡」根因 B — 动画只在首帧**：旧代码取单帧 `QuestIcon/<kind>/0` 且每帧 `new Animation`，永远停在第 0 帧。orange-wz 实读 `QuestIcon/0=8帧/1=4帧/2=8帧`。修复：`Npc` 缓存 3 个 `Animation`（传整段 `QuestIcon/<kind>` 帧列表），`update()` 跨帧推进（MinMS `QuestNpcMarkers::update` 同款）。
- **「位置过低」根因 — 硬编码 -70**：旧代码 `draw(absp + (0,-70))` 固定偏移，不同高度 NPC 的立绘顶端差异大，标记被压在头顶/身上。orange-wz 实读三态帧 `origin=(21,22)`、44×44。修复：按 MinMS `Npc::draw` 用 `absp + (0, -sprite_h - 28)`（`sprite_h = 当前 stance 动画 get_dimensions().y()`），标记浮在立绘正上方。
- 三态语义最终确认（导 PNG 肉眼判读）：`QuestIcon/0`=白灯泡(可接)、`1`=肉色气泡(进行中)、`2`=棕色书本(可交)。
- 证据 PNG 见 `evidence/QuestIcon_0_0.png`、`QuestIcon_1_0.png`、`QuestIcon_2_0.png`。
- 真机点测未做，由用户自验；不声称已实测。

## 5c. 双击 NPC 延迟 / 灯泡无任务 / 普攻打不到怪（2026-11-26 晚）

完整取证见 `notes/npc-dialog-and-attack-2026-11-26.md`，结论摘要：

- **双击 NPC 半天才弹对话（已修）**：`Window.cpp:363` 每次 mousedown 发一包 TalkToNPC，双击两包；s9 `NPCTalkHandler.java:69` 见 `getCM()!=null` 直接 `enableActions()` 取消第一包刚开的对话。修复 `MapNpcs::send_cursor` 加 press 沿 + 对话框/商店占用门闩 + 600ms 去抖（对齐 MinMS `begin_talk`，>= 服务端 500ms 竞态窗）。
- **灯泡有但点击没任务 ≠ 等级 350 太高**：orange-wz 实读 live `Check.img` 样本任务无 lvmin/lvmax；`Player::get_level()` 是 uint16_t，350 无溢出。灯泡是本地 `Check.img` 标记，任务菜单由服务端 NPC 脚本决定；当前端无 MinMS `open_quest_menu` 本地菜单。属服务端脚本域，本次未改，若要本地菜单闭环需另立范围。
- **普攻打不到怪（已修两处兜底）**：① `RegularAttack::apply_stats` 近战 `afterimage.get_range()` 空盒（高 reqLv 武器 `Afterimage/<name>/<lv/10>` 不存在）→ 加 `{-80,80,-60,40}` 兜底；② `Mob::is_in_range` 缺帧空 bounds → 按 MinMS `{-35,35,-70,0}` 兜底。
- 真机点测未做，由用户自验。

## 6. 验证与提交

- `tools/build_smoke.bat` EXITCODE=0、GATE OK、`TamingMobLook.cpp`/`MapObjectHandlers.cpp` 均实际编译、无 error；部署 exe 刷新（SHA 实时变更，不沿用旧声明）。
- 真机点验由用户自行完成（骑乘动画播放 / 家族 buff 图标 / 四域环境数据依赖），**本轮未实测**。
- 原子提交仅含本轮 3 个文件（2 源码 + 1 证据文档 + 本 README）；worktree 既有 186 个改动不纳入。
