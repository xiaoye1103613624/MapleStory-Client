# NPC商店回购(Repurchase)原生移植 Plan（2026-12-01）

> 用户截图=加长双栏NPC商店(左全部/回购+商品行，右道具出售+数量输入+背包分类tab)，问高版本有无回购。
> 取证结论（buyback-native-probe）：**192/282/197均有原生回购，不用BuyBack魔改文档**。截图是NPC商店(UIShop)非窗口商城(UIWindowCashShop)——此前shop-ui-audit误判已纠正。

## 权威证据（高版本原生回购）
- 192 `UI_004.wz/UIWindow2.img/Shop2/repurchaseInfo` = 245×77 ARGB4444 真PNG（回购tab素材）；282 `UINpcShop.img/Shop/canvas:repurchaseInfo`+pos(102,-29)+TabBuyTag。
- 282 服务端 `Char.java:292 repurchaseItems` list；`Tms282ShopPackets.java:96 openShop` 传列表；`:104-109 shopResult` BuyShopResult首字节!=0→buyRepurchased；`:134-142 buyRepurchased(index)` = RESULT_BUY(0)+u8 1+i32 index；`:113-116 listRefresh` 卖出后带回购列表。
- 197 `MapleShop.java:53-56` 合并rebuy列表 + `:121-150` 回购分支(position>=items.size)；`ServerConfig.java:339` shop.rebuy开关；RecvOpcode NPC_SHOP(561)。
- **无0x168 opcode**——BuyBack魔改文档(0x168+DLL hook+SoldItemStorage)不适用原生端。

## 本端现状
- 客户端 `UIShop` + `NPC_SHOP_ACTION=61(0x3D)` + `OPEN_NPC_SHOP=305(0x131)`（Net/Packets/NpcInteractionPackets.h:176/203、PacketSwitch.cpp:158/878）——协议号与原生一致。
- 回购功能当前0命中（grep buyback/回购 UIShop 无）。
- 素材 live Data/UI 有无 Shop2/repurchaseInfo 待查（下一步）。

## 一次性完整 Plan（待用户确认后开工）
### 1. 素材（192→083，跨key §3.1）
- 从192 UI_004.wz/UIWindow2.img/Shop2 导入 repurchaseInfo（245×77）及相关tab素材到 live（batch_convert_key verify）。
- 本端 UIShop 用的是哪个img（UIWindow.img/Shop 或 Shop2）需先确认，素材落到对应节点。

### 2. 服务端（s9，参照197 MapleShop/282 Char）
- Character 加 per-character repurchaseItems 列表（卖出时存：记录itemId/qty/价格，上限10）。
- Shop/sold-item 处理：卖出NPC时 copy 实际丢失物品入列表；login/logoff 清空(session-only，参照282/197)。
- openShop/listRefresh 包带上回购列表（复用 OPEN_NPC_SHOP 结构，追加 repurchase 段——需对齐客户端解析）。
- shopResult 回购分支：BUY mode 首字节=1或 position>=shop.items.size → buyRepurchased(index)：扣款(flat fee)、给物品、从列表移除、回RESULT_BUY。
- opcode 复用现有 NPC_SHOP_ACTION(0x3D) + OPEN_NPC_SHOP(0x131)，**不加0x168**。

### 3. 客户端（UIShop）
- UIShop 解码 openShop 包里的 repurchase 段，画「全部/回购」tab（用repurchaseInfo素材）。
- 点回购tab切换列表；点回购行用 position>=shop.items.size 的 BUY 包（复用NpcShopActionPacket Mode::BUY）。
- 右栏「道具出售」+数量输入：确认本端 UIShop 是否已有（sell qty），若无则补（参照 UIMiscShells.cpp:6170 NPC_SHOP卖qty=1）。

### 4. 验证
- 两端编译；真机：卖物品→切回购tab→看到列表→买回→列表移除→物品回背包。live SHA核对。

## 锁定的 wire 规范（shop-wire-compare 实证，两端必须一致）
- **OPEN_NPC_SHOP(0x131) 包尾追加**（在 items 循环之后，独立 short，不改原 items count）：
  `[short repurchaseCount] + ×{ int itemId, short qty, int price, int position }`
  - position = items.size() + index（BUY 时作为 slot 回传）
  - 老客户端 NpcInteractionHandlers.cpp:463-464 尾部 while(skip_byte()) 天然跳过 → 零回归
- **BUY(NPC_SHOP_ACTION 0x3D mode BUY)**：本端 NpcShopActionPacket 写 short slot/int itemid/short qty（NpcInteractionPackets.h:181-186）；服务端 NPCShopHandler.java:43-53 读 slot→Shop.buy→findBySlot(slot)=items.get(slot)。**越界时**：`slot >= items.size()` → repurchaseItems[slot - items.size()]，与197 MapleShop.java:121 同构。
- **不照搬282 opcode 2402/新结构**（本端是Odin 0x131旧结构）；不引入0x168魔改。
- 卖出存入：NPCShopHandler SELL 分支记录实际丢失 Item（copy）入 repurchaseItems（上限10，session-only，login/logoff清空）。
- 回购购买：扣款(记录price)、给物品、从repurchaseItems移除、回RESULT_BUY；再发一次 OPEN_NPC_SHOP(带更新后的包尾段)刷新列表。

## 诚实边界
- 全部源码/WZ证据，未真机。192/282原生回购的具体wire格式(repurchase段如何嵌进OPEN_NPC_SHOP)需从282服务端Tms282ShopPackets.java:96+客户端OpenNpcShopHandler逐字段核对，不能臆造。
- 本端s9的shop包结构与197/282可能不同，需逐字段对齐（这是实现最大风险点）。
