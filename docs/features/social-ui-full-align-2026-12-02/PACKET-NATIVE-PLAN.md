# 五窗4个发包误判 · 原生反编译 + 本端协议可行性 + 详细改法（2026-12-02）

> 只读取证，未改任何代码。IDA MCP 13337（`E:\MXD\反编译IDA\v83\``Angel.i64`，imagebase 0x400000，HexRays ready）+ BeiDou-Server_s9 源码 + 当前端 Net/Packets、UI 源码。**真机未点测**。
>
> 结论先行：审计报告的"3处协议缺口"里，**W-3/W-4 的"本端协议不支持"是误判**——s9 服务端已完整支持（mode1 内 `changeGroup` = 改备注；USE_CASH_ITEM itemType509 = 留言）；**W-6 客户端 Packet 类现成，纯前端可修**；**W-5 删好友发包正确，缺的是"选中组名→遍历删组"分支，无独立删组包**。四项全部无需新增服务端 opcode。

---

## 一、原生发包逐项反编译（IDA 地址级）

### W-3 改备注（OnModify@0x90a1f6 → sub_909FCA → SendSetFriendMsg@0x531021）

| 层 | 地址 | 反编译事实 |
|---|---|---|
| 入口 | 0x90a1f6 `CTabFriend::OnModify` | 选中好友（`this+2172`）非空 → GetFriendItem → `sub_909FCA`；否则选中组名（`this+2176`）→ 若等于默认组 `dword_BF11A4` 则提示 "%s cannot be changed or deleted."（`aSCannotBeChang`@0xb3c060），否则 `sub_90ADD3` |
| 输入 | 0x909FCA `sub_909FCA` | 弹 `CUtilDlg::SetUtilDlg(...,1002,...)`，提示串 `SP_711_PLEASE_ENTER_THE_NAME_OF_THE_CHARACTER_R_NYOULL_ADD_AS_A_BUDDY`；输入经 `sub_90A1D9`（=`CCtrlEdit::GetText`@0x4181c9? 实为 `?GetText@CCtrlEdit`）取出 |
| 发包 | 0x531021 `CField::SendSetFriendMsg(const char* name, int memo, int flag)` | `COutPacket(130)` → `Encode1(1)` → `EncodeStr(name)` → `EncodeStr(memo)` → `CClientSocket::SendPacket(dword_BE7914)` |

**包体（0x82=130, mode=1）**：`[01][str name][str memo/group]`
**语义钉死**：这就是"加好友/改备注"**同一个包**。服务端 `BuddylistModifyHandler.java:86-170`：mode1 读 `addName`+`group`，若 `buddylist.get(addName)` 已存在且可见 → `:168 ble.changeGroup(group)` 改分组/备注；否则才走 add。所以原生"改备注"没有独立 opcode，复用 mode1。

### W-4 现金留言（OnSendMemo@0x90aa2c → SendConsumeCashItemUseRequest@0xa0a63f）

| 层 | 地址 | 反编译事实 |
|---|---|---|
| 入口 | 0x90aa2c `CTabFriend::OnSendMemo` | 选中好友 → GetFriendItem → `CharacterData::FindCashItemSlotPosition(this, 5, &loc_4DAAD0)` 找 type5 现金道具槽；`>0` → `CWvsContext::SendConsumeCashItemUseRequest(v2, pos, &loc_4DAAD0, 0, name)`；否则 `SP_729_YOU_CAN_USE_IT_AFTER_PURCHASING_THE_MEMO` 提示 |
| 发包 | 0xa0a63f `CWvsContext::SendConsumeCashItemUseRequest` | `COutPacket(79)` (=0x4F) → `Encode2(a2=pos)` → `Encode4(a3=itemid)` → `get_consume_cash_item_type` switch 分支续写 → SendPacket |

**包体（0x4F=79）**：`[word cash_slot][dword itemid][后续 type 相关字段]`，留言类（itemId 段 509xxxx）尾部 `string to + string msg`（服务端 509 分支实证）。
**语义钉死**：留言是**现金道具消耗包**的一个 itemType 分支，非独立留言 opcode。

### W-6 建交谈（sub_90A8DC → sub_851F49 → CUIMessenger::SendInviteMsg@0x851c2e）

| 层 | 地址 | 反编译事实 |
|---|---|---|
| 入口 | 0x90a8dc `sub_90A8DC` | 选中好友且非自己 → `GetFriendItem`，`FriendItem<=1` 且 `dword_BF0F54==0` 且 `CUIMessenger::TryNew(0)!=0` → `sub_851F49()` 取单例 → `CUIMessenger::SendInviteMsg` |
| 单例 | 0x851f49 `sub_851F49` | 仅 `return dword_BF0F54;`（Messenger 对象指针 getter，**不是发包函数**） |
| 提示 | 0x851c2e `CUIMessenger::SendInviteMsg` | 取当前角色名 → `SP_806___PLEASE_ENTER_THE_USERS_NAME` → `CUIMessenger::AddChatText`（在 Messenger 窗口显示"请输入用户名"提示，**不直接发包**） |

**语义钉死**：所谓"建交谈请求"= ①`TryNew` 发 `0x7A + mode0 + messengerid=0` 建房包（当前端 `try_create_room()` 已实现）→ ②Messenger 窗口提示输入用户名 → ③玩家输入后发 `0x7A + mode3 + name` 邀请包。**发包的是 MessengerInvitePacket，不是 sub_851F49/SendInviteMsg**。

### W-5 删好友/删组核验（sub_90A303@0x90A303）

**双分支，结论明确**：

| 选中对象 | 判定 | 发包 |
|---|---|---|
| 好友（`this+2172`） | GetFriendItem → `CUtilDlg::YesNo`（SP_713"确定从列表删除XX?"）→ 确认 | `sub_5311C1@0x5311c1`：`COutPacket(130)` + `Encode1(3)` + `Encode4(cid)` = **0x82+3+cid 删好友** |
| 组名（`this+2176`） | 若 == 默认组 `dword_BF11A4` → "%s cannot be changed or deleted."；否则 `aSGroupWillBeDe`="该组将被删除" 弹 `CUtilDlg(1001)`，`DoModal()==6` 确认 | **无独立删组包**。遍历组内成员：组仍等于该组的 → 逐个 `sub_5311C1(cid)`（0x82+3 删）；组已变的 → `SendSetFriendMsg(name, defaultgroup, 1)`（0x82+1 移到默认组） |

**核验结论**：① 当前端 `BtDelete → BuddyDeletePacket(cid)`（UIUserList.cpp:1433）发 0x82+3+cid，**与原生删好友分支逐字节一致，不是误发包**。② 原生"删组"是**客户端逐个发删好友包**实现的，服务端无需删组 opcode。③ 当前端缺的是"选中组名时遍历组内成员批量删"的分支（功能缺口）。

---

## 二、本端协议可行性（BeiDou-Server_s9 + 当前端 Net/Packets）

| 项 | 服务端 opcode/handler | 服务端支持 | 客户端 Packet 类 | 结论 |
|---|---|---|---|---|
| 改备注 | `BUDDYLIST_MODIFY(0x82)` `BuddylistModifyHandler.java:86-170` | ✅ mode1 `ble.changeGroup(group)`@:168 已支持 | `BuddyAddPacket(name, group)`（BuddyPackets.h:29-38，0x82+1+name+group）现成 | **无需新增任何协议** |
| 现金留言 | `USE_CASH_ITEM(0x4F)` `UseCashItemHandler.java:397-406` | ✅ itemType509：`readString to` + `readString msg` → `noteService.sendNormal` @:401 + `SendNoteSuccessPacket`@:403 | `UseCashItemBasicPacket(slot,itemid)`（CashItemPackets.h:190）只写 slot+itemid，**缺带 to+msg 的 509 专用类** | 服务端现成；**需补 1 个客户端 Packet 类** |
| 建交谈邀请 | `MESSENGER(0x7A)` `MessengerHandler.java:86-113` | ✅ mode0x03 `readString name` → `getCharacterByName` → createInvite | `MessengerInvitePacket(name)`（MessengerPackets.h:34-42，0x7A+3+name）现成；`MessengerOpenPacket`(0x7A+0)现成 | **纯前端可修** |
| 删好友/删组 | `BUDDYLIST_MODIFY(0x82)` `BuddylistModifyHandler.java:227-230` | ✅ mode3 `deleteBuddy(cid)` | `BuddyDeletePacket(cid)`（BuddyPackets.h:50-58，0x82+3+cid）现成 | 删好友无需改；删组为客户端批量循环 |

**opcode 交叉验证**：`RecvOpcode.java:97 USE_CASH_ITEM(0x4F)`、`:133 MESSENGER(0x7A)`、`:141 BUDDYLIST_MODIFY(0x82)`；客户端 `OutPacket.h:131 USE_CASH_ITEM=79`、`:197 MESSENGER=122`、`:236 BUDDYLIST=130`。**完全对齐**。

**审计报告三处误判修正**：
1. "W-3 s9无改备注opcode"→ **错**。`changeGroup` 就在 mode1 里。
2. "W-4 s9无ConsumeCashItem留言handler"→ **错**。itemType509 分支就是留言处理。
3. "W-6 纯前端可修（需确认有无对应包）"→ **确认有** `MessengerInvitePacket`。

---

## 三、可落地改法（不改码，仅供 lead 决策）

### W-3 改备注（优先级高，改动小）

当前端 `UIUserList.cpp:1338` 把 `BT_FRIEND_MOD` 与 ADD2/MATE/GROUP_MOD 一起 `button_pressed(BT_FRIEND_ADD)`（:1341）→ 落到 :1043 `BuddyAddPacket(pre, "Default Group")`。
**问题**：group 写死 "Default Group"，pre 来源是 `UICharInfo::get_target_name()`（:1040-1041）而非选中好友名 → 不是"改备注"而是拿错误名字重发加好友。

**改法**：
1. 把 `BT_FRIEND_MOD` 从 :1336-1342 的 fallthrough 组里摘出，单独 case。
2. 取选中好友：`BuddyListModel::get().find(friend_selected_cid)` → `b.name` 与 `b.group`（现有 `Buddy` 结构含 group 字段，见 BuddyHandlers.cpp:70）。
3. 弹 `UIEnterString`（UINotice.h:129-130，支持 unicode 中文备注）输入新备注 → 回调 `BuddyAddPacket(name, newgroup).dispatch()`。
   - 注意：现有 `UIEnterString` **无预填参数**（UINotice.cpp:409-414），原生是预填旧备注。若要完全对齐，需给 UIEnterString 加可选 `default_text` 并在 :434 Textfield 构造后 `set_text`（小改 UINotice.h/.cpp）。
   - 原生还有"选组名"分支（`sub_90ADD3`）：若当前选中的是组名而非好友，原生改的是组名。可选实现。
4. **服务端零改动**。

### W-4 现金留言（中，需补 1 个客户端 Packet 类）

当前端 `UIUserList.cpp:1351` 把 `BT_FRIEND_MESSAGE` 并入 whisper 组 → :1377 `set_whisper_target(pre)`。

**改法**：
1. 从 :1350-1352 的 whisper fallthrough 摘出 `BT_FRIEND_MESSAGE`，单独 case。
2. 查 CASH 背包是否有 509xxxx 留言道具（遍历 `InventoryType.CASH`，取 position + itemid）。
   - 无 → 提示 `SP_729` 等价文案（"购买留言道具后可使用"），不发耳语。
   - 有 → 弹两次 `UIEnterString`（收件人 + 内容；或复用现有双输入 UI）→ 回调发包。
3. **新增客户端 Packet 类**（`CashItemPackets.h`）：
   ```cpp
   class UseMemoPacket : public OutPacket {
     UseMemoPacket(int16_t slot, int32_t itemid, const std::string& to, const std::string& msg)
       : OutPacket(OutPacket::Opcode::USE_CASH_ITEM) {
       write_short(slot); write_int(itemid);
       write_string(to);  write_string(msg);
     }
   };
   ```
   与服务端 `UseCashItemHandler.java:104-105,398-399` 的 `readShort position / readInt itemId / readString sendTo / readString msg` 逐字段对齐。
4. **服务端零改动**（itemType=itemid/10000=509 分支现成）。

### W-6 建交谈（中，纯前端，最低风险）

当前端 `UIUserList.cpp:1346-1349` 把 `BT_FRIEND_CHAT → button_pressed(BT_FRIEND_MESSENGER)` → :1028-1033 `open_window_gated<UIMessenger>` + `try_create_room()`（已发 0x7A+0+0 建房包）。

**改法**：`try_create_room()` 之后，取选中好友名，直接 `MessengerInvitePacket(name).dispatch()`（MessengerPackets.h:34-42，0x7A+3+name），对齐原生"建房→邀请选中好友"的完整链路；或在 UIMessenger 内提示输入用户名后发邀请包。
**服务端零改动**。

### W-5 删组（低，功能补齐）

当前端 `UIUserList.cpp:1429-1440` 的 `BT_FRIEND_DELETE2` 只对 `friend_selected_cid>0` 发 `BuddyDeletePacket`（:1433）。
**改法**：增加"选中对象为组名"判定 → 遍历 `BuddyListModel` 中 `group==选中组名` 的成员 → 对每个发 `BuddyDeletePacket(cid)`（0x82+3）；默认组禁止删（对齐 `dword_BF11A4` 判定）。确认弹窗可复用 `UIYesNo`（:100）。
**服务端零改动**。删好友现有行为保持不动（已正确）。

---

## 四、输入 UI 交互（原生 vs 本端）

| 原生 | 地址/控件 | 本端对应 | 现成? |
|---|---|---|---|
| 改备注输入框 | `CUtilDlg::SetUtilDlg(...,1002,...)` + `CCtrlEdit::GetText` @0x909FCA/0x90a1d9 | `UIEnterString`（UINotice.h:126-130，物理键 Textfield，支持 unicode） | ✅ 现成（缺预填，可选补） |
| 留言输入 | `SendConsumeCashItemUseRequest` 内部 `CUtilDlgEx` 输入 + `InputStr_Result` | `UIEnterString` ×2（收件人/内容） | ✅ 现成 |
| 删组确认 | `CUtilDlg::YesNo`@0x992bfd + `CUtilDlg(1001)` | `UIYesNo`（UIUserList.cpp:100 已用） | ✅ 现成 |
| Messenger 提示 | `CUIMessenger::AddChatText(SP_806)` @0x851c2e | `UIMessenger` 已有 chat text 显示 | ✅ 现成 |

本端 `UIEnterString` 明确注释（UINotice.cpp:124-125）："物理键盘输名/公告对话框；禁止 SoftKeyboard.img；对位 Angel CUtilDlgEx::OnCreate_INPUT@0x9a83f6"——**与原生口径一致，无需引入 SoftKey**。

---

## 五、验收信号 / 真机边界

- 静态证据完整：4 函数反编译 + 5 handler + 2 Packet 头 + UI 构造签名，均有地址/行号。
- **真机未验**：以上改法均未落码、未编译、未点测。任何"已修复"声明在真机抓包（W-3 改备注后 group 变化 / W-4 留言到账 / W-6 邀请到达 / W-5 删组批量）前不成立。
- 建议 lead 决策顺序：W-6（最低风险，纯前端）→ W-3（改动小，高优先）→ W-5（功能补齐）→ W-4（需补客户端 Packet 类）。四项均**不需新增服务端 opcode**。

## 附：本次使用工具/命令
- IDA MCP 13337 自写 SSE JSON-RPC 客户端 `_xy_test_temp/ida_mcp_call.py`（tools/list + decompile + server_health）；反编译结果经 `curl http://127.0.0.1:13337/output/<id>.json` 取完整（SendConsumeCashItemUseRequest 114454 chars 被 MCP 默认截断）。
- 全程只读：IDA 未 patch/未 rename/未 save；源码未改。
