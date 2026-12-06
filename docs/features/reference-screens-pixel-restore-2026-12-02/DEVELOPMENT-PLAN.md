# 按14张参考端截图像素级修复 · 完整开发文档（2026-12-02）

## 方法论
用户硬规矩：参考端截图=目标基准（非本端验收证据）；先取证(IDA083+orange-wz autoParse:true+源码)→完整文档→逐系统一次成型实现→客户端全量Rebuild部署SHA核对→真机清单。禁止想象开发/禁止挤牙膏。

## 14张参考端截图目标样式（逐图提取）
### 个人情报（图1-3）
- 图1(双击自己,无宠物无坐骑)：主窗 等级1/新手/人气0+两小箭头/家族/联盟，头像+名字Admin；底部按钮 骑宠灰/宠物灰/收藏/排除道具▶
- 图2(有1宠物,宠物界面关闭)：底部宠物按钮**橙色激活态**
- 图3(有1宠物,打开默认展开宠物页)：整窗板展开宠物子窗——宠物头像(小白雪人)+皇冠角标+名字，顶部3宠物tab，右侧数据(种类/等级/亲密/饱满)，底部四格值；道具子窗同时在右侧
- 用户规则：无宠物无坐骑→按钮灰；有宠物→宠物按钮激活+打开默认展开宠物页；宠物tab按实际数激活（非恒3）

### 好友（图4-6）
- 图4(增加朋友)：弹窗"请输入朋友的角色名。"=下拉框(Default Group)+输入框+确定/取消（非纯文本输入）
- 图5(增加群)：独立窗"GROUP"=编辑群输入框+现有朋友列表(名字/所属群)+确认/取消
- 图6(在线可见)：点后变"全部可见"黄底=toggle态

### 聊天窗（图7-10）
- 图7展开：tab"聊天窗"+角色头像+"清惠"tab+文本区(帮助/招待/q)+输入框+ENTER+右上3按钮
- 图8最小化：只剩标题栏+单行tab
- 图10最最小化：只剩标题条+3按钮
- 图9：鼠标在聊天框区显示滑动，可滑动查看历史

### 勋章（图11）
- 挑战tab：左侧"可以获得的称号(1)"列表+右侧详情(NPC立绘/任务名/说明)+底部"进行挑战"(激活)/"取消"

### 怪物手册（图12-14）
- 图12默认页：红勋章图标+数字1，中间统计标签(等级/总卡片/特殊/一般/书签)值0，右页星座水印，**无搜索框**
- 图13红标签页：左页卡片网格(灰阶占位+选中高亮)+**顶部搜索框**，右页"蜗牛"详情+HP/MP???，底部翻页，右标签(基本情报/详细信息/战利品/出现地区)
- 图14橙标签页(蝙蝠)：搜索框输入"蝙蝠"+搜索按钮+匹配卡片高亮标注，右页详情，底部翻页

## 追加需求（用户 2026-12-02 23:xx，参考端截图/视频，非本端验收证据）
- 悄悄话候选词（图caf48b...）：参考端输入中文显示候选词列表，当前端不行。
- 组队搜索（图93de53...）：点"开始搜索"提示"不是队长"。
- 整套商城（视频 C:/Users/11036/Desktop/正确客户端截图/商城视频.mp4 + 商城.png/商城界面.png/商城首页.png/商城已购买道具.png）：完整像素级复原。

### 悄悄话IME根因（已查证，行号级）
- 当前端**已支持IME**：Textfield.cpp:38/75 预编辑文字+下划线、Textfield.h:48/70/74 UTF-8+IMM；Window.cpp:967/975 SDL_StartTextInput；UI.cpp:676 send_text UTF-8。
- **根因=缺 SDL_SetTextInputRect**：全库业务代码零调用（grep仅SDL3头文件SDL_keyboard.h:536/558有定义）。SDL3 Windows 下不设置输入区域→IME候选框位置错/被全屏GL遮挡/不显示。参考端原生Angel用DX+Windows原生IME候选框正常。
- 改法：focus Textfield时 `SDL_SetTextInputRect(glwnd,&rect)`，rect=输入框屏幕坐标（需把Textfield屏幕坐标从UI传给Window）。标准SDL IME集成，非像素问题是API缺失。

### 好友系统（px-buddy-audit，已回）
三项缺口=有原生逻辑+WZ节点、本端没接上：
- 加好友弹窗：参考端combo选组(Default Group)+输入框。当前端:1045组硬编码(预选目标绕过弹窗)/:1049 UIEnterString纯文本/:1051再硬编码。原生CUtilDlg::SetUtilDlg(1002,SP_711)@sub_909FCA + 组combo(sub_A3FC85取组数组/AddItem)。WZ Popup/AddFriend=266×141 origin(133,70)。本端有MapleComboBox(IO/Components/MapleComboBox.h:23)可复用。改法：新增UIAddFriendDlg(底板Popup/AddFriend+MapleComboBox+Textfield+确定/取消)，确定→BuddyAddPacket(name,选中组)。
- 建群GROUP窗：参考端独立窗(编辑群+现有朋友双列+确认/取消)。当前端:1057-1066 UIEnterString→set_active_group(纯本地筛选不发包)。原生CUIFriendGroup::OnOK@0x80f93e/ctor sub_80EE78，WZ GroupMod/backgrnd=268×364+BtOk/BtCancel四态60×18。原生建组=SendSetFriendMsg隐式创建(与s9无独立opcode一致，可闭环)。改法：新增CUIGroupDlg独立窗+成员列表+确定后对每个好友发BuddyAddPacket(name,group)(复用W-3同构发包)。
- 在线可见toggle：参考端点后黄底"全部可见"。当前端:1332-1337只change_friend_tab改列表过滤，按钮贴图不切换；:1904只绑BtShowOnline，BtShowAll闲置(:1905-1906误判残留)。原生CTabFriend::OnButtonClicked@0x91cf4f case0x7F7/0x809两态两按钮toggle。WZ+sprite目视：BtShowOnline=黄底"在线可见"、BtShowAll=黄底"全部可见"各74×18四态。改法：绑BT_FRIEND_SHOW_ALL→BtShowAll@(232,81)，按friend_tab二选一显隐(active)，:2148不要强制NORMAL覆盖态。

## 逐系统行号级缺口台账

### 勋章挑战页 + 怪物手册（px-medal-book-audit，已回）
**勋章挑战页 UIMedal.cpp（active_tab==3）**：
- 已有：列表(e.category==2过滤:399-405,单行名+状态:434-445)、详情文本(open_detail:232-268)、obtainable近似原生IsStateButton(:350-365)
- 缺口1[高] 进行挑战按钮+接任务发包全缺：Buttons枚举只有BtClose/BtOK(UIMedal.h:52-55)，BtOK只close_detail(:652-654)，无发包。原生CUIMedalQuestInfo::OnMouseButton@0x841678：IsStateButton真+msg513→发包 v14=tab+4*row+3000或+4000。
- 缺口2 BtGiveup资源未绑：WZ Title/BtGiveup有4态帧(normal/pressed/disabled/mouseOver)，当前端只绑Title/BtOK(:164-165)，参考端"取消"钮本端没有。原生OnCreate@0x84056b建钮id2000@(1,4,24,300)/id2001@(1,3,239,48)。
- 缺口3 NPC立绘空实现：load_npc_portrait(:226-230)注释"nlnx无nl::nx::npc根"防御跳过。参考端图11有NPC立绘，本端画不出（若无资源根只能占位）。
- 改法：Buttons增BtChallenge/BtGiveup+绑WZ节点+按原生坐标落位；详情按active_tab/row算opcode接任务；按钮按状态(可获得/挑战中激活,已获得禁用)对齐IsStateButton+disabled帧。发包前查本端有无QuestRequestPacket。

**怪物手册 UIMonsterBook.cpp**：
- 已有：分页完整(page_count:345/page_cards:538-554/4箭头:168-183/边界禁用:354-366/page_label:410/滚轮:864-867)、搜索跳转+选中(search_field:120-122/do_search:509-536精确+子串/选中高亮:680-681)、真图标iconRaw+数字+奖牌+坐标修复(前面已修)
- 缺口1[确定] 搜索框无条件绘制：draw():605无条件search_field.draw(0,0)、update():710无条件同步bounds、send_cursor():774无条件优先命中——默认统计页(book_stats_mode=selected<0&&active_note<0&&active_infotab==0:610)也显示搜索框。原生sub_863C49有"按页状态显隐控件"机制(v2==9隐藏)——这是"默认页无搜索"原生依据。改法：draw/update/send_cursor三处加search_visible门控。
- 缺口2[待确认] 两组翻页语义未拆：本端4箭头都绑page_cards()，原生sub_862009 case2001/2002=card_page±1、case2003/2004=另一维翻页(CUI_MONSTERBOOK两组)。需确认本端数据模型有无第二维。
- 非缺口：参考端图14"高亮标注"=选中卡高亮(原生只单卡GetCard，无批量标注证据)，本端已具备。

### 聊天窗三态（px-chat-audit，已回）——重大纠偏
- **截图图7/8/10是 CUIMessenger 房间窗三态，不是 UIChatBar！** 两套三态同名不同物，按UIChatBar改会修错控件。
- 当前端 UIMessenger.h/.cpp 只有open/close两态，**无 state 字段、无三态循环、无最小化/折叠**——净缺失。
- 原生 CUIMessenger::OnButtonClicked@0x84e607：BtMin→state-1/BtMax→state+1/%3循环；SetState@0x84eb68写this+27；SetLayer@0x850264三态背景 state0=295×364(图7展开)/state1=392×240(图8最小化)/state2=184×22(图10最最小化)；SetCtrl@0x8505e2三钮Close/Min/Max坐标随state变(state0隐Max/state2隐Min)，输入槽(9,318,207×15)只在state0。
- mouseover滑动=原生 CCtrlScrollBar id1006(state0 y148 h154/state1 y55 h125)，当前端UIMessenger无slider无send_scroll。
- 像素缺口：BtEnter当前(247,322) vs 原生(249,317)差(-2,+5)；缺BtMin/BtMax两钮+state联动显隐；最小化/最最小化整态缺失。
- 改法：UIMessenger.h增state+BtMin/BtMax；SetState重设backgrnd/三钮x/输入槽显隐/滚动条；OnButtonClicked对齐%3循环；send_cursor/send_scroll增滚动。SP_1862/SP_1863切片存在性需orange-wz逐节点核对先。
- UIChatBar.chat_type 1/2/3(SetChatType)是信息栏，已实现，不动。

### 个人情报（px-charinfo-audit，已回）——5项缺口
- 缺口1[默认页] 目标：有宠→默认展开宠物子窗。当前端 h:114 active_panel=NONE恒初值、cpp:268构造仅发包无决策、:485-489点BtPet才展开。原生SetMultiPetInfo@0x903ce7末尾`return SetState(this,1)`——收到宠物包无条件进宠物页。改法：update_full(:959)末尾若!pets.empty()&&active_panel==NONE→active_panel=PET。
- 缺口2[按钮灰] 目标：无宠/无坐骑→骑宠/宠物灰。当前端cpp:130-131"不再强制DISABLED"恒亮。WZ BtPetShow/Hide/BtTamingShow/Hide均有四态帧。原生sub_8FFE3B@0x8ffe3b按state切Show/Hide+enabled判据(v70=看自己&&本地宠物数!=0)。改法：update_full按pets.size()/mount.id set_state，按state切Show/Hide并重排y(v95=state0→177/1→378/2→340/3→382)。
- 缺口3[tab数] 目标：只激活实际拥有数。当前端cpp:105-111恒建3tab、:289-297全画、:491-499点击无守卫。原生sub_8FFE3B恒建3 BtPetD但只enable this+446数组非空槽。改法：draw跳过i>=pets.size()的tab或DISABLED；button_pressed加index<pets.size()守卫。
- 缺口4[双窗并存] 目标：宠物展开时道具子窗同时显示。当前端show_right_window(:947)定义后**从未调用**→item_enabled恒false→道具浮层永不显示。原生OnCreate@0x8ff1ae用独立CUIWnd子对象并存(Detail/WishList)。改法：CHAR_INFO道具数据到达时置item_enabled=true，与show_subpanel(ITEM)互斥语义分开。
- 缺口5[像素坐标] WZ实测backgrnd275×199/宠275×399/骑275×361等；IDA SetLayer@0x8ff863 state0=275×199/state1=275×400/state2=275×362/state3=275×404。原生按钮：骑宠(5,177)/宠物(93,177)/收藏(145,177)/排除(199,177)/pet tab x=168+34i,y=177；当前端骑宠(5,173)/宠物(93,173)/收藏(147,173)/排除(198,173)/tab x=183+34i,y=192——**y差4px、收藏x差2、排除x差1、tab y差15**。改法：按原生坐标重排。

### 商城（px-cashshop-audit，已回）——主体已闭环，5个真缺口
已闭环(不重复报)：顶部9tab/二级分类/商品网格2×5三钮/角标CSEffect有意关闭/热销榜1-5/三币种余额/购买确认链+状态机/试穿沙盒/背包tab横排+数字分页+扩栏+号(11-30已修)/购物车本地语义。
真缺口(按ROI)：
- P0 赠礼birthday/msg写死：cpp:1032/:1273 写死birthday=0,msg=""→s9 CashOperationHandler.java:201/205静默丢弃。需接生日输入或服务端确认可用值。
- P1 底部"首页"按钮语义错：参考端第三个小圆钮=首页(menu_index=0回全量目录)，当前端BtCoupon接优惠券(cpp:765-801)；CSStatus无BtWish/BtMileage/BtHelp节点→心愿/里程/帮助3钮构造静默跳过，仅快捷键W/M/K可用。改法：BtCoupon改BtHome或新增独立钮。
- P2 搜索面板降级：WZ CSItemSearch/PopUp(265×135)/PopUp1(264×274带BtCancel/Scroll)/BtAllItem/BtBuy/Price档位全未接，当前仅SoftKey文本子串过滤(cpp:858-873/1906-1914)。
- P2 PreviewOnOff贴图未接：WZ Base/PreviewOnOff/On(230×226)/Off(35×21)存在，构造未读，只用Base/Tab三钮。
- P2 CSList/BtRemove(37×19)未接：购物车页移除钮缺，靠再点BtReserve toggle。
- 待真机确认：热销榜点击行为(当前只tooltip无跳页/购买)、二级分类颜色字体、试穿观感。
- 独立窗商城UIWindowCashShop自成闭环(方案C)，与参考端主窗是两套并存，保留协议即可。

### 组队搜索"不是队长"（px-partysearch-audit，已回）
- 根因=原生客户端前置校验，非服务端下发。Angel TabPartySearch::StartSearch@0x8791c7：无队伍或自己非leader→SP_323"你不是队伍的队长"→CUtilDlg::Notice弹窗。服务端PartySearchStartHandler.java:65-68只静默return(且漏enableActions→本端可能卡"搜索中")。
- 本端UIPartySearch.cpp start_search:175-184无leader判断直接发包，locale无该文案。
- 改法：start_search/BtStart:337-339/S键:272-273统一守卫，复用UIUserList.cpp:1507 is_leader口径，非队长显示提示+return不发包不set_searching。
- 像素缺口：Start x原生5/本端18(+13)、Pause原生73/本端130、Stop原生141/本端74(Stop/Pause互换)、按钮y原生-34/本端-36(-2)、间距68 vs 56重叠7px、复选框25(原生)/26(本端)、复选框贴图12×12 vs 16×16。改法按IDA/WZ坐标重排。注：参考端7职业截图非本端验收证据，25/26职业数属版本差需owner拍板，不据截图改。

## 实现进度（2026-12-03 第六批，SHA `f7ecf246`，live核对一致）
- ✅ 个人情报按钮坐标：按IDA sub_8FFE3B原生值——骑宠(5,177)/宠物(93,177)/收藏(145,177)/排除(199,177)/pet tab y=190(原生槽177+origin13)。原(5,173)/(93,173)/(147,173)/(198,173)/192。
- 商城搜索面板/移除钮：IDA查证 Angel CCashShop 67个函数**无OnSearch/SearchItem/RemoveCart handler**——CSItemSearch/PopUp/BtAllItem/Price、CSList/BtRemove 均为WZ残留节点，原生不用（同"节点存在≠原生使用"范式）。当前端SoftKey本地搜索+再点toggle移除是合理实现，不盲接残留。真机未验。
- 商城首页钮：BtCoupon是当前WZ原生第三钮(优惠券)，参考端"首页"属另一套WZ——卡用户拍板，未动。

## 实现进度（2026-12-03 第四/五批）
### 已实现+部署（SHA `004dbdc6`，live核对一致，全量Rebuild）
- ✅ Messenger mouseover历史滑动：UIMessenger加send_scroll+chat_scroll偏移，滚轮3行/格回溯，新消息贴底（原生CCtrlScrollBar id1006）。
- ✅ 加好友弹窗（图4）：复用UIWhisperTargetDlg加open_addfriend模式——combo候选=好友分组(去重+Default Group)、输入框=角色名(点组不覆盖)、确定→BuddyAddPacket(角色名,选中组)；BT_FRIEND_ADD改恒弹窗(原生case 0x7DA CUtilDlg1002)。
- ✅ GROUP窗（图5）：新建UIGroupDlg(Type GROUPDLG)——GroupMod/backgrnd 268×364+编辑群Textfield+现有好友双列(名字/所属群,点击多选)+BtOk/BtCancel四态；确认对选中好友逐个BuddyAddPacket(name,group)(原生隐式建组)。BT_FRIEND_ADD_GROUP改开此窗。
- 部署批次追加：78a691ec(滑动)/9bcd8178(加好友弹窗)/004dbdc6(GROUP窗)，均live核对一致。

### 剩余未实现
- 商城：搜索面板(PopUp/PopUp1/BtAllItem/Price档位)、PreviewOnOff(需真机确认是否与已接Tab重复)、CSList/BtRemove移除钮、首页钮语义(卡用户拍板：本端BtCoupon vs 参考端首页)。
- 个人情报按钮坐标(需真机截图校准)。

## 实现进度（2026-12-03 第三批，SHA `8894f2b7`，live核对一致）
- ✅ Messenger三态窗：UIMessenger加state+BtMin/BtMax(Basic.img 248/262,6)+set_state(295×364/295×240/184×22,三钮显隐位按原生SetCtrl x276/166,248/138,262/152)+draw三态背景分支+内容仅state0显示+按钮%3循环(原生0x84e607)。三态底板WZ实测backgrnd295×364/backgrnd2 295×240/backgrnd3 184×22。
- ✅ 商城赠礼P0：服务端CashOperationHandler.java:201 message.isEmpty()→静默丢弃，旧msg=""使所有礼物被拒。改为输入收件人后再输留言(msg非空≤73)，birthday保持0。
- ❌ 商城首页钮：BtCoupon是当前WZ原生第三钮(优惠券功能)，参考端"首页"是另一套WZ——改它偏离本端原生且破坏优惠券，未动，需用户确认取舍。
- 部署批次SHA：2b84b401/68b81914/cfe99474/fc9afb92/8894f2b7 均live核对一致。

### 剩余未实现（后续round）
- 好友：加好友弹窗(Popup/AddFriend 266×141+MapleComboBox)、GROUP独立窗(GroupMod 268×364)——新建UI类。
- 商城：搜索面板(PopUp/BtAllItem/Price档位)、PreviewOnOff(需真机确认是否与已接Tab重复)、CSList/BtRemove移除钮。
- 个人情报坐标(需真机校准)。
- Messenger mouseover滑动历史(滚动条，较复杂)。

## 实现进度（2026-12-03 第一批）
### 已实现+部署（SHA `68b81914`，live实时核对一致，全量Rebuild EXIT=0）
- ✅ 手册搜索框按状态显隐：is_stats_mode()(默认统计页)时draw/update/send_cursor三处门控不显示搜索框——参考端默认页无搜索/标签页有搜索。
- ✅ 勋章挑战页：Buttons加BtOK(进行挑战)/BtGiveup(取消)+绑Title/BtGiveup四态帧+open_detail存detail_qid+button_pressed发QuestActionPacket(1接/3放弃,qid)。NPC立绘无资源根未做。
- ✅ 组队搜索：start_search开头is_leader守卫(非队长UIOk提示partysearch.not_leader+return不发包,原生SP_323客户端前置)；按钮坐标按原生Start(5)/Pause(73)/Stop(141)y-34,修正Stop/Pause互换。
- ✅ 好友在线可见toggle(前批)。

### 剩余未实现（后续round）
- Messenger三态(state+BtMin/BtMax+SetLayer显隐+滚动条)——新建较多。
- 商城5项(赠礼birthday/msg P0、首页钮语义、搜索面板、PreviewOnOff真机确认、移除钮)。
- 好友加好友弹窗(Popup/AddFriend+MapleComboBox)、GROUP独立窗——新建UI类。
- 个人情报坐标(需真机校准)。

## 实现进度（2026-12-03 第一批）
### 已实现+部署（SHA `68b81914`，live实时核对一致，全量Rebuild EXIT=0）
- ✅ IME全局修复：SDL3 `SDL_SetTextInputArea`(Window.cpp:968)+focus传bounds(UI.cpp:681,Textfield.h:46 get_bounds)——中文候选框定位，全局输入受益。
- ✅ 个人情报：默认宠物页(update_full末尾 has_pet&&NONE→PET)、按钮灰(pets/mount→BtPet/BtRide set_state)、tab数守卫(draw跳过i>=pets.size+点击守卫)、道具浮层并存(equips非空→item_enabled=true,修复show_right_window死链)。
- ✅ 好友在线可见toggle：绑BtShowAll(四态真按钮,纠正旧残留误判)+sync_show_toggle()互斥(change_friend_tab/set_page_buttons调用)。
- 附带修复并行会话中间态InventoryPackets.h漏include Audio/Audio.h(Sound未定义)。

### 未实现（待后续轮次）
- 个人情报：坐标（骑宠/宠物y 173→177、收藏x147→145、排除x198→199、tab y192→190）——原点补偿复杂需真机校准，暂缓。
- 好友：加好友弹窗(Popup/AddFriend 266×141+MapleComboBox组选择+输入框)、GROUP独立窗(GroupMod 268×364+成员列表)——需新建UI类。
- 聊天Messenger三态(state+BtMin/BtMax+setState/SetLayer+滚动条)。
- 勋章挑战发包(opcode tab+4*row+3000/4000)+BtGiveup按钮+(NPC立绘无资源根)。
- 手册搜索框按状态显隐(book_stats_mode时隐藏)。
- 商城P0-P2(赠礼/首页钮/搜索面板/PreviewOnOff/移除钮)。
- 组队搜索队长前置(SP_323)+按钮坐标(Start/Pause/Stop错位)。

### 真机未验，全部IDA+WZ+源码静态证据。

## 6路取证全部到齐，缺口台账完整。下一步：定稿实现清单→逐系统一次成型→全量构建部署SHA。

## 实现纪律
- 客户端全量Rebuild；部署后实时核对live SHA
- 节点存在≠原生使用，必须IDA确认；orange-wz autoParse:true
- 真机未验不宣称已修复

## 状态
- [x] 14张截图目标样式提取
- [ ] 4路子代理取证
- [ ] 完整缺口台账定稿
- [ ] 逐系统一次成型实现
- [ ] 全量构建部署SHA + 真机清单
