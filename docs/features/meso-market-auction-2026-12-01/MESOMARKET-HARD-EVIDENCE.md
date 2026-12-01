# 金币市场硬证据（IDA + jar反编译，2026-12-01）

> 用户要求"高版本客户端ida、服务源码、jar反编译到底有没有逻辑"。三路硬取证，**推翻前序"282没逻辑"口径**。真机未验。

## 决定性翻案（jar反编译，字节码级）
282 jar（`maplestory-282.5-local-obfuscated.jar` 149MB，SHA `dc9d3eb1…`）里有**完整金币市场业务引擎**，类族未混淆（`net/swordie/ms/world/tms282/mesomarket/`）：
- `MesoMarketService`：place(上架)/cancel(撤单)/claim(领取)/compensate(补偿)/notifyMakers/onFieldEntry/myOrders/describeBook。
- `MesoMarketStore`：placeAndMatch（**事务级**：getConnection→setAutoCommit(false)→INSERT订单→escrow托管→match撮合→commit/rollback）、match/cancel/claim/restorePending/book/ordersOf。
- `MesoMarketConfig`：enabled/taxRate/dailyOrderLimit/maxOpenOrdersPerAccount/minPrice/maxPrice/minCount/maxCount/listDepth。
- `MesoMarketOrder`：id/buy/price/count/tradeCount/receivedCount/escrowMeso/pendingMeso/pendingPoints/state，OPEN/FILLED/CANCELLED。
- DB表 `tms282_meso_market`（idx_book索引）+ `tms282_meso_market_trade`（gross_meso/tax_meso）。
- opcode：`USER_MESO_EXCHANGE_REQUEST=274(0x112)`、`MESO_EXCHANGE_RESULT=487`，PacketProcessor已注册到handler。
- **但接包层是stub**：`MesoMarketHandler.handleUserMesoExchangeRequest` 只 case3→`open(8)`窗口包、case21空；全jar扫描无任何class调用 place/cancel/claim（只有 `Tms282FieldEntry.onFieldEntry` 调进场恢复）。→ **业务引擎完整，前台发包→业务调用链没接**。

## IDA客户端（192健康，282端口锁死）
- 192（13339）：`CUIMesoMarketDlg` 完整客户端窗口逻辑——单例ms_pInstance、TabBuy/TabSell、税率m_nTaxRateBuy/Sell、均价/极值/自动价、`CreateDlgOnCenter(L"UI/UIMesoMarket.img/bidding/backgrnd")`；100+函数族，decompile铁证。UIAuction同类逻辑也确凿。
- 282（13338）：**不可判定**——端口是095非282、委派i64路径不存在、IDB工具从15:44到15:56持续硬锁死（health/find/list全http=000，int_convert秒回证明服务活着）。禁止把192证据外推282。

## 197
- 服务端：src 915个java grep MesoMarket=0、无本体jar可反编译 → **无逻辑**。
- 客户端：TMS280 WZ_JSON_TW 有 UIMesoMarket.json/UIGlobalMesoMarket.json（纯UI dump非逻辑），无lua逻辑 → **只有资源无逻辑**。

## 三端结论表
| 端 | 业务层 | 接包/客户端逻辑 | 可照搬性 |
|---|---|---|---|
| 282 jar | ✅完整(order book+事务撮合+托管+补偿) | ❌stub(case3/21)+无调用链 | **业务引擎可直接照搬**，客户端window资源可用 |
| 282 IDA | 不可判定(锁死) | 不可判定 | — |
| 192 IDA | — | ✅完整CUIMesoMarketDlg | 客户端窗口逻辑可参照 |
| 197 | ❌无 | ❌仅资源 | 无 |

## 对"从零设计"的影响
用户说"没有的话就设计一套"——jar反编译证明**282有现成完整业务引擎**，不用从零设计撮合逻辑。正确路径：移植282的 MesoMarketService/Store/Config/Order 业务引擎到s9（DB表+事务+托管+撮合+补偿），接包层自己设计（282是stub），客户端UI/窗口用192 CUIMesoMarketDlg 逻辑+282/192的UIMesoMarket.img资源。数据一致性按282的事务范式（setAutoCommit(false)/commit/rollback + escrow托管 + 条件更新防超卖）。
