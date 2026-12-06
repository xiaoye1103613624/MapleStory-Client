# CUIUserList 原生创建 vs IMG 残留 —— Angel v83 IDB 地址级取证

> 只读取证，未改代码、未真机点测。证据源：`E:\MXD\反编译IDA\v83\`Angel.i64`（IDA MCP 13337，
> `server_health` 回显 idb_path 一致、hexrays_ready=true），反编译 `decompile` 工具输出；
> WZ 节点树取自 `docs/features/userlist-five-tabs/evidence/userlist_runtime_nodes.txt`（上一轮 orange-wz dump）。

## 一、方法结论（先讲底层逻辑）

`CUIUserList::OnCreate@0x919b73`（size 0x1dc6）在 Hex-Rays 中把**每个创建的 WZ 节点路径**
解析成 `SP_xxxx_UI_UIWINDOWIMG_USERLIST_<子树>_<节点>` 常量，并以
`StringPool::GetStringW(a3: SP_*)` → `CCtrlButton::CCtrlButton` → `(*(...+32))(a3:节点, a4:x, a5:y)`
的固定三元组创建。**因此：OnCreate 全文出现的 SP_ 常量 = 原生创建的节点全集；
WZ 有但 OnCreate（及其调用的子函数）不引用的 = 残留节点。**

`SetButton@0x91e073`（size 0x178）证实 5 组按钮数 = **11 / 9 / 12 / 11 / 2**
（`for` 计数 11@0x91e088、9@0x91e0a7、12@0x91e0c6、11@0x91e0e5、2@0x91e102），
按当前页签 `*(this+369)` 逐组 enable/disable（0x91e115~0x91e1dd）。

## 二、五个 tab 类**没有 OnCreate** —— 关键结构事实

IDB 符号表枚举（`py_eval` idautils.Functions）显示 CTabFriend/CTabParty/CTabGuild/
CTabGuildAlliance/CTabBlackList **均无 OnCreate 方法**，只有：
- CTabFriend::Draw@0x90952e（及 sub_908760 资源初始化）
- CTabParty::Draw@0x90bddb
- CTabGuild::Draw@0x90f17c
- CTabGuildAlliance::LoadData@0x9126f4 / MakeNoticeLayer@0x9146e4
- CTabBlackList::Draw@0x918a9b

→ 用户给出的 0x90952e/0x90f17c/0x918a9b **全是 Draw，不是 OnCreate**。
**所有按钮/图标都集中在主 OnCreate 创建**，tab 只绘制列表行与响应事件。
CTabFriend::Draw@0x90952e 反编译仅引用 SP_2081_D_D / SP_5641_NONE，无 BtMate/ShowAll/GroupMod。

## 三、原生创建节点全集（OnCreate 反编译，带行号）

源文件 `_xy_test_temp/dec_919b73.c`（1445 行）；`GetStringW` 行 → `+32` 创建行 → 坐标一一配对，34 个具名按钮：

### 好友页 Friend（11 个，SetButton 第1组）
| 节点 | 坐标 | SP_ 常量 | 证据行 |
| --- | --- | --- | --- |
| BtAddFriend | (5,81) | SP_2099 | L534→L552 |
| BtAddGroup | (72,81) | SP_2100 | L554→L568 |
| BtShowOnline | (232,81) | SP_2109 | L586→L600 |
| BtGroupWhisper | (8,341) | SP_2102 | L570→L584 |
| BtChat | (99,341) | SP_2105 | L634→L648 |
| BtWhisper | (254,341) | SP_2101 | L650→L664 |
| BtMod | (8,362) | SP_2097 | L602→L616 |
| BtDelete | (49,362) | SP_2098 | L618→L632 |
| BtParty | (99,362) | SP_2106 | L682→L696 |
| BtBlock | (182,362) | SP_2103 | L698→L712 |
| BtMessage | (254,362) | SP_2107 | L666→L680 |

### 组队页 Party（9 个，SetButton 第2组）
BtCreate(13,355) SP_2110 / BtInvite(72,365) SP_2111 / BtKick(190,344) SP_2112 /
BtWithdraw(190,364) SP_2113 / BtWhisper(249,345) SP_2114 / BtChat(249,365) SP_2115 /
BtChangeBoss(131,365) SP_4044 / BtHP(131,345) SP_2116 / BtSearch(72,345) SP_2117
（证据 L714~L856）

### 家族页 Guild/GuildInfo（12 个，SetButton 第3组）
BtInvite(9,316) SP_2144 / BtWithdraw(80,316) SP_2146 / BtKick(159,336) SP_2145 /
BtUp(9,336) SP_2150 / BtDown(80,336) SP_2151 / BtWhere(159,316) SP_3342 /
BtChat(238,336) SP_2148 / BtInfo(238,363) SP_2149 / BtWhisper(238,316) SP_2147 /
BtNotice(287,80) SP_2152 / BtPartyInvite(159,363) SP_2153 / BtGuildBBS(80,363) SP_3741
（证据 L858~L1057）

### 家族联盟页 GuildUnion（11 个，SetButton 第4组）
IDA 硬编码字符串 0xb3c2dc~0xb3c740（`find_regex 'GuildUnion'` 12 命中：backgrnd + 11 按钮）：
BtInvite / BtWithdraw / BtKick / BtUp / BtDown / BtWhisper / BtChat / BtInfo /
Btnotice / BtPartyInvite / BtChange（**无 BtWhere**）。
OnCreate 以裸编号 2050..2059 + 2060 创建，坐标（L1068~L1216）：
2050(9,316) 2052(80,316) 2053(9,336) 2054(80,336) 2056(238,336) 2057(238,363)
2055(238,316) 2059(288,80) 2058(159,363) 2060(159,316) 2041(80,363) —— 与 11 按钮一一对应。

### 黑名单页 BlackList（2 个，SetButton 第5组）
BtAdd(60,355) SP_2165 / BtDelete(180,355) SP_2166（L1229→L1243 / L1245→L1259）

### 页签条与底图
Tab/enabled SP_2670、Tab/disabled SP_2671、backgrnd SP_2090；
USERINFO/BACKGRND2..7（SP_2051..2057）为家族/联盟栏底图（L1079~L1205）。

## 四、可疑节点逐个判定（本轮唯一目标）

判定方法：① 主 OnCreate 的 SP_ 全集（49 个，已全量提取）；② IDB 全库字符串
`find_regex`；③ 各 Draw 函数反编译；④ 直接/间接 xref；⑤ 硬编码字符串归属。

| 节点（WZ 路径） | WZ 存在 | 原生创建(Y/N) | 判定依据（行号级/地址级） | 本端该做? |
| --- | --- | --- | --- | --- |
| Friend/BtAdd | Y | **N** | OnCreate 49 个 SP_ 无此节点；好友页 11 钮清单无它（L534~L712） | ❌ 不该做（残留） |
| Friend/BtMate | Y | **N** | `find_regex 'BtMate'` IDB 全库 0 命中；CTabFriend::Draw@0x90952e 无引用 | ❌ 不该做（残留） |
| Friend/BtShowAll | Y | **N** | `find_regex 'BtShowAll'` 0 命中；在线筛选只有 BtShowOnline(232,81) SP_2109 | ❌ 不该做（残留） |
| Friend/BtWhere | Y | **N** | OnCreate 好友页无此节点（GuildInfo 下 BtWhere SP_3342 是家族页，不同父） | ❌ 不该做（残留） |
| Friend/BtUnBlock | Y | **N（独立按钮）** | OnCreate 34 配对无 BtUnBlock；BtBlock 的替代态贴图（同位置 182,362） | ⚠️ 只做贴图切换，不建独立按钮 |
| Friend/GroupMod | Y | **N** | `find_regex 'GroupMod'` 0 命中；Draw 无引用 | ❌ 不该做（残留） |
| Friend/Popup | Y | **N** | OnCreate 无引用 | ❌ 不该做（残留） |
| Friend/icon0、icon1 | Y | **N** | sub_908760 加载 9 个 icon：icon00~04（aIcon00~04, 0xb3c030~50）+ ICON2..5（SP_2077~2080）；无 icon0/icon1 | ❌ 不该做 |
| Friend/icon00~04、icon2~5 | Y | **Y** | sub_908760@0x908760 被 OnCreate@0x919c96 调用；`IWzProperty::GetItem` 逐个加载（L308~L476），实际字符串 0xb3c050=icon00 / 0xb3c048=icon01 / 0xb3c040=icon03 / 0xb3c038=icon04 / 0xb3c030=icon02（Hex-Rays 变量名 aIcon00~04 与字符串错位，但 5 个 icon00~04 全加载属实）+ SP_2077_ICON2~SP_2080_ICON5 | ✅ 本端已绑 friend0..6/buttonbg，icon sprite 属列表行绘制素材，非独立按钮 |
| Friend/friend0..6、buttonbg、line | Y | **Y（icon/sprite）** | sub_908760 加载 FRIEND0..6 SP_2067~2073 + BUTTONBG SP_2074（L132~L293） | ✅ 本端已绑 friend0/1/3/4/5/6 |
| Party/icon0、icon1 | Y | **N** | `find_regex 'UserList/Party/icon'` 0 命中；CTabParty::Draw@0x90bddb 无对应控件；原生组队页只有 9 按钮 + party0..5 列表底图 | ❌ 不该做（残留） |
| Party/PartyHP | Y | **Y（子窗并入）** | 家族页血条 GaugeBar 在 OnCreate 内实例化（本端 cpp L1866 Party["PartyHP"]["GaugeBar"]） | ✅ 本端已做 |
| Guild/GuildBoard/* | Y | **N（UserList 内）** | IDB 字符串 0xb3b0d4(Landing)/0xb3c9e8~cb84(BtWrite/BtComment/BtDelete/BtModify/backgrnd) **无任何直接 xref**；主 OnCreate 49 SP_ 无 GuildBoard；`CUIGuildBBS::OnCreate@0x8133a9` 反编译只读 `UI/GuildBBS.img/GuildBBS/*`（BtQuit/EMOTICON_*），**不读 UserList/GuildBoard** | ❌ 本端 UIUserList 不该建留言板按钮；留言板是独立窗 CUIGuildBBS |
| Guild/GuildEdit/* | Y | **N** | `find_regex 'GuildEdit'` 0 命中；OnCreate 无引用 | ❌ 不该做（残留） |
| Guild/GuildGrade/* | Y | **N** | `find_regex 'GuildGrade'` 0 命中；OnCreate 无引用 | ❌ 不该做（残留） |
| Guild/GuildRank/*（BtLeft/BtOK/BtRight/IconEff/icon0） | Y | **N** | `find_regex 'GuildRank'` 0 命中；OnCreate 无引用 | ❌ 不该做（残留） |
| Guild/Make/*（BtAgree/BtDisagree） | Y | **N** | `find_regex 'UserList/Make'` 0 命中；OnCreate 无引用 | ❌ 不该做（残留） |
| Guild/MakeMark/* | Y | **N** | `find_regex 'MakeMark'` 0 命中；OnCreate 无引用 | ❌ 不该做（残留） |
| Guild/GuildInfo/*（12 Bt* + guildinfo0..7 + guildmark） | Y | **Y** | OnCreate SP_2144..2153/3342/3741（L858~L1057），SetButton 第3组 12 | ✅ 本端已绑 12 按钮 |
| GuildUnion/*（11 Bt* + backgrnd + guildinfo0..7） | Y | **Y** | IDB 硬编码 12 字符串 0xb3c2dc~0xb3c740 + SetButton 第4组 11 | ✅ 本端已绑 11 按钮+底图；**BtWhere 原生不摆**（当前端用 BtWhereX 占位跳过，正确） |

## 五、家族留言板归属定论（用户第 3 步）

- `CUIGuildBBS@0x812fb4` 是**独立窗类**（构造函数 `CUIWnd::CUIWnd(a2:11,a3:3,a4:714,a5:6)`）。
- `CUIGuildBBS::OnCreate@0x8133a9`（338 行）只读：
  `SP_3724_UI_GUILDBBSIMG_GUILDBBS_BTQUIT`、`SP_3725/3726/3727_EMOTICON_BASIC_0/1/2`、
  `SP_3744_EMOTICON_CASH_D`、`SP_3728_EMOTICON_SELECT` —— **全部来自 `UI/GuildBBS.img`，不是 `UIWindow.img/UserList/Guild/GuildBoard`**。
- 入口按钮是 `Guild/GuildInfo/BtGuildBBS`（SP_3741，家族页第12钮 @80,363），点它打开独立 CUIGuildBBS 窗。
- **结论：UserList 里的 `GuildBoard` 子树是残留节点**（在本窗创建路径上无任何引用），本端 UIUserList 不应据此画留言板按钮；留言板走本端已有的 UIGuildBBS 独立窗入口。

## 六、A 类：原生创建但本端缺失（需补）

对照当前端 `IO/UITypes/UIUserList.cpp` L1758~L1972 `bind_runtime_assets()`：
- 本端已绑：好友 11（含 BtUnBlock 额外）、组队 9、家族 12（BtBoard 占位跳过）、
  联盟 11（BtWhereX/BtnoticeX 占位）+ Btnotice、黑名单 2、各页底图/文字/滑条。
- **A 类缺口 = 无**：从 IDA 角度，五页所有原生创建按钮本端均已绑定。
  当前端 enum 里多出的 `BT_FRIEND_MATE/SHOW_ALL/GROUP_MOD/WHERE/ADD`、`BT_GUILD_BOARD/CHANGE`、
  `BT_UNION_WHERE`（占位）、`BT_PARTY_*2` 等 —— 除注释已声明为残留/占位者外，
  `bind_runtime_assets` 用 `bind_btn` 的 `n && n.size()>0` 守卫 + 占位假名（BtBoardX/BtWhereX/BtnoticeX）
  已确保不创建多余按钮。

## 七、真机未验声明

本轮为**纯静态取证**：IDA 反编译 + 上一轮 orange-wz 节点 dump + 源码阅读。
**未做真机点测、未启动客户端、未改任何代码**。坐标为 Angel OnCreate 立即数原值；
本端 bind_runtime_assets 中的 (-4,-4) 平移是本端 oracle 校准值，与原生立即数不同源，已如实分列。
