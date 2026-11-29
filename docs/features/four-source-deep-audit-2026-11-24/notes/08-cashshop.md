# 域8 商城/活动/宠物/小游戏 · 四源审计（2026-11-24）

> agent audit-cashshop 只读审计；三端 IDA health=ok；未改文件/未编译/未真机。端口 13337=Angel v83 权威/13338=095/13339=192。

## 核心翻案（W-M2 已过期）
W-M2 port-plan:83/97/140「UICashShop ~1.1k 行缺购买确认链」**已过期**：当前端 UICashShop.cpp 实测 2099 行，UICashBuyConfirm.h 107 行+.cpp 均在，购买确认链+pending 状态机+回执 handler 已实装：
- UICashShop.cpp:971-984 BtBuy→emplace UICashBuyConfirm（nx/maple/prepaid 三币种）+callback set_pending_buy+CashShopBuyPacket
- :1250-1295 pending_buy_sn 状态机（set_pending_buy/confirm_purchase_success 清 local_cart_sns rebuild/clear_pending_buy）
- CashShopHandlers.cpp:318/330/532/552（0x57/0x5C/0x89 回执）；UICashBuyConfirm.h:16-106 PayOpt NX/Maple/Prepaid 三选
→ closed_items，不重报。

## P1 真缺陷

### D3 赠礼写死 birthday=0 + msg="" → s9 静默拒绝（需真机确认）
- 当前端 `UICashShop.cpp:940`（BtGift dispatch_gift: `CashShopGiftPacket(0,sn,name,"")`）、`:1145`（G 键同样 ""）、`:937-949`。
- s9 反证：`CashOperationHandler.java:201 message.isEmpty()` 直接 return；`:205 checkBirthday(0)`→`:576-584` year/month/day=0→`checkBirthDate` 近乎必 false。礼物发出即被服务端丢弃，客户端无失败提示。
- 对比 `:715 UISoftKey` 路径允许输入 msg（该路径可用）。
- locale `zh-CN.ini:471-473`/`en-US.ini:473-475` 只有 gift_confirm/gift_name_hint，无 msg/birthday 输入键。
- 修法：dispatch_gift 给 msg 填非空默认（新增 locale `cashshop.gift_default_msg` 如"赠送"，≤73 字符）；birthday 改用真实生日或 s9 认可值（查 Client.checkBirthDate 对 0 容忍，若恒失败须接生日输入/非生日礼物路径）；补 0xA9/0xA8/0xC4 失败回执 notice 映射。**静态证据强，真机未验**。

## P2 版本分叉（不修）
| 项 | 证据 | 为何不改 |
|---|---|---|
| D1 购买/礼包包体 Angel 尾部多 int 0 | Angel `SendBuyAvatarPacket@0x46ba55` Encode4(0) 尾；当前 CashShopPackets.h:30-40 无 | s9 `CashOperationHandler:152-155` 读 byte+byte+int+int 无尾 int，当前端与 s9 一致（L-B 裁决 s9 权威） |
| D2 赠礼子功能号 Angel 0x1F vs s9 0x04 | Angel `OnGiftPackage@0x46fc3b` 二段确认；当前 0x04 | s9 :195-200 action0x04 读 birthday+sn+name+message，当前端对齐 s9 |
| D4 购买确认默认支付方式 | MinMS `UICashBuyConfirm.cpp:67-82/109-120` preferred_cash_type；当前固定 OPT_NX | P2 体验差异，低风险可修（构造加 preferred_cash_type 从余额推断），真机观感后定 |
| D5 192 RPS modal/pet transform(534)/Omok/活动HUD | IDA 地址见下 | s9 无对应协议/资源三端真缺，FOURSOURCE B/C 类不盲扩 |
| D6 每日签到 | s9 私有 0x3721/0x3722 | 用户认可有意例外，closed |

192 D5 地址：RPS `UIWindow2.img/RpsGame2/*`@0x241b288~0x241b600；pet transform `IsTransform@CPet@@0xe3ead0`/`Effect_Transformed@0x5a70f0`；Omok/MatchCard 三端真缺；活动 HUD `AttendanceSystem`@0x24191e8。

## unresolved
1. 24 个未名 sub_47xxxx（CashShop 内层 48 case ↔ s9 19 mode 非一一对应），P3。
2. 095 cashshop 符号极薄，三端交叉 095 维度不足。
3. D3 s9 拒绝为静态推导，真机未连 s9 验。
4. 192 CSNotice 全套节点 vs 当前端 UICashBuyConfirm 布局未做 orange-wz 逐节点一手比对（历史 F 维 ⏳）。
