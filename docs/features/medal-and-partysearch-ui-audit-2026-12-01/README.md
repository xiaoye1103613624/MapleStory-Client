# 勋章UI / 搜索UI 界面正确性与功能完整性核对（2026-12-01）

只读取证（源码 + orange-wz 资源实测 + MinMS/Angel对照），**真机未点测**。用户截图按当前端证据处理，但搜索UI截图与源码明显不符，已标注来源存疑。

---

## 一、勋章UI（UIMedal）——界面/数据/资源闭环，截图"0+空白"是真空态

### 界面 ✅ 闭环
- 类：`UIMedal.h:31` TYPE=MEDAL；入口 `UIStateGame.cpp:809-818`（分号键 KeyAction MEDAL=28）。
- **5页签与截图逐字一致**：`UIMedal.cpp:75 names[5]={"基本","职业","一般","挑战","活动"}`。
- 标题"勋章"= locale `uimedal.23`(zh-CN.ini:909)；计数"获得过的勋章个数:{}个"=`uimedal.count`(:1155)，与截图"获得过的勋章个数:0"逐字一致。
- 资源：live `UIWindow.img/Title` 真材齐全（backgrnd 260×374、Tab enabled/disabled 0..4、Detail backgrnd3/5=305×373），复用 Title 件符合门禁18。

### 数据 ✅ 闭环（消费者分离需知悉）
- 服务端 `PacketCreator.charInfo():3197-3209` 下发 medalQuests(qid>=29000)——但这份数组由**个人情报窗 UICharInfo**消费(UICharInfo.cpp:1036-1041)。
- 勋章窗自身数据源：`UIMedal.cpp:236-275 build_catalog()` 从 `Quest/QuestInfo.img/<qid>/viewMedalItem` 建目录（live 实测 **81 条**，非断链）+ `QuestLog.is_completed()`(:303,317) 判完成态。
- 分类映射 `UIMedal.cpp:334-338`（职业cat1/一般cat0/挑战cat2/活动cat3）与 MinMS UIMedalQuest.cpp:604-605 一致。
- **截图"0"=该角色无勋章任务完成记录 → 真·空态，不是断链。**

### 交互 ⚠️ P2 缺口
- ✅ 已实现：页签切换(:582-594)、滚动(:638-651)、行双击详情浮层(:599-618→open_detail:170-205)、ESC/关闭(:542-571)。
- ❌ 相对 MinMS UIMedalQuest 缺失：hover tooltip(:1124-1140)、分组折叠"挑战中的称号/可以获得的称号"(:636-660)、NPC立绘(:123,154)、真Slider(:157,901)、can_obtain完整前置(:93-130)。
- ⚠️ 空态提示 `uimedal.empty=该页签暂无勋章任务`(zh-CN.ini:1159) 源码有(:386-387,:524-525)，但**截图空白区未见该文字**——需真机确认是否渲染/被遮挡。

### 结论
**勋章UI界面正确、功能主干完整（空态正常），只是相对原生缺若干增强交互（tooltip/分组/立绘/Slider）。不是 bug，是降级实现。**

---

## 二、搜索UI（UIPartySearch）——⚠️ 截图与当前端源码明显不符，本端是极简壳

### 关键定性（截图来源存疑）
截图形态（标题"搜索"/"找组队队员"、LEVEL 30以上60以下、组队人数6、**全职业+各子职业复选框树**、"开始搜索/停止搜索"）在当前端**源码 draw() 与资源底板里都不存在**。按用户规则"截图与当前端代码明显不符而存疑时需确认来源"——**请确认这张搜索截图是不是参考端/高版本的**，否则不能当本端验收证据。

### 当前端实际形态（极简自动匹配壳）
- 类 `UIPartySearch.h:13-60`；成员仅 `min_level/max_level/jobs_mask + status_label + backgrnd`（:54-59）——**无任何输入框/复选框/结果列表控件**。
- 构造 `UIPartySearch.cpp:22-104`：jobs_mask 硬编码 `0x7FFFFFFF`(:28)；min/max 按自身等级±15 自动算(:84-101)，不是截图固定30/60。
- `draw():166-177` 只画 backgrnd + 一行 status_label + 5按钮（BtStart/BtStop/BtPause/BtReg/BtCancel）。
- locale 只有 partysearch.range/jobs_mask/searching/idle 四条(zh-CN.ini:630-633)，**无截图那些"找组队队员/全职业/开始搜索"文案**。

### 六维分级
| 维度 | 判定 | 证据 |
|---|---|---|
| 界面 | 🔴P0 形态错位（截图完整筛选面板本端从未实现） | UIPartySearch.cpp:166-177; h:54-59 |
| 发包 | 🟡 自洽但偏离原生口径（本端4×int含服务端忽略的members；原生3×short） | PartySearchPackets.h:11-29; docs/ms-network-protocol.md:2291 |
| 服务端 | ✅ 自动匹配逻辑完整（jobTable/decode/搜索/满6出队/邀请） | PartySearchCoordinator.java:120-439; StartHandler:39-72 |
| 结果 | 🟡 无结果列表板，走被动邀请弹窗("PS: "+名字→UIYesNo) | PacketCreator.java:4247-4254; PartyHandlers.cpp:63-115 |
| 交互 | 🔴 开始/停止/暂挂/快捷键/邀请YesNo✅；等级输入/人数输入/职业复选框树/结果列表点击邀请❌ | cpp:114-231 vs 缺失 |
| 资源 | 🟢 UIWindow.img/PartySearch 全套节点存在（check0/check1复选框位图、Level数字、Tab），但源码一个未绑定 | orange-wz 实测 |

### 对照
- MinMS 无独立 UIPartySearch；搜索是 UIUserList 的 BtSearch 页签，`open_nearby_search`(UIUserList.cpp:1766-1839) 提供"附近玩家列表+选中邀请"——**这才是截图形态的参照实现**。
- Angel v83 IDB 本会话未找到，源码注释引用 TabPartySearch@0x879364/0x8793a1（注释级，非IDB实测）。
- 跨频道匹配：❌ 本端无（isInVicinity 仅 mapid 邻近）。

---

## 三、结论汇总
| UI | 界面 | 功能 | 截图 |
|---|---|---|---|
| 勋章 | ✅ 5页签/标题/计数与源码逐字一致，真材齐全 | ✅ 主干完整（空态正常），P2缺tooltip/分组/立绘/Slider | 当前端，真空态正确 |
| 搜索 | 🔴 本端极简壳，无筛选面板 | 🟡 服务端匹配完整，但交互控件大量空壳、无结果列表、无跨频道 | **来源存疑，疑似参考端** |

## 四、诚实边界
- 全部源码/配置/orange-wz 静态证据，**未真机点测**（未验证页签/滚动/tooltip/空态渲染、未发包验证搜索字段宽度、未验证邀请弹出、未验资源运行时加载）。
- 搜索UI截图来源需用户确认（与当前端源码明显不符）。
- orange-wz 实测用的是 sdlMS/build/Data2/UI.wz（本机唯一完整UI.wz），非本端 .nx cache，资源存在性依据已如实标注。
- 本轮只读取证，未改任何代码/资源。
