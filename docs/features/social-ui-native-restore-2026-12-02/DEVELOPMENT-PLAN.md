# 五窗发包 + 个人情报 按083原生还原 · 完整开发文档（2026-12-02）

## 方法论
用户授权"全部按原生083客户端还原"。严格：IDA083+orange-wz(autoParse:true)+源码取证 → 完整文档 → 逐项实现 → 服务端只编译打包(用户启停) → 客户端全量构建部署SHA核对 → 真机清单。禁止想象开发。

## 需求来源
DEEP-AUDIT-RESULT.md（五窗发包误判W-3~W-6 + 个人情报缺口）。

## 一、五窗发包误判还原（4项）
| # | 当前 | 原生083 | 改法方向 | 子代理 |
|---|---|---|---|---|
| W-3 | BT_FRIEND_MOD→加好友包 | OnModify@0x90a1f6→SendSetFriendMsg(改备注) | 待定：需确认s9有无改备注协议 | userlist-packet-native-plan |
| W-4 | BT_FRIEND_MESSAGE→密语 | OnSendMemo@0x90aa2c→现金留言包 | 待定：需确认s9有无留言协议 | 同上 |
| W-5 | BtDelete→删好友包 | sub_90A303含"Group will be deleted"疑删组 | 待二次核验 | 同上 |
| W-6 | BT_FRIEND_CHAT→UIMessenger | sub_90A8DC→sub_851F49建交谈请求 | 待定：确认本端有无对应包 | 同上 |

## 二、个人情报缺口还原（按可修性分类）
### 数据已就绪、纯客户端可补
- 宠物equipItemid渲染：数据CharInfoHandler:64已解析、成员UICharInfo.h:42已有，未draw → 补draw（节点+坐标待子代理）
- married驱动Marry图标：数据h:68已有、update_extras:904接收但只进medal_text:909 → 补Marry图标draw（SP_2577/2578，节点待子代理）

### 需服务端数据字段（ReqLv）
- ReqLv需求等级标签：原生SP_2564_REQLV@Draw，s9 getCharInfo(PacketCreator.java:1296)未下发 → 双端改（服务端加字段+客户端解析+draw）

### UI/逻辑缺（部分纯客户端）
- BtPresent礼物/BtMeso/注册删除搜索三件套/BtBookHide|Show手册按钮/Hide态按钮/bossPetCrown皇冠 → 逐项按原生OnCreate是否真创建决定（残留不创建的不做）

## 三、实现纪律
- 绑定节点必须orange-wz autoParse:true实证存在（autoParse=false假报不存在）
- WZ节点只用list_children/search_node精确查，不用get_node_tree_json(maxDepth)
- 服务端只在feature/integration_client分支编译打包，不启动/重启（用户负责）
- 客户端一律全量Rebuild

## ★ 三路取证翻案汇总（2026-12-02）
1. **五窗发包（userlist-packet-native-plan，报告 PACKET-NATIVE-PLAN.md）**：原审计"W-3/W-4需补服务端协议"是误判——s9服务端全部已支持（BuddylistModifyHandler mode1改组/UseCashItemHandler 509留言/MessengerHandler mode3/opcode 0x82/0x4F/0x7A全对齐）。四项可落地：
   - W-6[最低风险] BT_FRIEND_CHAT→try_create_room+MessengerInvitePacket(选中好友名)（MessengerPackets.h:34现成）
   - W-3 BT_FRIEND_MOD→UIEnterString输入新备注→BuddyAddPacket(name,group)（BuddyPackets.h:29现成）
   - W-5 BuddyDeletePacket发包本身正确；补"选中组名→遍历同组成员批量0x82+3"分支（默认组禁删+UIYesNo）
   - W-4 BT_FRIEND_MESSAGE→查CASH 509道具→两次UIEnterString→新增UseMemoPacket(0x4F+short+int+str+str)客户端类
   - 建议顺序 W-6→W-3→W-5→W-4。输入UI UIEnterString/UIYesNo现成。
2. **个人情报UI（charinfo-ui-native-plan，报告 CHARINFO-NATIVE-FORENSICS.md）**：缺口分两类——
   - A类真功能(083 SP引用)：bossPetCrown(SP_4682)/ReqLv(SP_2564)/Marry(SP_2577/2578)/Hide|Show toggle。其中3项纯客户端可补（皇冠/Marry图标/宠物equipItemid渲染，数据已在UICharInfo），坐标需真机校准。
   - B类残留节点(WZ有原生零引用)：BtPresent/BtMeso/注册删除搜索/BtBookHide|Show/BtExceptionHide——原生无ID/handler/SP，**不做**（补=制造083没有的按钮）。
   - 不可客户端还原：ReqLv需服务端字段。

### 数据字段取证（charinfo-data-native-plan）
- **ReqLv重大纠偏**：原生CHAR_INFO包**没有reqLv字段**（PacketCreator.charInfo:3177 / Angel OnCharacterInfo@0xa2370b逐字段核对）。SP_2564_REQLV是"需求等级"文字标签画布(31x10)，宠物需求等级由客户端本地算/模板带出，不走服务端包。→ 服务端零改动；要还原只能客户端本地算(reqLevel查ItemData)，坐标需真机校准，本轮未做（避免瞎写）。
- married(:3184)/宠物equipItemid(:3211)双端已发已解析，纯客户端draw即可。

## 实现结果（2026-12-02，SHA `3868038e` 已部署+实时核对）
### 五窗发包（按原生083还原，全部纯客户端，服务端零改）
- ✅ W-6：BT_FRIEND_CHAT→open_window_gated<UIMessenger>+try_create_room()+MessengerInvitePacket(选中好友名)（UIUserList.cpp:1346，新增MessengerPackets.h include）
- ✅ W-3：BT_FRIEND_MOD摘出独立case→UIEnterString(新分组名)→BuddyAddPacket(选中好友name,group)=原生mode1改备注逐字节同构（:1338区）
- ✅ W-4：BT_FRIEND_MESSAGE摘出独立case→遍历CASH背包找509道具→两次UIEnterString(收件人/内容)→新增UseMemoPacket(0x4F+slot+id+to+msg)（CashItemPackets.h，UIUserList.cpp:1373区，locale加memo_to/msg）
- ❌ W-5：判定"架构差异无功能缺失"不改——当前端好友列表用active_group做筛选，无"选中组名行"概念，原生删组分支不可达；且原生删组本质=遍历成员逐个发0x82+3(删好友)，当前端BuddyDeletePacket已发mode3，功能实质等价。
- 翻案：原审计"W-3/W-4需补服务端协议"是误判——s9 BuddylistModifyHandler/UseCashItemHandler(509)/MessengerHandler全支持，opcode 0x82/0x4F/0x7A全对齐，零服务端改动。

### 个人情报（按原生083还原）
- ✅ 宠物equipItemid渲染：draw_pet_panel:1071后加ItemData::get(equipItemid).get_icon叠在宠物icon右下(62,232)
- ✅ Marry结婚图标：h加Texture marry_married/unmarried+boss_pet_crown，构造绑UserInfo/Marry/{married,unmarried}/0+bossPetCrown，draw按full_data.married二选一画(212,150)
- ✅ bossPetCrown皇冠：叠在角色头像上方(63,118)
- ❌ B类7项不改（BtPresent/BtMeso/注册删除搜索/BtBookHide|Show/BtExceptionHide）——原生083 SP零引用、无button ID、无发包，是IMG残留，补=制造原生没有的按钮（同家族5tab翻案范式）
- ❌ ReqLv不做（原生无包字段，需客户端本地算+真机坐标校准，避免瞎写）

## 真机清单
1. 五窗：点好友"修改备注"→输入新组名发改备注包(非加好友)；"留言"→两次输入→现金留言；"聊天"→建房+邀请选中好友；按钮位置对齐。
2. 个人情报：宠物装备icon叠在宠物图标右下；结婚图标(已婚/未婚)显示；皇冠叠在头像上方。
3. 坐标(皇冠/Marry/宠物装备/页签文字)为估值需真机校准，不符告诉我具体偏移。
4. 真机未点测，不宣称已修复。

## 状态
- [x] 发包原生方案
- [x] 个人情报UI原生方案
- [x] 数据字段原生方案
- [x] 按原生实现（W-6/W-3/W-4 + 个人情报A类3项）
- [x] 全量构建SHA 3868038e + 部署live核对
- [ ] 真机校准坐标 + 点测（用户）
- [ ] 完整缺口台账定稿（填原生坐标/节点/发包细节）
- [ ] 实现
- [ ] 全量构建部署SHA核对 + 真机清单
