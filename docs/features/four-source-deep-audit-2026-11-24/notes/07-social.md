# 域7 社交经济 · 四源审计（2026-11-24）

> agent audit-social 只读审计；三端 IDA HTTP 直连 health=ok hexrays=true。逐条 file:line，未编译未真机。

## closed（三端逐字闭环，勿重报）

| 项 | 当前端 | 三端 IDA 证据 | 判定 |
|---|---|---|---|
| C1 Trunk 三钮坐标 | `UIStorage.cpp:51-56` BtSort(154,55)/BtInCoin(236,294)/BtOutCoin(5,294) | Angel `CTrunkDlg::OnCreate@0x7c618e` 六控件逐字（BTGET 154,35 / BTPUT 384,15 / BTSORT 154,55 / BTOUTCOIN 5,294 / BTINCOIN 236,294）；095/192 同窗符号在位 | 无差异（A3 已修） |
| C2 金币存取正负号 | `UIStorage.cpp:263-283`、`StoragePackets.h:67-74` write_long | Angel `SendGetMoneyRequest@0x7c8887`(Encode4 +v) / `SendPutMoneyRequest@0x7c893e`(Encode4 -v)；095/192 同；opcode 62/67/209 版本分叉 | 无差异（P0 复制金币风险排除） |
| C3 存物键 P | `UIStorage.cpp:235-251`、`StoragePackets.h:48-57` | Angel `SendPutItemRequest@0x7c858c` 字段序逐字 | 无差异 |
| C4 交易金币/聊天 opcode | `TradePackets.h:85-93` 0x10 / :75-83 6 | Angel `PutMoney@0x7c37ca`=16 / `CheckAndSendChat@0x65f438`=6；宽度 32bit vs write_long 属 s9 分叉 | 无差异 |
| C5 公会徽章字段序 | `GuildPackets.h:106-118`、`UIGuild.cpp:329-349` | Angel `SendSetGuildMarkMsg@0x530f2f`=Encode1(15)+short+byte+short+byte；095/192 字段序同 | 无差异（ROUND2 已接） |
| C6 好友分组本地筛选 | `UIUserList.cpp:898-906`、`UIChatBar.cpp:3095-3097` | Angel `CUIFriendGroup::OnOK@0x80f93e` 纯本地无发包 / `LoadFriendGroup@0x49e6fb` / `GetOnlineFriendIDByGroup@0xa3fbc6` strcmp | 无差异 |
| C7 公会公告/创建 | `GuildPackets.h:80-88`/`:27-35`、`UIGuild.cpp:289-327` | 已接 | 无差异 |

## P2 待决

### U1 UISoftKey 复合输入 vs 原生物理键（需用户拍板方向）
- 当前：`UIDelivery.cpp:132-185`、`UIMemo.cpp:135-161`、`UITrade.cpp:340-348` 用 UISoftKey（`UIWindow.img/SoftKeyboard`）单串复合输入 `name|meso[,qty]` / `收件人|正文` / 聊天。
- 冲突：本仓 `userlist-five-tabs/README.md:10,13` 硬约束"输名=物理键盘/UIEnterString/ChatBar，禁 UISoftKey 弹窗"；Angel 交易聊天 `CheckAndSendChat@0x65f438` 走物理键、CUIFriend 输名走 CUtilDlgEx/UIEnterString。
- 性质：UISoftKey 复合输入是 s9 多字段协议的自造交互，无三端原生对应，属形态差异非 P0 逻辑错误；但与本仓文档口径冲突。
- 三端 Duey/Note 符号化低（find_regex Duey/Memo/NoteAction 0 命中），c2s 字段序无法逐字核。
- 方向 A（原生一致）：三处改 UIEnterString/物理键分步输入（中等改动 + 真机）。
- 方向 B（保留 s9 效率）：更新 README 注明快递/便签/交易聊天例外用 UISoftKey。

### U2 金额宽度跨版本（记录项）
192 仓库金币 Encode8/64bit（0x10b00c0/0x10b01f0）；Angel/095 Encode4/32bit；s9 当前 write_long 正确。版本分叉，非修复项。

## 声明
全部静态 IDA + 源码对照，未编译/未真机发包/未采信截图。
