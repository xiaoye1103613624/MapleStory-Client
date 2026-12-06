# 社交/信息UI完整性对齐（8窗口）· 完整开发文档（2026-12-02）

## 方法论（用户规矩）
先 Angel IDA + MinMS + WZ + 高版本取证 → 完整文档 → 逐项实现 → 编译部署SHA核对 → 真机清单。禁止想象开发、禁止挤牙膏、UI位置/间距/颜色/居中对齐原生。

## 截图来源定性（重要）
用户明确：8张截图=【参考端（别的客户端/正确客户端）】，是**目标样式基准**，不是本端现状证据。截图里有的按钮/排版/字体色/成员列表/显隐灰逻辑 = 目标；本端缺 = gap。

## 根因定性（三分类，回答用户"证据源问题还是解析问题"）
**主因 = A类：证据源里有节点、本端没解析**（不是资料不够，也不是Angel/MinMS缺）。B类=证据源本身也没有（非bug）。C类=仅高版本才有（架构差异，不可当083目标）。

### A类·证据源有、本端没解析（要做）
| # | 窗口 | 缺口 | 证据（行号/地址） |
|---|---|---|---|
| A1 | 家族5tab | GuildBoard子树(BtWrite/Comment/Delete/Modify/Save/List/Cancel/backgrnd/Loading)、GuildEdit(BtModf/BtSave)、GuildGrade(BtModf/BtSave)、GuildRank(BtLeft/OK/Right)、Make/MakeMark(BtAgree/Disagree/Left/Right)、GuildInfo/BtBoard 未读 | UIUserList.cpp bind:1905-1926；WZ dump userlist_runtime_nodes.txt(802行)；Angel CUIGuildBBS@0x812fb4 |
| A2 | 家族5tab | 好友 icon0..5/icon00..04、GroupMod(BtCancel/BtOk)、Popup、buttonbg、friend2 未读 | UIUserList.cpp:192-246/1799-1838；Angel CTabFriend@0x90952e |
| A3 | 家族5tab | 联盟 guildinfo5/backgrnd 未用 | UIUserList.cpp:1879-1903 |
| A4 | 家族5tab | Party icon0/icon1（队长星标用文本"*"代替@2356） | UIUserList.cpp:2334-2412 |
| A5 | 家族5tab | BtUnBlock 死按钮：`const bool blocked=false`@2114 硬编码 | UIUserList.cpp:2114；Angel ChangeBlockOption@0x90b148/OnBlockFriend@0x90aba4 |
| A6 | 家族5tab | MinMS式选中条ColorBox、名字/职业/等级分列Text、他频半透明、guild/union空态七行（本端只一行none） | MinMS UIUserList.cpp h:249/draw:1155-1158、h:251-257、rebuild_guild_rows:1644-1674 |
| A7 | 勋章 | WZ只绑4类(backgrnd/Tab/backgrnd3|5/close)，没用 backgrnd2(254×46计数条)/backgrnd4(227×46行底条)/icon1/icon2/BtOK/tab九宫格 | UIMedal.cpp:102-162；orange-wz落盘 img-w2-title-family-2026-11-20.md:6-18；MinMS UIMedalQuest.cpp:445-469用12类；Angel Medal OnCreate@0x84056b |
| A8 | 勋章 | detail字体全BLACK无分层（MinMS WHITE/DARKRED/BLACK；Angel SP_5300计数/5301可获得/5302挑战中 fType1,36,0） | UIMedal.cpp:47-76/:51；MinMS cpp:440-443；Angel Draw@0x843bf6 |
| A9 | 学院 | Family/RightIcon(0..4五帧)未用；字体色UOL→ARGB未解；成员列表文本槽非原生图形树 | UIFamily.cpp:93-133/247-310；orange-wz落盘 img-w2-title-family:6-18；Angel OnCreate@0x80862b/Draw@0x808a54 |
| A10 | 聊天 | GREY色(#B9B9B8，疾病/中毒提示)缺——本端第6种是GM无GREY，show_message switch无GREY分支 | UIChatBar.h:51-60/:82-90、cpp:525-527/2354-2375；MinMS LineType |
| A11 | 聊天 | chatTarget tab四态(mouseOver/disabled)只画Pressed/Normal | UIChatBar.cpp:736；192 WZ证据 wz-statusbar3...md:71 |
| A12 | 聊天 | fontSize字号按钮(WZ input/button fontSize + BtFontSize_outside)未用 | 本端grep fontSize=0；WZ证据文档:65/106 |
| A13 | 聊天 | Tap_outside/chatCommand菜单按钮未用、第7标签(btAddTab) | WZ证据:72-73/:53-54；本端仅6固定分组cpp:475-489 |
| A14 | 家族5tab | 字体 A11M vs MinMS A12M 版本差（需用户裁决是否统一，本轮不动） | UIChatBar/UIUserList 字体声明 |

### B类·证据源本身也没有（非bug，不动，文档说明）
- 拒绝列表无个人/公会子页签、部分Friend残留钮（Angel OnCreate不创建）
- 勋章NPC立绘（本端 nl::nx::npc 根不存在）
- Angel 4色索引RGB无权威解码（仅索引1/6/11/13，仓库无解码文档）

### C类·仅高版本才有（不可当083目标，不动）
- 197社交UI拆独立img（GuildUI/GuildUI2/AllianceUI/GuildBBS）vs 083 UIWindow.img单树——架构差异不可照搬
- 192学院在线/离线实时刷新(SetLoginOrLogout@0x12349a0)、勋章GetMedalState@0x13f35c0
- **192整合版目录实测不存在**（TMS280下只有197/与280压缩包）——禁止编造192客户端源码

### 非缺口（已修/已对齐，不重复）
- 家族5tab按钮组对位 Angel SetButton@0x91e073（本端set_page_buttons:1991-2082）
- 学院8钮/11文本/显隐灰/发包协议前序按Angel逐字修过
- 聊天8目标下拉(ChatTargetIndex h:418-429)、三态高度(cpp:2166-2223)、表情入口(6357bbdb)、字体色收敛(2026-11-16)、喇叭全审计
- 勋章hover tooltip/真Slider(UIMedal.cpp:180-193/:78-83)
- 组队搜索独立UIPartySearch与Angel TabPartySearch@0x87796a同构（非缺口）

## ★ 二次取证翻案（2026-12-02，userlist-angle-oncreate-audit）
用 Hex-Rays 反编译 CUIUserList::OnCreate@0x919b73（49个SP_常量=原生创建全集），结论：
- **A1-A6 家族5tab缺口 = 误报，实际无缺口**：当前端 bind_runtime_assets():1758-1972 已绑五页全部34个原生按钮（好友11/组队9/家族12/联盟11/黑名单2）。
- GuildBoard/GuildEdit/Grade/Rank/Make/MakeMark、BtMate/BtShowAll/GroupMod、Party icon0/1、BtUnBlock —— 全是 **IMG残留节点**，Angel OnCreate 不创建（find_regex全库0命中），**禁止画出**（否则制造原生没有的按钮）。
- 家族留言板 = 独立窗 CUIGuildBBS@0x812fb4，入口 BtGuildBBS(80,363)，本端 UIGuildBBS 对位正确。
- BtUnBlock = BtBlock 同位(182,362)贴图切换态，非独立按钮；"blocked=false死按钮"是误判。
- 证据：docs/features/userlist-five-tabs/evidence/oncreate-native-vs-residue-audit.md
- **教训**：WZ节点存在 ≠ 原生使用。必须用 OnCreate 反编译区分"原生创建"vs"IMG残留"，不能见节点就说"没用全"。

## 实现顺序（一次性做成，不分多轮）
1. **A7/A8 勋章**：WZ节点全绑（backgrnd2计数条/backgrnd4行底/icon1/icon2/BtOK/tab九宫格）+ detail字体分层（WHITE计数/DARKRED可获得/BLACK普通），位置对齐Angel Draw@0x843bf6 SetClipRect(7,48,230,291)。
2. **A9 学院**：RightIcon 5帧绑定+字体色UOL解析（用192具名 FONT_SMALL_GRAY/BASIC_WHITE/BASIC_RED 语义锚点）+ 成员列表图形树（能拿到WZ图形则用，拿不到如实降级说明）。
3. **A1-A6 家族5tab**：GuildBoard/Edit/Grade/Rank/Make子树按钮绑定+显隐灰（对位Angel）、Friend图标/GroupMod、联盟backgrnd、队长星标图形化、blocked死按钮接服务端block位、MinMS选中条/分列/空态七行。
4. **A10-A13 聊天**：GREY色分支、tab四态、fontSize按钮、chatCommand菜单+第7标签。
5. 编译 + 部署五处SHA核对 + 真机清单。

## WZ取证纪律（AGENTS.md）
WZ/IMG查询一律先 orange-wz MCP（10012，128B key，GMS IV TSPHKw==，exclusive:false，load→query→unload_all）。子代理用了2026-11-20一手落盘dump（img-w2-title-family-2026-11-20.md、userlist_runtime_nodes.txt），实现前需对当前live WZ复核节点仍存在（防dump与live不同步）。192 UI.wz 用 LATEST/AAAAAA==。跨端资源迁移禁止裸拷，必须batch_convert_key。

## 验证门禁
- 编译 EXITCODE=0；部署五处 SHA 统一+live实时核对。
- 真机清单：8窗口逐项对照截图目标——字体色/内置底图/按钮态/排版/成员列表/显隐灰；勋章计数条+字体分层；学院RightIcon+图形树；家族GuildBoard等子树按钮；聊天GREY/tab四态/fontSize/菜单。
- 真机未验，不宣称已修复。

## 实际落地（2026-12-02）
- ✅ A7/A8 勋章：绑 backgrnd2计数条/backgrnd4行底/icon1/icon2/BtOK（live WZ实时复核存在）+ detail字体分层状态图标 + BtOK细节确认（不画死按钮）。UIMedal.cpp/.h。
- ✅ A9 学院：Family/RightIcon 5帧绑定+WZ origin定位绘制（live WZ复核存在）。UIFamily.cpp/.h。
- ❌ A1-A6 家族5tab：**二次取证翻案=误报，IMG残留节点原生不创建，未做**（避免制造bug）。当前端已绑全部34个原生按钮，无缺口。
- ❌ A10-A13 聊天：A10 GREY无色消息源（所有show_message为handler硬编码，加枚举=死代码）；A11-A13是192高版本WZ证据、083原生无（C类），按"禁止想象/禁止照搬高版本"未做。
- 编译 EXITCODE=0，客户端 SHA `a4b3a4ee` 已部署 live+实时核对。真机未验。

## 五窗复查（2026-12-02 20:xx，用户质疑"是否还有其它判断错了"，三子代理并行）
### 工具陷阱（教训）
orange-wz `list_children/find_node/get_node_detail/search_node` 传 autoParse=false 时对明确存在的节点假报"节点路径不存在"；必须 autoParse=true。此前 autoParse=false 的 MISS 全作废。判存在性只用 list_children + search_node，不用 get_node_tree_json(maxDepth)。

### 资源核对结论（userlist-resource-recheck，报告 xy_docs/userlist-resource-recheck/只读取证报告.md）
- **没有新的类似页签误判**：页签修复已对（Tab0/Tab1底板+glyph叠画）；friend0/party0/guildinfo0/blacklist0 均为各页专属281x27横幅，引用正确。
- **8组ctor死引用**（L80-296，全树不存在，被 bind_runtime_assets L1798-1968 兜底）：Main(L80/146/206/263/284/1663)、PartySearch(L147)、title/base(L150/209/265)、Sheet1/2/6(L153/221/268)、Party.Tab(L158-159/184-187)、BtPartyMake/Out/Settings(L167-170)、CbCondition(L211-212)。
- **真缺口**：L147 `Party["PartySearch"]` 路径错——PartySearch 是 UIWindow.img 顶层独立根，不在 Party 下，致 L191-195 组队搜索整块取不到资源（若该窗启用）。待另两份结论一起定夺是否修。
- **路径错但已兜底**：L213-214 `UserList["line"]` 顶层无，同名在 Friend/line，已被 L1839/2340 覆盖，功能无缺口。
- 低置信疑点：Friend/buttonbg(21x12)未绑定、滚动条用通用Slider——无证据判缺陷，不动。

### 布局核对结论（userlist-layout-recheck，5张当前端截图逐组件）
- **未发现新的UI/功能判断错误**：5张截图（组队×2/家族/联盟/拒绝）与 draw_*_tab 代码逐组件对齐——计数颜色全WHITE、格式区分正确(组队0/0、拒绝0/26无括号、家族/联盟[0/0]方括号)、列头四列齐全、空态文案正确、底部黄色块正确识别为按钮非计数。像素扫描蓝横幅y带与代码坐标吻合(dx/dy仅1-3px裁剪偏移)。
- 颜色spec(1970-1988)/格式spec(1990-2003)逐字核对无误。好友页无截图（覆盖缺口，仅代码通读）。
- 唯一待正确端对照点：家族未入会时代码无条件画空分组(846-849)，原生是否只显示"没有参加的家族"无对照证据，不下结论。
- 子代理自纠一处口误（把组队页误认家族页，vision_crop放大纠正）——取证者自身误读是最大风险。

### IDA逻辑核对结论（userlist-ida-recheck，IDA OnButtonClicked@0x91cf4f 分派表）
- 坐标全绿（好友11/组队9/家族12/联盟11/黑名单2，上轮修复无残留）。
- **发包硬误判3处（表面绑对、handler语义串错）**：
  - W-3[高] BT_FRIEND_MOD→发BuddyAddPacket(加好友)，原生OnModify@0x90a1f6→SendSetFriendMsg(改备注)。**本端协议不支持**：s9只有BUDDYLIST_MODIFY(0x82)=add/accept/delete，无改备注opcode。
  - W-4[中] BT_FRIEND_MESSAGE→set_whisper_target(密语)，原生OnSendMemo@0x90aa2c→SendConsumeCashItemUseRequest(现金留言)。**本端协议不支持**：s9无ConsumeCashItem留言handler。
  - W-6[中] BT_FRIEND_CHAT→开UIMessenger，原生sub_90A8DC→sub_851F49(建交谈请求ping)。纯前端语义错，可修（需确认本端有无对应包）。
  - W-5[待确认] BtDelete→BuddyDeletePacket vs 原生sub_90A303含"Group will be deleted"疑删组。
  - W-1[数据缺失] blocked恒false致UnBlock死代码（s9无block位）。
  - W-2[增强非原生] 家族/联盟rank权限门控（原生只按页签整组enable）。
- **结论**：W-3/W-4属协议缺口（前端改对了也发不出包），需用户授权才能补服务端协议；W-6纯前端可修。坐标类无需再动。

## 状态
- [x] 三份取证+根因定性
- [x] 二次取证翻案（家族5tab误报排除）
- [x] 完整文档
- [x] A7/A8/A9 实现（真缺口，有IDA铁证）
- [x] 编译部署 SHA a4b3a4ee
- [ ] 真机清单（用户）

## 追加：五窗按钮坐标按IDA对齐（2026-12-02 12:39）
用户真机锚点：①页签只剩文字/看不出激活态 ②上下按钮位置都不对 ③学院数量偏下。
- 取证翻案（list_children精确查，maxDepth树导出不可信）：Tab/enabled/disabled 实为5格完整（0-4，27/27/27/51/52宽），Friend 38节点全在（BtAddFriend/BtAddGroup/BtShowOnline等），子代理"2格/节点名不符"均为深层级联截断误报。
- **确认真缺口=按钮坐标带(-4,-4)oracle偏移**：IDA OnCreate@0x919b73 立即数（好友BtAddFriend(5,81)/底栏BtGroupWhisper(8,341)、组队BtCreate(13,355)、黑名单BtAdd(60,355)…），当前端代码全是(-4,-4)平移。已按IDA原生坐标改回：好友顶部/底栏8钮、组队9钮、黑名单2钮，共30+处（UIUserList.cpp ctor:229-231 + bind:1806-1858/黑名单）。编译EXIT=0，SHA `713c2952` 已部署+实时核对。
- 页签激活态：WZ enabled2=白红"家族"/disabled2=灰"家族"（颜色区分对），enabled0/disabled0同图（白红"好友"）——首格无灰态是WZ数据使然，代码TwoSpriteButton绑定+state切换(:1636-1639)正确，非代码bug。
- **家族/联盟底部按钮重叠：已修（2026-12-02 13:05）**：用户5张当前端截图显示家族/联盟页底部按钮严重重叠错位。根因=guild_grid 用 xs{6,77,156,226}/ys{316,333,360}，带(-3,-3)且第4列差-12（IDA原生 x=9/80/159/238, y=316/336/363）。已改 guild_grid 为原生值 + BtNotice (287,78)→(288,80)。UIUserList.cpp:1785-1790/:286。编译EXIT=0，SHA `bd325c15` 已部署+核对。真机需复核按钮不再重叠。
- **页签纯文字无背景：已翻案并修复（2026-12-02 20:23）**：用户指出"复用了 Item/New/Tab0/Tab1 图标、长的是重复拼接"——查证正确！orange-wz 实测 `UIWindow.img/Item/New/Tab0`(34×18灰底=未选)/`Tab1`(34×19粉底=选中) 各5格立体按钮框，本端背包(UIBagWindow.cpp:116)/物品栏(UIItemInventory.cpp:255)/技能书(UISkillBook.cpp:366)/商城都在复用，唯独 UIUserList 用了 UserList/Tab 纯文字图。前一版"WZ资源限制"结论错误（只搜了UserList相关节点，漏了Item/New）。修复：照 UISkillBook 范式，页签底板改 TwoSpriteButton(Tab0灰/Tab1粉)，UserList/Tab 文字存 tab_glyph_on/off[5] 在 draw 里按选中态居中叠画。UIUserList.h+cpp。编译EXIT=0，SHA `ade04e0e` 已部署+核对。真机需复核带背景页签+文字对齐。

- **学院数量偏下：已修（2026-12-02 12:55，拿到当前端真机截图后）**：用户补发当前端学院截图(XiaoYe_2026-12-02_12-45-09.png，235×409)，像素量测——"同学2/2"墨迹对齐（draw y=78），其余4处数字压在标签框下缘约14-16px（名声度数字墨迹y128-136 vs 蓝框112-122）。按真机量测将 rep_label/today_label/priv_cost_label/priv_limit_label 的 draw y 各上移12px（108→96/126→114/195→183/195→183），junitor不动。UIFamily.cpp draw:287-306。编译EXIT=0，SHA `f10f6536` 已部署+实时核对。真机需复核5处数字是否居中于标签框（12px为上移估值，如需微调按真机反馈）。

## 真机清单
0. 五窗按钮：确认按钮位置相对参考端是否对齐（原-4偏移已去掉，恢复IDA原生坐标）。
1. 勋章窗：计数条/行底条用真材（非ColorBox）、可获得/挑战中状态图标显示、细节页BtOK可关。
2. 学院窗：特权区RightIcon图标显示、位置正确不压字。
3. 家族5tab/聊天：确认无多余按钮（残留未画）、原有34按钮正常。
4. 真机未验，不宣称已修复。

## 取证报告
- docs/features/UIUserList-gap-audit/README.md（家族5tab，12KB+IDA原件）
- _xy_test_temp/social-ui-academy-medal-audit-2026-12-02.md（学院/勋章）
- _xy_test_temp/chat_audit/GAP_REPORT.md（聊天）
