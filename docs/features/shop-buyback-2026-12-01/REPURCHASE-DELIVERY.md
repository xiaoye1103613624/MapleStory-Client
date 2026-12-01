# NPC商店原生回购交付（2026-12-01 12:38）

> 用户截图=加长双栏NPC商店(左全部/回购+商品行，右道具出售+数量输入+背包分类tab)。问高版本有无回购、无则按BuyBack文档实现。取证结论：192/282/197均有原生回购，BuyBack魔改文档不适用——按原生口径实现。源码/编译/部署证据，**真机未验**。

## 已部署
- 客户端：全量Rebuild EXITCODE=0（集成时修复 RepurchaseItem 缺 price 成员的C2614编译错误），产物 `d1f925e7200b898e12c777fd0a99db6218408b120ce4c8ff5d21e74ec223e7fe`，live SHA T+8s一致，备份 `_backup_repurchase_20261201_123731\`。
- 服务端：mvn compile+package EXITCODE=0，jar `854b0460…`，重启完成（33.114s，端口8484/8686 OPEN，无异常）。

## 素材（192→083，§3.1门禁）
- 192 UI_004.wz/UIWindow2.img/Shop2/repurchaseInfo(245×77真PNG)+TabBuy → live 独立 `Data/UI/Shop2.img`（节点 Shop2/repurchaseInfo、Shop2/TabBuy），batch_convert_key verify通过，probe真PNG。

## 两端实现（wire规范锁定，见 NATIVE-REPURCHASE-PLAN.md）
### 服务端
- 新建 RepurchaseItem.java(itemId/qty/price/原Item副本)；Character.java:397 per-character列表+上限10+login/logoff/关店三处clear(session-only)。
- Shop.java:90-96 buy()越界守卫(slot>=items.size→buyRepurchased)；:228-241 SELL时item.copy()入列+刷新；:294-334 buyRepurchased(扣price/原样给回/移除/RESULT_BUY/重发shop包)；:340-350 FIFO上限10。
- PacketCreator.java:2815/2836-2848 getNPCShop包尾追加 `[short count]+×{int itemId,short qty,int price,int position}`，position=items.size()+index，原items count不变。
- 复用现有 OPEN_NPC_SHOP(0x131)+NPC_SHOP_ACTION(0x3D)，**不引入0x168魔改**。

### 客户端
- NpcInteractionHandlers.cpp:463 包尾解析（独立short+每条字段，available()守卫，无段零回归）。
- UIShop.h:65-99/202-239 RepurchaseItem/RepurchaseState；UIShop.cpp:71-90 resolve("Shop2.img/Shop2/repurchaseInfo")读素材(缺失文字兜底)；:214-242 tab画；:659-680 add_repurchase/change_buytab。
- 越界BUY：RepurchaseState::buy()用position作slot，NpcShopActionPacket(slot,itemid,qty,true)。
- 道具出售数量输入：UIShop.cpp:879-890 已有UIEnterNumber，未重复加。
- 集成修复：UIShop.h RepurchaseItem 加 int32_t price 成员（构造函数初始化price报错C2614）。

## 回答用户两个问题
1. **高版本有回购吗**：有。192 repurchaseInfo真PNG(245×77)、282 Char.repurchaseItems+buyRepurchased、197 MapleShop rebuy分支。BuyBack魔改文档(0x168+DLL)不适用，按原生实现。
2. **截图是什么**：加长双栏**NPC商店**(UIShop)，非窗口商城(UIWindowCashShop)。此前shop-ui-audit误判已纠正。

## 诚实边界
- 真机未验：卖→回购tab出现→买回→物品/枫币正确→列表移除，需用户当前端验收。
- wire包尾段两端按锁定规范实现，老客户端尾部skip_byte天然兼容(源码证据，非真机)。
- 并发会话可能覆盖live exe，验收时实时核SHA(本次 d1f925e7)。
- 未git commit。
