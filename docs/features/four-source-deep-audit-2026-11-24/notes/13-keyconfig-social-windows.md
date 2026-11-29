# 键盘设定社交窗专项核验（学院/家族/组队/联盟/拒绝列表/怪物手册）· 2026-11-24

> 用户点名核验键盘设定上的交互窗口是否与原生 083 一致。三路只读核验 + lead 亲自 orange-wz 复核。三端 IDA health=ok，orange-wz 128B key+IV TSPHKw== 内容层真解析。未改任何业务代码/资源，未编译，未真机发包，截图未采信。

## 先纠偏：中文名 → 键盘动作 → UI 类映射（避免查错对象）

| 用户叫法 | KeyAction（键位） | 实际 UI 类 | 开窗路由 file:line |
|---|---|---|---|
| 学院 | MEDALS（F 键，编号错位实证） | `UIFamily` | `UIStateGame.cpp:484-500` `OpenFamilyPacket()+UIFamily` |
| 组队 | PARTY（P） | `UIUserList` PARTY 页 | `UIStateGame.cpp:565-566` |
| 家族/公会 | GUILD（G） | `UIUserList` GUILD 页 | `UIStateGame.cpp:571-573` |
| 好友 | FRIENDS（R/.） | `UIUserList` FRIEND 页 | `UIStateGame.cpp:562-564` |
| 家族联盟 | **无独立键**，UIUserList 内 Tab3 + TAB 键循环 | `UIUserList` UNION 页 + `UIAllianceGrade` | `UIUserList.cpp` send_key TAB :五页循环 |
| 拒绝列表 | **无独立键**，UIUserList 内 Tab4 + TAB 键循环 | `UIUserList` BLACKLIST 页 | 同上 |
| 怪物手册 | MONSTERCOLLECTION（B） | `UIMonsterBook` | `UIStateGame.cpp:724-725` |

⚠️ 关键：联盟/拒绝列表**没有独立 KeyAction 键**，是在好友/组队窗口里按 TAB 或点第 4/5 页签切换的（`UIUserList.cpp` send_key TAB 用 `order[]={FRIEND,PARTY,GUILD,UNION,BLACKLIST}` 五页循环）。用户"键盘设定上"可能指键位表显示的动作名——需澄清预期。

## 逐窗结论

### ① 学院 UIFamily — 功能一致；尺寸/节点一致；按钮坐标 P2 待裁决
- 功能：与 Angel `CUIFamily` 逐条对上（`UI_Open@0xa05ab8 case27`、`OnButtonClicked@0x8091d2` 6 分支、发包族 `SendSetFamilyPrecept@0xa3440f`/`SendUseFamilyPrivilege@0xa3427a`）；095 `@0x7b2830`/`@0x7b2d80`、192 `@0x1234ad0` 交叉在位。`UIFamily.cpp:123-167` refresh_from_model、`:179-225` 翻页/使用、`:243-329` send_key、`:333-371` 8 钮 button_pressed 全实现。
- IMG：live `UIWindow.img/Family/backgrnd` 224×392 origin(0,0)；当前 `UIFamily.cpp:85 dimension(224,392)`、8 钮枚举精确对上（历史 .txt 的 origin(877087568,43859) 是旧 dump 错误，已弃）。
- **P2 待裁决（按钮坐标两套证据源冲突）**：Angel `CUIFamily::OnCreate@0x80862b` 立即数 vs 当前 `UIFamily.cpp:108-115`（按"学院.png 截帧"定案）：
  | 钮 | 当前 | Angel IDA | 差 |
  |---|---|---|---|
  | BtOK | (92,366) | (93,368) | 1~2px |
  | BtTree | (166,76) | (164,77) | 2~1px |
  | BtLeft | (12,152) | (15,177) | **X-3/Y-25** |
  | BtRight | (196,152) | (196,177) | **Y-25** |
  | BtJunior | (96,76) | (95,77) | 1px |
  | BtPrecept | (160,76) | (209,55) | **X-49/Y+21** |
  | BtSpecial | (150,322) | (152,322) | 2px |
  | BtClose | (203,5) | OnCreate 未建（IMG 有节点） | unresolved |
  - ⚠️ Y-25/X-49 这种系统性偏移很像父容器原点差（IDA 立即数可能是相对父控件，当前是相对窗口），不能盲目改。且当前坐标源自截帧——**按截图来源端纪律，须先确认那张"学院.png"是否本端截图**，再决定是否回校 Angel 立即数。不裁决不改。

### ② 组队 PARTY — closed（功能/布局/页签顺序全对齐 083）
- 创建/邀请/离开/设置：`UIUserList.cpp:908-960` → PartyCreate/Invite/Leave/Expel-or-Deny 包；Angel `CUIParty` OnInvite@0x90e13d/OnKick@0x90e236/OnChangeBoss@0x90e41a 逐条对上。
- 五页签顺序 FRIEND=0/PARTY=1/GUILD=2/UNION=3/BLACKLIST=4：IDA 硬证据 Angel `SetButton@0x91e073` 按索引启用 11/9/12/11/2 钮组；当前 party_btns 9 钮(`:1734-1744`)、guild 12 钮(`:1796-1810`)精确对位。
- 成员行/血条：`draw_party_tab` `:2171-2249`（在线 3 行 Y106/离线 5 行 Y187、GaugeBar 63px、血条内嵌不拆窗）；Angel `CTabParty::Draw@0x90bddb` + `CUIPartyHP::Create@0x91f934`。
- P2 死绑定（无害）：`:150-153 try_btn(BtPartyMake/BtPartyInvite/BtPartyOut/BtPartySettings)` live 无这些节点（真名 BtCreate/BtInvite/BtWithdraw），恒落空；真正生效的是 `:1734-1746 bind_runtime_assets`。按钮仍正常显示，仅冗余死代码，未真机前不列必修。

### ③ 家族/公会 GUILD — closed（12 钮语义/坐标/等级标注一致）
- 12 钮 `UIUserList.cpp:1031-1157`：Btnotice→GuildNotice(0x10)、Invite/Withdraw/Kick/Who/Whisper/RankUp/Down/PartyInvite/Info/Chat(/g)/BBS 全部包语义对齐 Angel `CTabGuild::Draw@0x90f17c`+OnKick@0x9112c0。
- 灰显 `:433-455 set_guild_buttons`（未入会整组 DISABLED、Btnotice 常亮）对位 Angel SetButton@0x91e073。
- 底栏 4×3 grid `:285-297`+`:1796-1811`（列 6/77/156/226×行316/333/360，第3行首槽空）与 Angel r3 oracle 一致；`draw_guild_tab` `:641-710` 列 x=27/114/179/222。
- IMG live UserList/Guild/GuildInfo 23 子节点含 BtChange(65x18)/BtBoard/BtGuildBBS 全在位。
- P2 未接线（需真机确认）：`BT_GUILD_CHANGE` handler 存在(`:1316`)但 guild_btns 未绑 BtChange；`BT_GUILD_BOARD` 用占位名 "BtBoardX"（live 实存 BtBoard 被跳过，注释自称 oracle 该格为空）。属"多画/少接线"形态差，需真机截图确认来源端后再定。

### ④ 家族联盟 UNION — closed（内嵌页形态与原生一致；一个 P2 位置钮存疑）
- **形态纠偏**：三端 IDB **无** `CUIUnion`/`CUIGuildAlliance` 独立类——原生就是 `CUIUserList` 内嵌 `CTabGuildAlliance`（`LoadData@0x9126f4` 5 公会槽+GUILDITEM 17 字段、`CreateAllianceButton@0x91eba3`；独立职衔窗是 `CWndAllianceGrade`）。当前端 UIUserList UNION 页 + UIAllianceGrade 形态正确。若以"独立联盟窗"验收属目标设定偏差。
- 联盟高级包 Kick0x06/ChangeMaster0x07/Grade0x09/GradeName0x08 对齐 Angel 分包；职衔窗 5 段默认名 + 0x08 出站（`UIAllianceGrade.cpp:61-97/229`）。
- IMG live GuildUnion 20 子节点（backgrnd 233×304 + guildinfo0-7 + 12 钮）；当前绑定 `:1764-1788`、绘制 `:2341-2403`（ROW_Y=140/ROW_H=17/MAX_ROWS=10，列 x=27/114/179/222）。
- **lead 亲自 orange-wz 复核**：live GuildUnion 子节点确含 `BtWhere`、`Btnotice`，但**无** `BtWhereX`/`BtnoticeX`。当前 `:1782 BT_UNION_WHERE→"BtWhereX"`、`:1785 BT_UNION_NOTICE→"BtnoticeX"` 落空；公告钮靠 `:1788 bind_btn(BT_UNION_NOTICE,"Btnotice",(287,78))` 补回可用，但**"位置"钮因注释"原生不摆、不绑定"(`1771`) 实际不可见/不可点**。P2：原生联盟页是否有 Where 钮存疑（Angel r1 取证表 BtWhere 属家族页 2035），需真机/裁决，不盲改。

### ⑤ 拒绝列表 BLACKLIST — closed（本地闭环对齐）；子页签 P2 未提供控件
- 功能：`UIUserList.cpp:964-1030` 增/删（≤12 字→非自己→非重复→排序插入，容量 26，FindPlayer 代理）、`:2104-2112` 按钮态。与 Angel `CTabBlackList::OnAdd@0x919214`/`Draw@0x918a9b` 逐条对上（容量26、行高18px、SP_726/728 提示、选中色）。s9 无拉黑 opcode → 本地闭环符合红线。
- IMG live BlackList 仅 5 子节点（blacklist0/1/2 + BtAdd/BtDelete）；当前 `:1757-1762` 一一绑定，绘制 `:2251-2285`。
- **lead 亲自 orange-wz 复核**：live BlackList **无** `TapShowIndividual`/`TapShowGuild`。当前 `:258-259 try_btn` 绑这两个不存在的节点 → `BT_TAB_BLACKLIST_INDIVIDUAL/GUILD` 两个"个人/公会"子页签**功能实际未落地**（`:1619-1641 change_blacklist_tab` 代码在但无控件触发）。三端 IDA 亦无对应双子页签原生符号（Angel CTabBlackList 只有 OnAdd/Draw/MemberIDFromPoint）→ 属当前端自造节点名，原生本无此双子页签。P2：去掉死代码/文档，或补资源，不得声称已闭环。
- P3 像素差：当前 `BLACKLIST_ROW_H=17`/文本 x24 vs Angel Draw 行高18px/左+25，1px 级；截图为历史 oracle 未真机对拍，标 unresolved 像素差。

### ⑥ 怪物手册 UIMonsterBook — closed（功能/按钮/IMG 三方全对上）
- 功能（当前 747 行）：2380000+suffix→mobId（342 条无碰撞）、9 便签筛选、翻页、统计（本地复刻 collectionExp）、右 tab1 出没地/tab2 战利品/tab3 编号、5×5 格、右键封面、C/R/S 键。Angel `UpdateCheckList@0x867be6` 9 便签、`LoadCard@0x6848a6` 读 238IMG、`UpdateUI@0x862527` 右 tab 状态、`sub_86256D` 7 按钮 id+坐标逐字一致。A5 封面语义已 closed（05-mobnpc.md），不重复。
- IMG live MonsterBook：backgrnd 475×349、cardSlot 174×256、infoPage 170×231、select/cover 31×42 origin(2,40)、icon 0-7 共8、LeftTab 0-8 共9、RightTab 0-3 共4、ContextMenu 全在位；当前头注+13 节点绑定全匹配。
- P3 近似（非 bug）：`:559-561 icon[i%8]` 8 图轮播填 25 格（原生 canvas 逐卡取图，属数据适配近似）；`:392-395 HP/MP "???"` 本端无 Mob 数值源，有据预留。

## 需用户裁决项汇总
1. **UIFamily 按钮坐标**：按 Angel IDA 立即数回校，还是保持截帧口径？（须先确认"学院.png"来源端是否本端）
2. **联盟页"位置"钮**：原生是否有？当前有意不摆，是否补绑 `BtWhere`？
3. **拒绝列表个人/公会子页签**：原生无此双子页签，是否删除死代码？
4. **公会 BtChange/BtBoard**：是否需要接线（真机确认可见性）？

## 用户复核后的落地（2026-11-24 17:40）

用户明确四点：①不确定的当前端截图就自己起端截；②083 原生素材应都在；③拒绝列表是共用 UI 的一个页签、MinMS 也无子页签逻辑；④提供的 8 张为正确端（083 原生）截图，可对照，正确端目录 `C:\Users\11036\Desktop\正确客户端截图`。

### 已确认并修复
- **拒绝列表自造子页签删除（P2 → FIXED）**：正确端截图 `拒绝列表框.png`（310×391）确认原生只有「拒绝列表 0/26」标题 + `名字` 列 + `none` + 底部增加/删除两钮，**无「个人/公会」子页签**；MinMS `UIUserList.h:28-34` 五 Tab 亦无子页签。删除当前端自造死代码：
  - `UIUserList.cpp`: try_btn(TapShowIndividual/TapShowGuild) → 注释替换；deactivate 两行删；button_pressed case(:865-868) 删；set_act 两组(:1543-1544/:1550-1551) 删；`change_blacklist_tab()` 整个函数(:1619-1641) 删。
  - `UIUserList.h`: `change_blacklist_tab` 声明、`BT_TAB_BLACKLIST_INDIVIDUAL/GUILD` 两枚举、`blacklist_tab` 成员删。
  - 构建 EXITCODE=0/GATE OK，无悬空引用。live 17:40:48 / SHA `5D9220D6EB797B6DDFFD877E4D50362EB11037B60FDA07330DBCCE62A5EF022D`，归档 `build-uiuserlist-cleanup-20261124-1740/`。

### 截图来源端与证据口径
- 用户提供的 8 张确认是**正确端 083 原生**（作布局基准），不作当前端验收证据。
- 正确端截图 227×392 vs IMG `Family/backgrnd` 实测 224×392——3px 差是窗口标题栏/边框，非素材差；当前 `UIFamily.cpp:85 dimension(224,392)` 正确，不改。orange-wz 实测同时确认 MonsterBook/backgrnd 475×349、cardSlot 174×256、UserList/Party/party0 281×27 与代码一致。
- 正确端 `勋章框.png` 5 页签 基本/职业/一般/挑战/活动（UIMedal 页签语义，另窗）。

### 当前端真机截图：本轮阻塞（如实声明）
- 启动客户端失败：新 exe（17:40 前 16:22 版）与 15:38 旧归档 exe **两版都崩**，WER `0xc0000374`/`0xc0000005`，均在播放 Title BGM 后退窗；换 admin→xiaoye 账号、`SDL_AUDIODRIVER=dummy` 均无效 → 与账号/本轮代码无关。
- 根因：5 只 MapleStory 僵尸属 **Session 1**（11/17–11/22 遗留），`taskkill /F`/`Stop-Process` 全部 Access denied（不同登录会话），持有共享资源使新实例必崩。桌面 computer-use 未启用（windows-mcp computer use OFF）也无法人工接管截图。
- 结论：**当前端截图本轮拿不到，不拿正确端截图冒充当前端验收**（红线：证据错配即造假）。配置已恢复 admin，live SHA 已核对。

### 待用户环境恢复后再验（真机）
学院 8 钮坐标两套源冲突（BtLeft/Right Y-25、BtPrecept X-49/Y+21）、联盟"位置"钮是否该摆、公会 BtChange/BtBoard 接线——均需能起端后对拍确认，不盲改。

## 声明
全部静态源码 + 三端 IDA + orange-wz live 节点实证；删死代码已构建部署；真机发包/当前端截图未验。截图来源端已确认：用户提供的是正确端基准。
