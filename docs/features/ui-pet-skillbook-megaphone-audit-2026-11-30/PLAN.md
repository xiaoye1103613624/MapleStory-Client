# 喇叭 / 技能手册图标 / 宠物（背包·情报·数值·对话）— 全链路审计与一次性 Plan（2026-11-30）

> 状态（2026-11-30 16:00）：**用户拍板"都修复"+追加全仓弹窗排查+三点纠正（宠物对话无前缀/三宠物tab/083聊天室错乱），已一次性实现 + 编译 + 部署，真机待验。**
> 部署 SHA `9be898ec4af61e257c3fb770274d1a25`（核对一致）；备份 `MapleStory.exe.bak-before-pettab-chat-20261130`。
> 注：部署前 live exe 曾为 `3dbb482c`（并行会话/登录器覆盖），本轮已部署含全部改动的 `9be898ec`。
> 触发：用户报 ① 喇叭输入框错位/按钮位置不对/内容要居中 ② 技能手册掉落图标 vs 背包书本图标 ③ 宠物背包无图标无描述 ④ 宠物对话是否支持 ⑤ 个人情报宠物 UI ⑥ 追加：宠物等级/亲密度/饥饿度/死亡。
> 证据口径：4 个子代理 + lead 只读；源码行号级 + orange-wz MCP（128B key）+ 服务端源码。**参考端截图（XiaoYe_2026-11-30）视觉读取因 vision 限流失败，仅作用户描述的对照，不作本端验收证据。**

---

## 0. 六条链路结论速览

| # | 问题 | 根因 | 定性 |
|---|---|---|---|
| 1 | 喇叭输入框错位/按钮/居中 | UIMegaphoneBasic 无 Textfield（open_softkey 空），依赖外部 UISoftKey，其 textfield LEFT 且 y 越过底板；ArtMegaphone BtEx 右溢出 30px | 真 bug（布局/控件缺失） |
| 2 | 技能手册背包显示书本图标 | 掉落用 `get_icon(true)`=iconRaw，背包 `get_icon(false)`=icon；技能书 228/229 段恒取通用书本 icon（WZ 字节哈希实证） | 真 bug（字段差异） |
| 3 | 宠物背包无图标/描述 | 源码 `ItemData.cpp:64-81` 已修复；**live SHA 已核对含该修复**，部署层推断证伪 | 需真机重判（见 §2） |
| 4 | 宠物对话 | 收包/气泡完整，但**玩家无主动输入入口**（PetChatPacket 无调用、SoftKey 'T' 空壳） | 功能未闭环 |
| 5 | 个人情报宠物 UI | 文字层有（名字/Lv/亲密/饱食），**头像图标未绘制**（draw_pet_panel 无 get_icon） | 真 bug（绘制缺失） |
| 6 | 宠物等级/亲密/饥饿/死亡 | 三个空分支：等级 effect==4 只 skip、set_hungry 无调用、remove_pet hunger 空；服务端侧逻辑完整 | 表现层未接线 |

---

## 1. 喇叭系统（真 bug）

### 双击链路（UIItemInventory.cpp:858 doubleclick）
- CASH 分支 :1007 → prefix=item_id/10000 (:1010) → **:1140 prefix==507 喇叭** → sub=(id/1000)%10 (:1141)：
  - sub==6 → UIItemMegaphone (:1143)；sub==3/7 → UIArtMegaphone (:1145)；else → UIMegaphoneBasic (:1148)；539 → UIAvatarMegaphone (:1151)。
- **纠错**：`USE_NX` 有定义（MapleStory.h:45），四个壳都编译运行，不是死壳。

### 原生基准（orange-wz + 同源 UIWindow.img.xml，origin 全 (0,0)）
- Megaphone.backgrnd 266×156；ItemMegaphone 240×218；ArtMegaphone 435×182；AvatarMegaphone 196×225
- BtEx/BtPreView 60×18 / 59×18；BtOk/BtCancel 47×18

### 当前端错位证据（确定性几何）
- **按钮溢出**：UIMegaphone.cpp:50 `BtEx=Point(dimension.x()-30,8)`，dimension=435 → x=405 + 宽60 = 右缘465 > 435，**溢出30px**。
- **按钮不居中**：:91-92 BtOk=(30,189)/BtCancel=(100,189)，47×18 两钮占 x∈[30,147] 于 196 宽背景，左30右49，gap=23（非4/8网格）。
- **输入框缺失**：UIMegaphoneBasic（UIMiscShells.cpp:2872-2916）无 Textfield 成员，open_softkey() 空（:2897-2900）；唯一输入窗 UISoftKey.cpp:117 textfield `Alignment::LEFT`、rect y=130 越过 frame 底边127（:80）。

### Layout QA（FAIL 项）
| ID | 控件 | 实测 | 判定 |
|---|---|---|---|
| L1 | BtEx | 右缘465>435 | FAIL |
| L2 | UISoftKey textfield | y=130>127 | FAIL |
| L3 | BtOk/BtCancel | gap=23 非网格 | FAIL |
| L4 | BtOk/BtCancel | 左30右49 不居中 | FAIL |
| L5 | 输入文本 | LEFT 未居中 | FAIL |

---

## 2. 技能手册图标（真 bug — 字段差异，非 itemid）

- 掉落：`MapDrops.cpp:91-94` `itemdata.get_icon(true)` → `src["iconRaw"]`（各技能专属图）
- 背包：`UIItemInventory.cpp:619` `get_icon(item_id/10000==238)` → 技能书 228/229 段恒 false → `src["icon"]`（通用书本）
- 服务端全程同一 itemid（MapleMap.java:696 / PacketCreator.java:2198 / Character.java:5483 / SkillBookHandler.java:61），排除"不同 id"假设。
- **WZ 字节实证**：`02290000/info/icon` 与 `02290096/info/icon` PNG SHA 完全相同（efd7646c…，通用书本）；同 id 的 iconRaw 哈希不同（专属图）。
- **同类隐患**：`/10000==238` 判断散落 20+ 处（UIItemInventory/ItemTooltip/UICharInfo:968/UIEquipInventory:485/UIColorPrism…），是温床。

---

## 3. 宠物背包图标 —— 需真机重判（部署层推断已证伪）

- 源码：`ItemData.cpp:64-81` case5（2026-11-29 修复）宠物走 `Item/Pet/<7位id>.img/info` + `String/Pet.img/<id>`；注释 :65-67 原文写明旧 bug「商店里宠物无图标/无名字/无说明」。
- orange-wz：live `Data/Item/Pet/5000000.img` info 有 icon/iconRaw/iconD/cash/life/hungry 节点；String/Pet.img/5000000 name/desc 非空。
- **lead 核对**：live SHA `8b1cc08e` == 当前 build（含 961aab85 之前修复），**不是旧 exe** → 子代理"部署层"推断证伪。
- **待真机判**：需用户实机 CASH tab 看宠物格 —— 若仍无图标，真因可能是 ① id 段 >5000102 被 ItemParser 当 add_item（ItemParser.cpp:224-244）② icon 节点 ARGB4444 解析 ③ 具体某个宠物 id 缺节点。**本轮无法从源码定性，不猜。**

---

## 4. 宠物对话（功能未闭环 — 单向）

- 收包/表现**完整且接线**：PacketSwitch.cpp:689/242、MapObjectHandlers.cpp:1226-1249 `pet_speak` → PetLook.cpp:253-256 气泡 → draw。
- 发包类**有定义无调用**：PetPackets.h:71-85 PetChatPacket（OutPacket.h:207 PET_CHAT=168）。
- **无玩家主动入口**：UIChatBar.cpp 只发 PetCommandPacket；UIMiscShells.cpp:6444-6446 SoftKey 'T' 分支空壳。
- 服务端**完整**：PacketProcessor.java:251、PetChatHandler.java:33-55、RecvOpcode 0xA8 / SendOpcode 0xAB、PacketCreator.java:5075-5084。opcode 收发对齐无问题。

---

## 5. 个人情报宠物 UI（绘制缺失）

- 数据模型完整：UICharInfo.h:35-43 Pet（itemid/name/level/tameness/fullness/equip），PlayerInteractionHandlers.cpp:52-67 逐字段解析 → update_full。
- 文字层有：UICharInfo.cpp:920-937（名字 + `"Lv.{level}  {tameness}  {fullness}"` 拼接）、:1022-1039 draw_pet_panel。
- **核心缺口**：draw_pet_panel :1022-1039 **无 get_icon/头像绘制**；对照坐骑面板 :1047-1055 有 `mid.get_icon(false)`+draw。头域 x≈5..100 区域空白。
- 等级/亲密/饱食挤在单行，未分列对齐到烘焙标签。

---

## 6. 宠物等级/亲密度/饥饿度/死亡（表现层三个空分支）

服务端侧全部完整（PacketCreator.java:673-675/3152-3154 下发；Pet.java:48-50/176-228 升级/喂食/衰减；Character.java:9394-9407 饥饿回巢 unEquipPet；PetFullnessTask/World.java 定时衰减）。

客户端缺口：
- **等级**：MapObjectHandlers.cpp:568-574 effect==4（showPetLevelUp）只 `skip_byte`×2，未更新等级/播特效。等级显示靠背包快照（UIMiscShells.cpp:2049）与 forceUpdateItem 重发，需核实重解析链覆盖。
- **亲密度**：解析完整（ItemParser.cpp:58、PlayerInteractionHandlers.cpp:61）；交易场景 TradeHandlers.cpp:72-77 skip(35) 丢弃（既有取舍）。
- **饥饿度**：PetLook 已加载 hungry 动画 + set_hungry 接口（PetLook.cpp:54-58/238-245），但**全仓无 set_hungry 调用点** → fullness 变化不驱动动画；Char.cpp:466-469 remove_pet hunger 分支 `// TODO: Empty`。
- **死亡**：宠物**无真正死亡概念**（服务端无 HP/dead，仅饥饿耗尽回巢）；用户可能指的 MapObjectHandlers.cpp:1453 removeSummon anim=4 是**召唤兽**死亡，与宠物两条链。

---

## 7. 一次性任务分解（T1–T7，待确认范围后实现）

- **T1 喇叭**：UIMegaphoneBasic/UIItemMegaphone 补 Textfield（居中）+ 按钮坐标基于 dimension/原生 origin 计算（BtEx x=dimension.x()-60、BtOk/BtCancel 中心对称 gap4）+ UISoftKey textfield LEFT→CENTER、y 收回底板内。按 Layout Contract 过 L1-L5 全 PASS。
- **T2 技能手册图标**：背包/ tooltip 对 228/229 段改 `get_icon(true)`；**同时**在 ItemData 层加统一 `get_display_icon(id)` 决策，替换散落的 `/10000==238` 判断（消除同类隐患）。改前 orange-wz 核对 iconRaw origin/尺寸，回归 32×32 格落位。
- **T3 宠物背包图标**：先真机确认现象（live 已含修复）；若仍缺，按 id 段/节点/解析逐项定位再修——**本轮不盲改**。
- **T4 宠物对话**：UIChatBar 增宠物说话入口（如 `/宠物说话` 或 SoftKey 'T'），调 `PetChatPacket(uid,act,text).dispatch()`；pet_speak 处理不丢 act。
- **T5 个人情报宠物**：draw_pet_panel 补头像（ItemData::get(p.itemid).get_icon(false) 画到 x≈5..100）+ level/tameness/fullness 拆列对齐。
- **T6 宠物数值**：effect==4 分支接线（升级特效/等级刷新）+ set_hungry 接线（fullness→hungry 动画）+ remove_pet hunger 分支补回巢表现。死亡语义按"饥饿回巢"实现，不发明 HP 死亡。
- **T7 验证/产物**：编译 0 error；真机逐项点测（喇叭壳/技能书/宠物背包/对话/情报/升级/饥饿回巢）；核对 live SHA；产物归档 + 最终文档；单功能原子提交。

## 8. 涉及文件预估
- IO/UITypes/UIMegaphone.cpp/.h、UIMiscShells.cpp/.h（含 UISoftKey）、UIItemInventory.cpp、ItemTooltip.cpp、UICharInfo.cpp/.h
- Data/ItemData.cpp/.h
- Character/Look/PetLook.cpp/.h、Char.cpp、Character/Inventory/Pet.*
- Net/Handlers/MapObjectHandlers.cpp、UIChatBar.cpp、Net/Packets/PetPackets.h

## 9. 待用户确认（决策点）
1. **范围**：T1–T7 全做，还是只做明确的真 bug（T1/T2/T4/T5/T6）+ T3 先真机确认？
2. **宠物对话入口**：SoftKey 'T' 补全 vs 聊天栏 `/宠物说话` 命令（推荐后者，符合原生）？
3. **宠物"死亡"语义**：确认按"饥饿耗尽回巢"实现（服务端无 HP 死亡）——是否接受？
4. **技能图标统一决策**：是否在 ItemData 层加 get_display_icon 一次性替换散落判断（推荐，动 20+ 处但消除隐患）？
5. **截图**：参考端截图视觉读取失败（vision 限流），个人情报对照仅依用户描述——是否需要用户重发或稍后重试视觉读取？

> 确认前不动码。所有根因为源码/WZ/服务端证据，T3 需真机，全部功能真机未验。

---

## 10. 实施记录（2026-11-30 15:30，已编译部署）

用户拍板"都修复" + 追加"全仓同类弹窗排查"。按 Plan §9 推荐默认执行（聊天栏 `!文本` 宠物说话、饥饿回巢语义、ItemData 层统一图标决策、T3 真机确认策略）。

### 已改（逐条）
- **T2 技能书图标**：`Data/ItemData.h/.cpp` 新增静态 `get_display_icon(id)`（228/229/238 段取 iconRaw，其余 icon）；全仓 17 处 `get_icon(x/10000==238)` 全部替换为 `get_display_icon`（残留 0），消除散落判断隐患。改前 orange-wz 字节哈希实证 icon/iconRaw 是不同 PNG。
- **T5 个人情报宠物**：`UICharInfo.cpp:1022+` draw_pet_panel 补宠物头像绘制（ItemData::get(p.itemid).get_icon(false) 画到左侧框 x≈40, y=205+i*35，仿坐骑面板）。
- **T6 宠物数值**：
  - 等级：`MapObjectHandlers.cpp:573+` effect==4 从"只 skip"改为读 petindex + 播 `CharEffect::LEVELUP` 光效（Effect.img/LevelUp 存在）；等级数值仍由服务端 forceUpdateItem→add_pet 重建快照刷新。
  - 饥饿：`Char::add_pet` 新增 fullness 参数 → `PetLook::set_hungry(fullness<=30)`；`MapObjectHandlers` 从玩家背包 `find_pet_by_unique_id` 取 fullness 传入。`remove_pet` hunger 分支改写为明确语义（饥饿回巢=移除+低饱食已切 hungry 动画，宠物无 HP 死亡）。
  - 亲密度：链路本就完整，未改（交易 skip 属既有取舍）。
- **T4 宠物对话**：`UIChatBar.cpp` 新增 `try_pet_chat`（`!文本` → `PetChatPacket(uid,0,text).dispatch()`），在发送入口优先于 try_pet_command 调用。服务端 PetChatHandler 完整，链路闭合。
- **T1 喇叭 + 全仓弹窗**：
  - 病根 `UISoftKey.cpp:115` 输入条 y=130/h=18（底148>frame127，溢出21px）+ LEFT → 改为 y=100、宽200于315内居中、Alignment::CENTER + `set_text_shift(w/2,0)` + `center_text_vertically(18)`（范本 UIItemInventory.cpp:413-423）。
  - 两个空 `open_softkey()`（UIMegaphoneBasic/UIItemMegaphone，UIMiscShells.cpp）接上真实 `UISoftKey` emplace + `UseMegaphonePacket`/`UseItemMegaphonePacket` 发包回调。
  - `UIMegaphone.cpp:50` BtEx x 由 `dim.x()-30` 改 `-60`（宽60，不再右溢出30px）；`:91-92` BtOk/BtCancel 按背景宽居中对称（gap4）。
  - `UISpeedQuiz`/`UIInitialQuiz` 输入框 LEFT→CENTER + text_shift(edit_w/2,11)。
  - **未改（原生习惯，需产品确认）**：UIChatBar/UIMessenger/UIBagWindow/UIMapSearchPanel/UILogin 的 LEFT 属原生左对齐习惯，子代理标注"需产品确认"，不擅改；UIMemberShop name_field 有真机精调 shift(1,-3)，不动。

### 全仓弹窗排查结论（子代理 popup-input-audit）
- **确认 FAIL**：UISoftKey（病根，拖累 60+ 壳）、两个喇叭壳空 open_softkey、SpeedQuiz/InitialQuiz 未居中——均已修。
- **疑似（真机确认）**：UIAvatar/ArtMegaphone 按钮 gap/边缘、UIPersonalShop/UIMemberShop 按钮 y 硬编码——按钮类已按几何修，其余真机看。
- 原生基准缺口：子代理未挂 orange-wz 工具，回退源码 IMG 尺寸注释 + IDA 锚点（megaphone-ui 子代理用 orange-wz+XML 拿到了 4 个壳的精确尺寸，已用于坐标计算）。

### 编译/部署
- 0 error，SHA `eea2942c014326b4dd932735167d3181`（15:30 核对一致），备份 `MapleStory.exe.bak-before-uipet-20261130`。
- 工作树含并行会话 fifth-sixth-job 改动（Job.h/SkillBook.*，未碰），一并编进 exe；这些由对应会话提交。

### 真机复验（待用户，未验不声称修复）
1. 双击 5071/5076/5073 喇叭：弹出真正可输入框、内容居中、按钮在底板内不溢出、确认后喇叭消息发出。
2. 背包技能手册图标=掉落专属图（非通用书本）；tooltip 同步。
3. 个人情报宠物页：头像显示、名字/Lv/亲密/饱食可见。
4. 聊天栏输入 `!你好`：宠物冒气泡说话。
5. 宠物升级：播升级光效；饱食低：宠物待机变饿动画；饿回巢：宠物消失。
6. **T3**：CASH 页宠物格图标/名字/描述（live 已含 2026-11-29 修复，本轮核对 SHA 证伪"旧 exe"推断）——若仍缺，真机截图再判。
7. 其他壳输入窗（quiz/个人店）内容居中。

---

## 11. 用户三点纠正/新报（2026-11-30 16:00，已实现）

### 纠正1：宠物对话不加符号（原生是专用输入窗直接输入）
- **撤销**上一版 `UIChatBar` 的 `!文本` 前缀方案（try_pet_chat 函数 + 调用点全删，仅保留 include）。自我批判：加前缀是发明客户端能力，违反"不发明"红线。
- **正解**：补全 `UIUtilDlgExPet::send_key` 的 SoftKey 'T' 分支（UIMiscShells.cpp:6477+）——弹 UISoftKey，确认后对首只已召唤宠物直接 `PetChatPacket(uid,0,text).dispatch()`（无前缀）。原生是专用输入窗直接输内容。

### 纠正2：个人情报宠物支持三个 tab 切换（一次显示一只）
- 原生有 `UserInfo/BtPet1/2/3`（30×27 origin15,13，右上角标1/2/3；orange-wz live + WZ 明文双证），MinMS UIUserInfo 是"单套 label + pet_index"教科书范式。
- 实现：`UICharInfo.h` 加 `BtPetTab1/2/3` 枚举（追加末尾保留旧值）+ `pet_tab_index`；构造期按 `(183+34i,192)` 创建按钮；`draw` 显式循环绘制（避开 draw 循环只到 BtArrayGet 的边界坑，仅 PET 子窗展开时画）；`button_pressed` 切索引；`draw_pet_panel` 改为只画 `pet_tab_index` 一只（信息 y=210 避开 tab 交叠带，头像 x=40）。
- 坑位披露：原生槽位 step=34 非 4/8 网格（原生保真优先，Layout L3 如实标 FAIL）；信息 y 从 205 下移到 210 避交叠。

### 纠正3：083 聊天室 UI 错乱
- 根因（高置信，源码确定）：`UIMessenger.cpp:145-158` 关闭钮退回 `close_btn()` 异宽替代图，却仍套 IDA 为原生 BtClose3 算的 `BT_CLOSE_X=276` → 偏位/压边。
- 修复：用 `Texture(close).get_dimensions().x()` 取实际宽度，`close_x = dimension.x() - close_w - 6`，无论退回哪个资源右缘都不越窗。
- 排除：输入槽坐标（f66069f5 改 9/207 是 Angel 083 IDA 原生同值，正确，未回退）；聊天历史 4 行是白框 y240..301 几何上限（存8画4，非错乱，滚动条接线属体验增强非本轮）。
- 子代理纠正：聊天室数据链在 `MessengerHandlers.cpp`（非 MessagingHandlers.cpp），字段无丢失、非错乱源。

### 编译/部署/真机
- 编译 0 error，SHA `9be898ec`（16:00 核对一致），备份 `MapleStory.exe.bak-before-pettab-chat-20261130`。
- 真机复验：① 个人情报宠物页点 BtPet1/2/3 切三只、头像/信息对应 ② 聊天室关闭钮不偏位不压边 ③ 宠物说话走专用窗直接输入发言泡（无符号）。全部真机未验，不宣称修复。
