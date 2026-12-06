# UIUserList 五页签缺口取证（只读取证，不改码）

口径：用户提供的 5 张截图（好友/组员/家族/家族联盟/拒绝列表）= **参考端目标基准**，不是本端验收证据。
分类：A=证据源有但本端未解析/未实现；B=证据源本身也没有/原生不创建（img 残留节点）；C=仅高版本才有。

证据源：
- 当前端 `IO/UITypes/UIUserList.cpp`(2577行)/`.h`(280行)
- Angel 083 `` `Angel.i64 ``（IDA MCP :13337，hexrays ready，imagebase 0x400000）
- MinMS `E:/project/MinMS/src/client/IO/UITypes/UIUserList.cpp`(1959行)/`.h`
- 高版本：`.../197/.../server197/wz/UI.wz/*.img.xml`（113 个 XML；**无客户端源码**）；192整合版目录**不存在**（TMS280 下只有 280 压缩包 + 197 XML）
- WZ 节点树：`docs/features/userlist-five-tabs/evidence/userlist_runtime_nodes.txt`（802 行，运行时 UIWindow.img/UserList）
- IDA 反编译落盘：`evidence/ida/*.c`

## 一、当前端逐 tab（行号级）

| tab | WZ 节点来源 | 按钮 | 行渲染 | 字体/色 | 显隐/灰逻辑 |
| --- | --- | --- | --- | --- | --- |
| 好友 | `Friend/{friend0,1,3,4,5,6,line,BtAddFriend,BtAddGroup,BtShowOnline,BtGroupWhisper,BtChat,BtWhisper,BtMod,BtDelete,BtParty,BtBlock,BtMessage,BtUnBlock}` ctor:192-246, bind:1799-1838；`Sheet1[0..3]` ctor:207 | 顶3+底8+UnBlock；BtMate/BtWhere/BtAdd/GroupMod/BtShowAll 未绑定（注释 1819 声称原生不创建） | `draw_friend_tab` 2283-2332：BuddyListModel 行，格式"名字 [组] 频道/离线"，选中=MEDIUMBLUE，否则 BLACK；空态 none | A11M；计数 WHITE(209-210)，分组 MEDIUMBLUE(1933)，位置 LIGHTGREY→BLACK(1935,214) | `update_friend_button_states` 2084-2162：在线7亮/离线仅Chat+Whisper+Party亮/无选中全灰；blocked 分支硬编码 false(2114) |
| 组员 | `Party/{party0,1,2,4,5,BtCreate,BtInvite,BtOut→BtWithdraw,BtSettings,Tab[0/1],PartyHP/GaugeBar}` ctor:132-189；bind:1843-1869 | 2×4 共9钮+Create独立，ctor 中旧4钮 deactivate(165-168) | `draw_party_tab` 2334-2412：在线/离线双区，名字+" *"(队长)+" Lv."+频道，选中=MEDIUMBLUE；血条在行下 | A11M；计数 WHITE(1936-1937)，none BLACK(1938) | `update_party_button_states` 2164-2198：通用钮常亮；Create=未入队；Withdraw=已入队；Kick/ChangeBoss=队长且有选中 |
| 家族 | `Guild/GuildInfo/{guildinfo0,1,3,4,6,7,guildmark,Btnotice,BtInvite,BtUp,BtWithdraw,BtDown,BtWhere,BtKick,BtWhisper,BtChat,BtGuildBBS,BtPartyInvite,BtInfo}` ctor:270-299, bind:1905-1926 | 底栏 4×3 但 slot(6,360) 用假名 BtBoardX 跳过(1921) | `draw_guild_tab` 742-811：在线/离线两组，名字/职业/等级/地位四列，选中=TORCHRED，空态 none；只画一张列头 guildinfo7(764-767) | A11M；计数 WHITE(1944-1945)，none BLACK(1946) | `set_page_buttons` 2064-2072：未入会整组 DISABLED，Btnotice 常亮；rank 权限见 `self_guild_rank` 465-474 |
| 家族联盟 | `GuildUnion/{guildinfo0,2,3,4,6,7,BtInvite,BtWithdraw,BtChange,BtWhisper,BtUp,BtDown,BtKick,BtChat,Btnotice}` ctor/bind:1879-1903 | 12 格绑定（BtWhereX/BtnoticeX 假名占位 1897,1900）；Btnotice 笔形钮 287,78(1903) | `draw_union_tab` 2504-2566：空态提示条；入盟四列+选中 TORCHRED | A11M；计数 WHITE(1943)，none BLACK(1941) | `update_union_button_states` 2200-2265：细分盟主/副盟主/普通权限 + 目标成员 rank 校验（对齐 s9 AllianceOperationHandler） |
| 拒绝列表 | `BlackList/{base,BtAdd,BtDelete,blacklist0,1,2}` ctor:248-264, bind:1871-1877 | 仅 BtAdd/BtDelete（ctor 中 deactivate 263-264，bind 重绑） | `draw_blacklist_tab` 2414-2448：本地 blacklist_names 行，选中 MEDIUMBLUE，13 行容量26 | A11M；计数 WHITE(1939)，none BLACK(1940) | `update_blacklist_button_states` 2267-2275：Add 常亮，Delete 无选中灰 |

## 二、WZ 节点树 vs 代码引用（A 类：内置 UI 节点有但本端没读）

来源 userlist_runtime_nodes.txt + UIUserList.cpp/.h 字符串集合比对：
- Friend 未读：`BtMate`、`BtShowAll`、`GroupMod`(含 BtCancel/BtOk)、`Popup`、`buttonbg`、`friend2`、`icon0..icon5/icon00..04`
- Guild 未读整棵子树：`GuildBoard`(BtWrite/BtComment/BtDelete/BtModify/BtSave/BtList/BtCancel/backgrnd/Loading)、`GuildEdit`(BtModf/BtSave)、`GuildGrade`(BtModf/BtSave)、`GuildRank`(BtLeft/BtOK/BtRight)、`Make`(BtAgree/BtDisagree)、`MakeMark`(BtAgree/BtDisagree/BtLeft/BtRight)、`GuildInfo/BtBoard`
- GuildUnion 未读：`guildinfo5`、`backgrnd`
- Party 未读：`party3`、`icon0/icon1`（icon0 队长星标改为文本 "*" 模拟，2356）
- BlackList：无未读按钮节点

## 三、Angel 083（IDA 地址级）

- 顶层 `CUIUserList`：`OnCreate@0x919b73`(0x1dc6)、`Draw@0x91beab`、`OnMouseButton@0x91d515`、`OnMouseMove@0x91d82f`、`ResetInfo@0x91dfaf`、`SetButton@0x91e073`、`SetScrollBar@0x91e1eb`、`CreateAllianceButton@0x91eba3`(0x2a6)
- `SetButton@0x91e073`：5 组按钮整组 enable/disable，组大小 11/9/12/11/2（按当前 tab id 0..4 选择），证明原生是"按页签整组显隐+置态"（本端 set_page_buttons 1991-2082 对位）
- 五个 tab 类符号齐：`CTabFriend`(Draw@0x90952e/OnButtonClicked@0x91cf4f/OnClick@0x91dba9/OnDblClick@0x91de7b/OnWhisper@0x90a630/OnPartyInvite@0x90a995/OnSendMemo@0x90aa2c/OnBlockFriend@0x90aba4/ChangeBlockOption@0x90b148/is_offline@0x908fc4)，`CTabParty`(Draw@0x90bddb/OnInvite@0x90e13d/OnKick@0x90e236/OnWhisper@0x90e2da/OnChat@0x90e37a/OnChangeBoss@0x90e41a/GetMemberIDFromPoint@0x90e554)，`CTabGuild`(Draw@0x90f17c/OnKick@0x9112c0/OnChat@0x911454/OnPartyInvite@0x911687)，`CTabGuildAlliance`(LoadData@0x9126f4/MakeNoticeLayer@0x9146e4/OnPartyInvite@0x9153dc)，`CTabBlackList`(Draw@0x918a9b/OnAdd@0x919214)
- 独立 `CUIGuildBBS@0x812fb4`（OnCreate@0x8133a9/LoadViewTextBox@0x813a8c/LoadWriteTextBox@0x8145a9/OnWrite@0x8165e2/OnDelete@0x8168db/SendLoadListRequest@0x816b69）——家族留言板是**独立窗体**，非 UserList 内联页
- 字符串表证据：`UI/UIWindow.img/UserList/GuildUnion/backgrnd`@0xb3c2dc（xref→sub_917546@0x917546，data 引用）；`.../GuildUnion/{BtPartyInvite,Btnotice,BtWhisper,BtInfo,BtChat,BtChange,BtDown,BtUp,BtKick,BtWithdraw,BtInvite}`@0xb3c3b4..b3c740；`.../Guild/GuildBoard/{BtWrite,BtComment,BtDelete,BtModify,backgrnd,Loading}`@0xb3c9e8..b3cb84（GetStringW/StringPool 间接引用，直接 xref=0，为字符串池特性，非"未使用"证明）
- 局限：OnCreate 59KB 反编译里按钮字符串经 StringPool 索引加载，未逐一定位每钮坐标/字体色常量；本取证只确认"类/函数/节点字符串存在"，不宣称已还原全部原生像素参数

## 四、MinMS 对照（本端可做未做）

- 分组/行模型：`PartyRowKind`(h:58-67) + `rebuild_party_rows`(cpp:1336)/`rebuild_guild_rows`(1644)/`rebuild_guildunion_rows`(1676)：在线头/列头/成员/none/段间隔/表尾分层绘制；本端 draw_* 是即时循环，无 row kind 抽象
- 选中条：`ColorBox select_bar`(h:249)，draw_friend_sheet:1155-1158 画独立选中条；本端仅改字体色（2321,2364），无底色高亮条
- 名字/职业/等级分列 Text 槽位 + 半透明：`slot_name/slot_job/slot_level/slot_channel`(h:251-257)，`slot_opacity`(h:257) 实现"在线他频半透明但保持黑字"；本端频道信息拼接在名字后(2315-2317)，无分列/半透明
- 附近玩家搜索：`refresh_nearby/nearby_lines/open_nearby_search/close_nearby_search`(cpp:1704-1794)：MinMS 把"附近玩家"做成内嵌列表；**本端走另一条路线**——BT_PARTY_SEARCH2@1431-1433 打开独立 UIPartySearch 窗。两者都实现了"组队搜索"目标，属实现形态差异，非本端缺失（不可误报为 gap）
- 好友添加/密语封装：`open_add_buddy_prompt/send_add_buddy`(1271-1305)、`send_chat`(1841)、`send_party_invite`(1823) 有完整 UI 输入与服务端发包；本端走检索代理/简单发包
-  guild/union 空态：rebuild_guild_rows:1644-1674 明确 push ONLINE_HEADER/NONE/FOOTER/GAP/OFFLINE_HEADER/NONE/FOOTER 七行，空态可见；本端空态只有 none 文本(800-802)
- stub_feature@1955：MinMS 自身也有未实现函数（坦诚证据源亦非 100% 完整）

## 五、高版本（197/192）

- 197 是 TMS280 服务端源码+WZ XML dump，**无客户端 C++ 源码**；UI.wz 中社交 UI 已拆分为 `GuildUI.img.xml`/`GuildUI2.img.xml`/`AllianceUI.img.xml`/`GuildBBS.img.xml`/`UIGuild.img.xml`，与 083 的 `UIWindow.img/UserList` 单树架构不同 → 不可直接照搬节点名，属版本架构差异（C 类）
- `192整合版` 路径实测不存在（`E:/download/冒险岛TMS280/` 下只有 `197/` 与 `TMS280/`，后者为 280 压缩包）；**无 192 客户端源码可取**，禁止编造 192 实现
- 197 服务端源码可用于核对社交操作语义（Guild/Alliance handler），但本轮取证聚焦客户端 UI，未逐行展开

## 六、三分类根因清单（目标有/本端缺）

### A. 证据源有但本端没解析/没实现（应优先补）
1. A1 家族 GuildBoard 6 节点（BtWrite/BtComment/BtDelete/BtModify/backgrnd/Loading）：Angel 字符串表有 + WZ 节点树有；本端**入口已实现**——BT_GUILD_BBS@1275-1288 打开独立 `UIGuildBBS` 并 request_list(0)，与 Angel 独立 `CUIGuildBBS@0x812fb4` 架构一致。故这不是"按钮缺失"，若参考端截图留言板观感不同，属 UIGuildBBS 窗内细节（本轮未展开该窗，非本文件 gap）
2. A2 家族 GuildEdit/GuildGrade/GuildRank/Make/MakeMark 子树按钮（BtModf/BtSave/BtLeft/BtOK/BtRight/BtAgree/BtDisagree）：WZ 节点树有，Angel 有对应操作类（CUIGuildBBS 等），本端完全未绑定
3. A3 Friend/BtMate、BtShowAll、GroupMod(BtCancel/BtOk)、Popup：WZ 节点树有；本端注释声称"img 残留原生不创建"（1813-1819, 202-204）——需以 Angel OnCreate 逐钮核对才能定 A/B，当前**暂记 B 倾向但证据不足**
4. A4 Friend/icon0..5、icon00..04、buttonbg、friend2：WZ 有美术节点，本端未画（图标/NUFF 状态）；MinMS 有 party_leader_icon 单独绘制(h:233)，本端用文本 "*" 代替(2356) —— 若参考端截图显示队长星标图标则为 A
5. A5 Party/icon0/icon1、party3：WZ 有，本端未画
6. A6 GuildUnion/guildinfo5、backgrnd：WZ 有，本端 draw_union_tab 未用
7. A7 MinMS 的 ColorBox 选中条、分列 Text（名字/职业/等级分离）、他频半透明：MinMS 有(WZ 同版节点)，本端未做
8. ~~A8 附近玩家搜索~~ **撤销此项**：本端 BT_PARTY_SEARCH2@1431-1433 打开独立 UIPartySearch（与 Angel `TabPartySearch@0x87796a` 独立窗同构），MinMS 内嵌 nearby 列表是另一实现路线；两者都达成目标，不计 gap
9. A9 blocked 分支：`const bool blocked = false`(2114) 硬编码 → BtUnBlock 为死按钮；Angel 有 ChangeBlockOption@0x90b148 + OnBlockFriend@0x90aba4，若服务端有 block 位则属本端未解析
10. A10 guild/union 空态行结构（在线头/none/表尾/离线头/none/表尾）：MinMS 有(rebuild_guild_rows)，本端只有一行 none(800-802)

### B. 证据源本身也没有 / 原生不创建（img 残留）
11. B1 083 拒绝列表"个人/公会"子页签：WZ 无对应节点，Angel CTabBlackList 无子页签函数，MinMS 5 Tab 也仅单 BlackList —— 本端删除 TapShow* 死绑定(261-262)正确
12. B2 083 好友页 BtPlusFriend/BtMessenger/TapShowAll/TapShowOnline：本端注释(232-239)称 Angel OnCreate 不创建，属 img 残留（与 A3 的 BtShowAll 重叠，需 OnCreate 逐钮复核后归并）
13. B3 083 联盟页 BtWhere：本端注释(1886)称原生不摆、不绑定；WZ 有 BtWhere 节点但参考端截图若不显示则为 B

### C. 仅高版本才有（版本架构差异，非 083 缺口）
14. C1 197 TMS280 社交 UI 已拆成 GuildUI/GuildUI2/AllianceUI 独立 img，节点名与 083 UIWindow.img/UserList 完全不同；不能把 197 节点当 083 目标
15. C2 192 客户端源码不可得（目录不存在）→ 无法给出 192 "更完整实现"证据，任何相关结论都是臆测

## 七、真机未验声明

本轮为**只读取证**：未改代码、未构建、未运行客户端、未点测。所有"缺/有"均为源码/IDA/WZ 节点树证据，不构成真机验收结论。截图为参考端目标基准，不是本端当前画面。A3/B2 的 img 残留 vs 原生使用需补 Angel OnCreate 逐钮坐标反编译才能最终定性。
