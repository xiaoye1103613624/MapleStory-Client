# 五窗 + 个人情报 深度复查结果（2026-12-02）

## 缘起
用户质疑"五窗是不是还有其它UI/功能判断错了"（类比页签误用纯文字图）+ "个人情报相关UI和逻辑是否都实现了"。三路并行只读取证（资源/IDA逻辑/布局）+ 个人情报全链路取证。全程 IDA 13337 + orange-wz 10012（autoParse:true）+ 源码，真机未验。

## 一、五窗（UIUserList）复查结论

### ✅ 全对（前面修复无残留）
- 按钮坐标：好友11/组队9/家族12/联盟11/黑名单2 与 Angel OnCreate@0x919b73 立即数逐条对齐，上轮 -4偏移/guild_grid 修复无残留
- 资源节点：页签Tab0/Tab1底板修复正确（与背包/技能书/商城4范式一致）；friend0/party0/guildinfo0/blacklist0 各页专属281×27横幅引用正确
- 布局：5张当前端截图逐组件对齐代码——计数全WHITE、格式区分正确(组队0/0、拒绝0/26无括号、家族/联盟[0/0])、列头四列齐全、空态对、底部黄块正确识别为按钮

### ❌ 发包语义硬误判3处（新发现：前面只对坐标/资源，没对handler语义）
（证据：CUIUserList::OnButtonClicked@0x91cf4f ID→handler分派表）
| # | 当前代码 | 原生实际 | 可修性 |
|---|---|---|---|
| W-3[高] | BT_FRIEND_MOD→BuddyAddPacket(加好友) | OnModify@0x90a1f6→SendSetFriendMsg(改备注) | ⚠️ s9无改备注opcode（BUDDYLIST_MODIFY只add/accept/delete）|
| W-4[中] | BT_FRIEND_MESSAGE→set_whisper_target(密语) | OnSendMemo@0x90aa2c→现金留言包 | ⚠️ s9无ConsumeCashItem留言handler |
| W-6[中] | BT_FRIEND_CHAT→开UIMessenger | sub_90A8DC→sub_851F49(建交谈请求) | ✅ 纯前端可修（需确认本端有无对应包）|
| W-5[待确认] | BtDelete→BuddyDeletePacket | sub_90A303含"Group will be deleted"疑删组 | 需二次核验 |
| W-1[数据缺失] | blocked恒false→UnBlock死代码 | IsGroupBlocked真实判定@0x91dcce | s9无block位，非纯逻辑错 |
| W-2[增强] | 家族/联盟rank权限门控 | SetButton@0x91e073只按页签整组enable | 刻意增强非错误 |

## 二、个人情报（UICharInfo）复查结论

### ✅ 四个大UI全闭环（用户点名核心功能）
- 装备(backgrnd4)：BtItem→show_subpanel/tooltip，equips数据链全 ✅
- 宠物(backgrnd2+BtPet1/2/3)：tab切换+data+draw全 ✅
- 坐骑(backgrnd5)：BtTamingShow→draw_mount_panel+mount数据 ✅
- 排除道具(backgrnd6)：BtExceptionShow→draw_exclude_panel，PET_EXCEPTION_LIST链路全 ✅
- 主窗/人气±/家族/好友/私聊/交易/查找/换装 发包全齐

### ❌ 缺口（节点存在但本端未实现）
【UI缺】BtPresent礼物/BtMeso/注册删除搜索三件套(BtRegister/BtDelete/BtSearch)/BtBookHide|Show(手册按钮,逻辑靠快捷键O)/所有Hide态按钮/BtMeso/bossPetCrown皇冠/Marry结婚图标/ReqLv需求等级标签
【逻辑缺】结婚状态展示(married只进小字未驱动Marry图标)/Hide|Show toggle(本端靠active_panel非原生按钮态)/礼物注册删除搜索无handler
【发包缺】礼物/注册/删除/搜索/Meso 对应原生发包全无（本轮未一手钉死opcode）
【数据缺】宠物equipItemid解析未渲染/married未驱动图标/ReqLv服务端包未解析

### 原生锚点（IDA）
CUIUserInfo::OnButtonClicked@0x8FF5B0 / SetLayer@0x8FF880 / SetState@0x8FF800；button ID 1000关闭/2000-2001子窗toggle/2002组队/2003交易/2004-2005人气/2007-2015子窗与宠物tab/2016家族。原生SP_4682_BOSSPETCROWN/SP_2564_REQLV/SP_2577-2578_MARRY 均确认使用。服务端有 wishlist(CashOperationHandler)/giftItemToSpouse(WeddingHandler)。

## 三、工具陷阱教训（已入库）
orange-wz 传 autoParse=false 对存在节点假报"不存在"——前面多次MISS判断作废。判存在性只用 list_children+search_node+autoParse:true，不用 get_node_tree_json(maxDepth)。

## 四、待用户拍板（不擅自补服务端/协议）
1. W-6 纯前端修法（建交谈请求）——要不要做？
2. W-3/W-4 协议缺口（改备注/现金留言）——要不要授权补服务端协议？（仍只编译打包，用户启停）
3. W-5 二次核验sub_90A303——要不要查？
4. 个人情报 UI缺的小组件（礼物/皇冠/结婚图标/ReqLv/手册按钮/Hide态）——哪些要按原生补？（部分需服务端数据字段）
5. 五个大UI已闭环，本轮不动。

## 真机边界
全部 IDA+WZ+源码静态证据，真机未点测。坐标/资源/布局类已闭环；发包/逻辑类需真机验证。
